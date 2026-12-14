/*
 * Copyright (c) 2016 Samsung Electronics Co., Ltd.
 *      http://www.samsung.com
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/delay.h>
#include <linux/pm.h>
#include <linux/io.h>
#include <linux/gpio.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/input.h>
#include <asm/cacheflush.h>
#include <asm/system_misc.h>
#include <linux/power_supply.h>
#include <linux/sec_debug.h>
#include <linux/string.h>

#define DEBUG	1

static unsigned int reboot_multicmd = 1;
module_param_named(reboot_multicmd, reboot_multicmd, uint, 0444);

#define psy_get_property(psy, property, value) \
{	\
	int ret;	\
	if (!psy) {	\
		pr_err("%s: Fail to get "#psy" psy\n", __func__);	\
		value.intval = 0;	\
	} else {	\
		if (psy->desc->get_property != NULL) { \
			ret = psy->desc->get_property(psy, (property), &(value)); \
			if (ret < 0) {	\
				pr_err("%s: Fail to get property of "#psy" (%d=>%d)\n", \
						__func__, (property), ret);	\
				value.intval = 0;	\
			}	\
		}	\
	}	\
}

#if IS_ENABLED(CONFIG_SEC_DEBUG_DUMP_SINK)
#define ENABLE_SDCARD_RAMDUMP		(0x73646364)
#define MAGIC_SDR_FOR_MINFORM		(0x3)
#define ENABLE_STORAGE_RAMDUMP		(0x42544456)
#define MAGIC_STR_FOR_MINFORM		(0xC)

extern unsigned int dump_sink;
extern unsigned int dumpsink_initialized;
extern void sec_set_reboot_magic(int magic);
#endif

/* MULTICMD
 * reserve 9bit | clk_change 1bit | dumpsink 2bit | param 1bit | dram_test 1bit | cp_debugmem 2bit | debuglevel 2bit | forceupload 2bit
 */
#define FORCEUPLOAD_ON				(0x5)
#define FORCEUPLOAD_OFF				(0x0)
#define DEBUGLEVEL_LOW				(0x4f4c)
#define DEBUGLEVEL_MID				(0x494d)
#define DEBUGLEVEL_HIGH				(0x4948)
#define DUMPSINK_USB				(0x0)
#define DUMPSINK_BOOTDEV			(0x42544456)
#define DUMPSINK_SDCARD				(0x73646364)
#define MULTICMD_CNT_MAX			10
#define MULTICMD_LEN_MAX			50
#define MULTICMD_FORCEUPLOAD_SHIFT		0
#define MULTICMD_FORCEUPLOAD_ON			(0x1)
#define MULTICMD_FORCEUPLOAD_OFF		(0x2)
#define MULTICMD_DEBUGLEVEL_SHIFT		(MULTICMD_FORCEUPLOAD_SHIFT + 2)
#define MULTICMD_DEBUGLEVEL_LOW			(0x1)
#define MULTICMD_DEBUGLEVEL_MID			(0x2)
#define MULTICMD_DEBUGLEVEL_HIGH		(0x3)
#define MULTICMD_CPMEM_SHIFT			(MULTICMD_DEBUGLEVEL_SHIFT + 2)
#define MULTICMD_CPMEM_ON			(0x1)
#define MULTICMD_CPMEM_OFF			(0x2)
#define MULTICMD_DRAMTEST_SHIFT			(MULTICMD_CPMEM_SHIFT + 2)
#define MULTICMD_DRAMTEST_ON			(0x1)
#define MULTICMD_PARAM_SHIFT			(MULTICMD_DRAMTEST_SHIFT + 1)
#define MULTICMD_PARAM_ON			(0x1)
#define MULTICMD_DUMPSINK_SHIFT			(MULTICMD_PARAM_SHIFT + 1)
#define MULTICMD_DUMPSINK_USB			(0x1)
#define MULTICMD_DUMPSINK_BOOT			(0x2)
#define MULTICMD_DUMPSINK_SD			(0x3)
#define MULTICMD_CLKCHANGE_SHIFT		(MULTICMD_DUMPSINK_SHIFT + 2)
#define MULTICMD_CLKCHANGE_ON			(0x1)

static char *sec_strtok(char *s1, const char *delimit)
{
	static char *lastToken;
	char *tmp;

	if (s1 == NULL) {
		s1 = lastToken;

		if (s1 == NULL)
			return NULL;
	} else {
		s1 += strspn(s1, delimit);
	}

	tmp = strpbrk(s1, delimit);
	if (tmp) {
		*tmp = '\0';
		lastToken = tmp + 1;
	} else {
		lastToken = NULL;
	}

	return s1;
}

static void sec_multicmd(const char *cmd)
{
	unsigned long value = 0;
	char *multicmd_ptr;
	char *multicmd_cmd[MULTICMD_CNT_MAX];
	char copy_cmd[100] = {0,};
	unsigned long multicmd_value = 0;
	int i, cnt = 0;

	strcpy(copy_cmd, cmd);
	multicmd_ptr = sec_strtok(copy_cmd, ":");
	while (multicmd_ptr != NULL) {
		if (cnt >= MULTICMD_CNT_MAX)
			break;

		multicmd_cmd[cnt++] = multicmd_ptr;
		multicmd_ptr = sec_strtok(NULL, ":");
	}

	for (i = 1; i < cnt; i++) {
		if (strlen(multicmd_cmd[i]) < MULTICMD_LEN_MAX) {
			if (!strncmp(multicmd_cmd[i], "forceupload", 11) && !kstrtoul(multicmd_cmd[i] + 11, 0, &value)) {
				if (value == FORCEUPLOAD_ON)
					multicmd_value |= (MULTICMD_FORCEUPLOAD_ON << MULTICMD_FORCEUPLOAD_SHIFT);
				else if (value == FORCEUPLOAD_OFF)
					multicmd_value |= (MULTICMD_FORCEUPLOAD_OFF << MULTICMD_FORCEUPLOAD_SHIFT);
			} else if (!strncmp(multicmd_cmd[i], "debug", 5) && !kstrtoul(multicmd_cmd[i] + 5, 0, &value)) {
				if (value == DEBUGLEVEL_HIGH)
					multicmd_value |= (MULTICMD_DEBUGLEVEL_HIGH << MULTICMD_DEBUGLEVEL_SHIFT);
				else if (value == DEBUGLEVEL_MID)
					multicmd_value |= (MULTICMD_DEBUGLEVEL_MID << MULTICMD_DEBUGLEVEL_SHIFT);
				else if (value == DEBUGLEVEL_LOW)
					multicmd_value |= (MULTICMD_DEBUGLEVEL_LOW << MULTICMD_DEBUGLEVEL_SHIFT);
			} else if (!strncmp(multicmd_cmd[i], "cpmem_on", 8))
				multicmd_value |= (MULTICMD_CPMEM_ON << MULTICMD_CPMEM_SHIFT);
			else if (!strncmp(multicmd_cmd[i], "cpmem_off", 9))
				multicmd_value |= (MULTICMD_CPMEM_OFF << MULTICMD_CPMEM_SHIFT);
#if IS_ENABLED(CONFIG_SEC_SYSUP)
			else if (!strncmp(multicmd_cmd[i], "param", 5))
				multicmd_value |= (MULTICMD_PARAM_ON << MULTICMD_PARAM_SHIFT);
#endif
			else if (!strncmp(multicmd_cmd[i], "dump_sink", 9) && !kstrtoul(multicmd_cmd[i] + 9, 0, &value)) {
				if (value == DUMPSINK_USB)
					multicmd_value |= (MULTICMD_DUMPSINK_USB << MULTICMD_DUMPSINK_SHIFT);
				else if (value == DUMPSINK_BOOTDEV)
					multicmd_value |= (MULTICMD_DUMPSINK_BOOT << MULTICMD_DUMPSINK_SHIFT);
				else if (value == DUMPSINK_SDCARD)
					multicmd_value |= (MULTICMD_DUMPSINK_SD << MULTICMD_DUMPSINK_SHIFT);
			}
		}
	}

	pr_emerg("%s: multicmd_value: %lu\n", __func__, multicmd_value);
	secdbg_set_power_reset_reason(SEC_RESET_SET_MULTICMD | multicmd_value);
}

static int sec_reboot(struct notifier_block *this, 
	unsigned long reboot_mode, void *cmd)
{
	dump_stack();
	local_irq_disable();
	pr_emerg("%s (%lu, %s)\n", __func__, reboot_mode, (char *)(cmd ? cmd : "(null)"));

	/* LPM mode prevention */
	secdbg_set_power_flag(SEC_POWER_RESET);
	secdbg_set_power_reset_reason(SEC_RESET_REASON_UNKNOWN);

#if IS_ENABLED(CONFIG_SEC_DEBUG_DUMP_SINK)
	if (dumpsink_initialized) {
		if (dump_sink == ENABLE_SDCARD_RAMDUMP) {
			sec_set_reboot_magic(MAGIC_SDR_FOR_MINFORM);
			pr_info("%s: dump_sink set to 0x%x\n", __func__, dump_sink);
		} else if (dump_sink == ENABLE_STORAGE_RAMDUMP) {
			sec_set_reboot_magic(MAGIC_STR_FOR_MINFORM);
			pr_info("%s: dump_sink set to 0x%x\n", __func__, dump_sink);
		} else {
			pr_info("%s: not sdcard Ramdump & storage Ramdump.\n", __func__);
		}
	} else {
		pr_emerg("%s: not initialized dump_sink\n", __func__);
	}
#endif

	if (cmd) {
		unsigned long value;
		if (!strcmp(cmd, "recovery-update"))
			secdbg_set_power_reset_reason(SEC_RESET_REASON_FOTA);
		else if (!strcmp(cmd, "fota_bl"))
			secdbg_set_power_reset_reason(SEC_RESET_REASON_FOTA_BL);
		else if (!strcmp(cmd, "recovery"))
			secdbg_set_power_reset_reason(SEC_RESET_REASON_RECOVERY);
		else if (!strcmp(cmd, "download"))
			secdbg_set_power_reset_reason(SEC_RESET_REASON_DOWNLOAD);
		else if (!strcmp(cmd, "bootloader"))
			secdbg_set_power_reset_reason(SEC_RESET_REASON_BOOTLOADER);
		else if (!strcmp(cmd, "upload"))
			secdbg_set_power_reset_reason(SEC_RESET_REASON_UPLOAD);
		else if (!strcmp(cmd, "secure"))
			secdbg_set_power_reset_reason(SEC_RESET_REASON_SECURE);
		else if (!strcmp(cmd, "fwup"))
			secdbg_set_power_reset_reason(SEC_RESET_REASON_FWUP);
		else if (!strncmp(cmd, "user_dram_test", 14))
			secdbg_set_power_reset_reason(SEC_RESET_REASON_USER_DRAM_TEST);
		else if (!strncmp(cmd, "emergency", 9))
			secdbg_set_power_reset_reason(SEC_RESET_REASON_EMERGENCY);
		else if (!strncmp(cmd, "debug", 5)
			 && !kstrtoul(cmd + 5, 0, &value))
			secdbg_set_power_reset_reason(SEC_RESET_SET_DEBUG | value);
#if IS_ENABLED(CONFIG_SEC_DEBUG_DUMP_SINK)
		else if (!strncmp(cmd, "dump_sink", 9)
			 && !kstrtoul(cmd + 9, 0, &value))
			secdbg_set_power_reset_reason(SEC_RESET_SET_DUMPSINK | (SEC_RESET_DUMPSINK_MASK & value));
#endif
		else if (!strncmp(cmd, "swsel", 5)
			 && !kstrtoul(cmd + 5, 0, &value))
			secdbg_set_power_reset_reason(SEC_RESET_SET_SWSEL | value);
		else if (!strncmp(cmd, "sud", 3)
			 && !kstrtoul(cmd + 3, 0, &value))
			secdbg_set_power_reset_reason(SEC_RESET_SET_SUD | value);
		else if (!strncmp(cmd, "multicmd:", 9))
			sec_multicmd(cmd);
		else if (!strncmp(cmd, "cpmem_on", 8))
			secdbg_set_power_reset_reason(SEC_RESET_CP_DBGMEM | 0x1);
		else if (!strncmp(cmd, "cpmem_off", 9))
			secdbg_set_power_reset_reason(SEC_RESET_CP_DBGMEM | 0x2);
#ifdef CONFIG_SEC_DEBUG_MDM_SEPERATE_CRASH
		else if (!strncmp(cmd, "cpdebug", 7)
			 && !kstrtoul(cmd + 7, 0, &value))
			secdbg_set_power_reset_reason(SEC_RESET_SET_CP_DEBUG | value);
#endif
#ifdef CONFIG_DIAG_MODE
		else if (!strncmp(cmd, "diag", 4)
				&& !kstrtoul(cmd + 4, 0, &value))
			secdbg_set_power_reset_reason(SEC_RESET_SET_DIAG | (value & 0x1));
#endif
	}
	/* This is NOT upload case */
	secdbg_set_upload_magic(UPLOAD_MAGIC_NORMAL);
	pr_emerg("%s: waiting for reboot\n", __func__);

	/* TO_DO : check cache flush api */
	//__inner_flush_dcache_all();

	return NOTIFY_DONE;
}

static struct notifier_block sec_restart_nb = {
	.notifier_call = sec_reboot,
	.priority = 130,
};

static int __init sec_reboot_init(void)
{
	int err;

	pr_emerg("%s\n", __func__);

	err = register_restart_handler(&sec_restart_nb);
	if (err) {
		pr_emerg("cannot register restart handler (err=%d)\n", err);
	}

#if IS_ENABLED(CONFIG_SEC_DEBUG_DUMP_SINK)
	if (dump_sink == ENABLE_SDCARD_RAMDUMP) {
		sec_set_reboot_magic(MAGIC_SDR_FOR_MINFORM);
		pr_info("%s: dump_sink set to 0x%x\n", __func__, dump_sink);
	} else if (dump_sink == ENABLE_STORAGE_RAMDUMP) {
		sec_set_reboot_magic(MAGIC_STR_FOR_MINFORM);
		pr_info("%s: dump_sink set to 0x%x\n", __func__, dump_sink);
	} else {
		pr_info("%s: not sdcard Ramdump & storage Ramdump.\n", __func__);
	}
#endif

	//pm_power_off = sec_power_off;

	return 0;
}
subsys_initcall(sec_reboot_init);

MODULE_DESCRIPTION("Samsung Reboot driver");
MODULE_LICENSE("GPL v2");
