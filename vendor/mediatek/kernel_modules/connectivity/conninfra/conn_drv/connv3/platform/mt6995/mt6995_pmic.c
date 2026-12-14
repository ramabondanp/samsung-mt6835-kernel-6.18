// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#define pr_fmt(fmt) KBUILD_MODNAME "@(%s:%d) " fmt, __func__, __LINE__

#include <asm/atomic.h>
#include <linux/delay.h>
#include <linux/gpio.h>
#include <linux/gpio/consumer.h>
#include <linux/jiffies.h>
#include <linux/of_gpio.h>
#include <linux/of_irq.h>
#include <linux/of.h>
#include <linux/pinctrl/consumer.h>
#include <linux/platform_device.h>
#include <linux/power_supply.h>
#include <linux/regulator/consumer.h>
#include <linux/timer.h>
#include <linux/vmalloc.h>

#include "osal_dbg.h"
#include "connv3.h"
#include "conn_adaptor.h"
#include "connv3_hw.h"
#include "connv3_pmic_mng.h"
#include "consys_reg_util.h"
#include "connv3_mt6995_pmic.h"
#include "consys_reg_util.h"
#include "mt6376.h"

/*******************************************************************************
*                         C O M P I L E R   F L A G S
********************************************************************************
*/

/*******************************************************************************
*                                 M A C R O S
********************************************************************************
*/

/*******************************************************************************
*                    E X T E R N A L   R E F E R E N C E S
********************************************************************************
*/

/*******************************************************************************
*                              C O N S T A N T S
********************************************************************************
*/
/*******************************************************************************
*                             D A T A   T Y P E S
********************************************************************************
*/
static struct connv3_dev_cb* g_dev_cb;
static struct pinctrl *g_pinctrl_ptr;
static struct pinctrl_state *g_pin_por_reset_trigger = NULL;
static struct pinctrl_state *g_pin_por_reset_done = NULL;
static bool g_por_reset_pin_init_done = false;
#define CHIP_ECIP_INFO_LENGTH  128
static char connsys_chip_ecid[CHIP_ECIP_INFO_LENGTH];
static bool connsys_chip_ecid_ready = false;
static char connsys_pmic_ecid[CHIP_ECIP_INFO_LENGTH];
static bool connsys_pmic_ecid_ready = false;
static char g_connsys_adie_chip_info[CHIP_ECIP_INFO_LENGTH];
static bool g_connsys_adie_chip_info_ready = false;
static struct regulator *rt4803_regulator_mt6995 = NULL;

struct pmic_addr_mask_value
{
    const u32 addr;
    const u32 mask;
    const u32 value;
    u32 bk_value;
};

/*******************************************************************************
*                  F U N C T I O N   D E C L A R A T I O N S
********************************************************************************
*/

static int connv3_plt_pmic_initial_setting_mt6995(struct platform_device *pdev, struct connv3_dev_cb* dev_cb);
static int connv3_plt_pmic_common_power_ctrl_mt6995(u32 enable);
static int connv3_plt_pmic_parse_state_mt6995(char *buffer, int buf_sz);
static int connv3_plt_pmic_get_connsys_chip_info_mt6995(char *connsys_ecid, int connsys_ecid_size);
static int connv3_plt_pmic_get_connsys_adie_chip_info_mt6995(char *connsys_adie_chip_info, int connsys_adie_chip_info_size);
static int connv3_plt_pmic_get_pmic_chip_info_mt6995(char *pmic_ecid, int pmic_ecid_size);
static int connv3_plt_pmic_pwr_rst_mt6995(void);
static int connv3_plt_pmic_set_pmic_en0_mt6995(int enable);
static int32_t connv3_plt_pmic_rt4803_probe(struct platform_device *pdev);

const struct connv3_platform_pmic_ops g_connv3_platform_pmic_ops_mt6995 = {
	.pmic_initial_setting = connv3_plt_pmic_initial_setting_mt6995,
	.pmic_common_power_ctrl = connv3_plt_pmic_common_power_ctrl_mt6995,
	.pmic_parse_state = connv3_plt_pmic_parse_state_mt6995,
	.pmic_get_connsys_chip_info = connv3_plt_pmic_get_connsys_chip_info_mt6995,
	.pmic_get_connsys_adie_chip_info = connv3_plt_pmic_get_connsys_adie_chip_info_mt6995,
	.pmic_get_pmic_chip_info = connv3_plt_pmic_get_pmic_chip_info_mt6995,
	.pmic_pwr_rst = connv3_plt_pmic_pwr_rst_mt6995,
	.set_pmic_en0 = connv3_plt_pmic_set_pmic_en0_mt6995,
};

static struct work_struct g_pmic_faultb_work_mt6995;
static unsigned int g_spurious_pmic_exception_mt6995 = 1;
static int g_faultb_gpio_mt6995 = -1, g_pmic_en_gpio_mt6995 = -1;
static irqreturn_t pmic_fault_handler(int irq, void * arg)
{
#define PMIC_EXCEPTION_STRING_LEN	40
	static int pmic_exception_count = 0;
	char pmic_exception_string[PMIC_EXCEPTION_STRING_LEN];

	if (g_spurious_pmic_exception_mt6995) {
		pr_info("[%s] g_spurious_pmic_exception_mt6995\n", __func__);
		return IRQ_HANDLED;
	}

	pr_notice("[%s] Get PMIC FaultB interrupt\n", __func__);
	if (snprintf(pmic_exception_string, PMIC_EXCEPTION_STRING_LEN,
		"[connv3][pmic]pmic_exception_count=%d\n", ++pmic_exception_count)) {
		conn_dbg_add_log(0, pmic_exception_string);
	} else {
		pr_info("[%s] save pmic_exception_string fail\n", __func__);
	}
	schedule_work(&g_pmic_faultb_work_mt6995);

	return IRQ_HANDLED;
}

static void check_faultb_status(struct work_struct *work)
{
	unsigned int faultb_level;

	mdelay(10);

	/* check FaultB level to avoid noise trigger */
	if ((g_faultb_gpio_mt6995 != -1) && (g_pmic_en_gpio_mt6995 != -1)) {
		faultb_level = gpio_get_value(g_faultb_gpio_mt6995);
		pr_info("[%s] PMIC_EN=%d, faultb=%d\n",
			__func__, gpio_get_value(g_pmic_en_gpio_mt6995), faultb_level);
		if (faultb_level == 1)
			return;
	}

	if (g_dev_cb != NULL && g_dev_cb->connv3_pmic_event_notifier != NULL)
		g_dev_cb->connv3_pmic_event_notifier(1, 1);
}

static int parse_pmic_register_once;
static int connv3_plt_pmic_common_power_ctrl_mt6995(u32 enable)
{
	struct pinctrl_state *pinctrl_set;
	struct pinctrl_state *faultb_set;
	static int pmic_enabled = 0;
	int ret = 0;

	if (enable == 1 && pmic_enabled == 0) {
		pinctrl_set = pinctrl_lookup_state(
				g_pinctrl_ptr, "connsys-pin-pmic-en-set");
		if (!IS_ERR(pinctrl_set)) {
			mdelay(30);
			ret = pinctrl_select_state(g_pinctrl_ptr, pinctrl_set);
			if (ret) {
				pr_notice("[%s] pinctrl on fail, %d", __func__, ret);
				return ret;
			}
		} else {
			pr_notice("[%s] fail to get \"connsys-pin-pmic-en-set\"",  __func__);
		}
		mdelay(20);


		faultb_set = pinctrl_lookup_state(
				g_pinctrl_ptr, "connsys-pin-pmic-faultb-enable");
		if (!IS_ERR(faultb_set)) {
			ret = pinctrl_select_state(g_pinctrl_ptr, faultb_set);
			if (ret) {
				pr_notice("[%s] faultb on fail, %d", __func__, ret);
				ret = 0;
			}
		} else {
			pr_notice("[%s] fail to get \"connsys-pin-pmic-faultb-enable\"",  __func__);
		}

		g_spurious_pmic_exception_mt6995 = 0;
		pmic_enabled = 1;
		pr_info("[%s] enable=[%d] Done\n", __func__, enable);
	} else if (enable == 0 && pmic_enabled == 1){
		/* Wait BT/WIFI FW off */
		msleep(210);

		g_spurious_pmic_exception_mt6995 = 1;
		parse_pmic_register_once = 0;

		faultb_set = pinctrl_lookup_state(
				g_pinctrl_ptr, "connsys-pin-pmic-faultb-default");
		if (!IS_ERR(faultb_set)) {
			ret = pinctrl_select_state(g_pinctrl_ptr, faultb_set);
			if (ret)
				pr_notice("[%s] faultb off fail, %d", __func__, ret);
		} else {
			pr_notice("[%s] fail to get \"connsys-pin-pmic-faultb-default\"",  __func__);
		}

		pinctrl_set = pinctrl_lookup_state(
				g_pinctrl_ptr, "connsys-pin-pmic-en-clr");
		if (!IS_ERR(pinctrl_set)) {
			/* Add a delay before pmic_en = 0 to make sure reset task is completed.
			 * According to experiment, 1 ms is enough.
			 * Use 20ms because the api is not accurate.
			 */
			mdelay(20);
			ret = pinctrl_select_state(g_pinctrl_ptr, pinctrl_set);
			if (ret)
				pr_notice("[%s] pinctrl on fail, %d", __func__, ret);
		} else {
			pr_notice("[%s] fail to get \"connsys-pin-pmic-en-clr\"",	__func__);
		}

		pmic_enabled = 0;
		pr_info("[%s] enable=[%d] Done\n", __func__, enable);
	}

	connv3_plt_pmic_vbat_status_mt6995();
	return ret;
}

static int connv3_plt_pmic_parse_state_mt6995(char *buffer, int buf_sz)
{
#define TMP_LOG_SIZE 128
#define PMIC_DUMP_REGISTER_SIZE	240
#define PMIC_LOT_NUMBER_INDEX	0
	int i;
	char tmp[4];
	char log_buf[TMP_LOG_SIZE];
	int remain_size = TMP_LOG_SIZE - 1;
	int ret;
	unsigned int adie_chip_id = 0, ddie_chip_id = 0, ddie_hw_ver = 0;

	if (!buffer){
		pr_notice("[%s] PMIC dump register is NULL\n", __func__);
		return -1;
	}

	if (buf_sz != PMIC_DUMP_REGISTER_SIZE) {
		pr_notice("[%s] buf_sz=%d, expect: %d\n", __func__, buf_sz, PMIC_DUMP_REGISTER_SIZE);
		return -1;
	}

	log_buf[0] = '\0';
	for (i = 0; i < PMIC_DUMP_REGISTER_SIZE; i++) {
		if (snprintf(tmp, 4, "%02X ", buffer[i]) < 0)
			pr_notice("[%s] snprintf error", __func__);

		strncat(log_buf, tmp, remain_size);
		remain_size -= 3;
		if (i > 0 && (i % 24 == 23)) {
			pr_info("[MT6376-State] %s", log_buf);
			log_buf[0] = '\0';
			remain_size = TMP_LOG_SIZE;
		}
	}
	if (strlen(log_buf) > 0)
		pr_info("[MT6376-State] %s", log_buf);

	/*
	 * buffer[25]: 0x7C05B189
	 * buffer[26]: 0x7C05B18A
	 * buffer[27]: 0x7C05B18B
	 * 0x7C05B234: buffer[196]
	 */
	if (connsys_pmic_ecid_ready == false) {
		ret = snprintf(connsys_pmic_ecid, CHIP_ECIP_INFO_LENGTH, "[MT6376P][%02X][%02X][%02X, %02X][%02X, %02X, %02X, %02X]",
			buffer[27], buffer[196], buffer[25], buffer[26], buffer[PMIC_LOT_NUMBER_INDEX], buffer[PMIC_LOT_NUMBER_INDEX+1],
			buffer[PMIC_LOT_NUMBER_INDEX+2], buffer[PMIC_LOT_NUMBER_INDEX+3]);
		if (ret <= 0)
			pr_notice("%s snprintf fail", __func__);
		else
			connsys_pmic_ecid_ready = true;
	}
	if (connsys_chip_ecid_ready == false) {
		ddie_chip_id = ((buffer[97] << 8) | (buffer[96]));
		ddie_hw_ver = ((buffer[99] << 8) | (buffer[98]));
		ret = snprintf(connsys_chip_ecid, CHIP_ECIP_INFO_LENGTH, "[MT6653][%04X, %04X][%02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X]",
			ddie_chip_id, ddie_hw_ver,
			buffer[32], buffer[33], buffer[34], buffer[35], buffer[36],buffer[37], buffer[38], buffer[39]);
		if (ret <= 0)
			pr_notice("%s snprintf fail", __func__);
		else
			connsys_chip_ecid_ready = true;
	}
	if (g_connsys_adie_chip_info_ready == false) {
		adie_chip_id = ((buffer[103] << 24) | buffer[102] << 16 | (buffer[101] << 8) | buffer[100]);
		ret = snprintf(
			g_connsys_adie_chip_info, CHIP_ECIP_INFO_LENGTH -1,
			"[MT6653_ADIE][%08X][%02X, %02X, %02X, %02X, %02X, %02X, %02X, %02X]",
			adie_chip_id,
			buffer[88], buffer[89], buffer[90], buffer[91], buffer[92],buffer[93], buffer[94], buffer[95]);
		if (ret <= 0)
			pr_notice("[%s] snprintf adie info fail, ret = %d", __func__, ret);
		else
			g_connsys_adie_chip_info_ready = true;
	}

	connv3_plt_pmic_vbat_status_mt6995();
	if (parse_pmic_register_once == 1)
		return 0;

	connv3_pmic_parse_state_mt6376_no_size(buffer, buf_sz);
	parse_pmic_register_once = 1;

	return 0;
}

static int connv3_plt_pmic_get_connsys_chip_info_mt6995(char *connsys_ecid, int connsys_ecid_size)
{
	if (connsys_chip_ecid_ready == true)
		strncpy(connsys_ecid, connsys_chip_ecid, connsys_ecid_size);

	return 0;
}

static int connv3_plt_pmic_get_connsys_adie_chip_info_mt6995(char *connsys_adie_chip_info, int connsys_adie_chip_info_size)
{
	if (g_connsys_adie_chip_info_ready == true)
		strncpy(connsys_adie_chip_info, g_connsys_adie_chip_info, connsys_adie_chip_info_size);
	return 0;
}

static int connv3_plt_pmic_get_pmic_chip_info_mt6995(char *pmic_ecid, int pmic_ecid_size)
{
	if (connsys_pmic_ecid_ready == true)
		strncpy(pmic_ecid, connsys_pmic_ecid, pmic_ecid_size);

	return 0;
}

static int connv3_plt_pmic_pwr_rst_mt6995(void)
{
	int ret;

	if (!g_por_reset_pin_init_done) {
		pr_notice("[%s] not init\n", __func__);
		return -1;
	}

	ret = pinctrl_select_state(g_pinctrl_ptr, g_pin_por_reset_trigger);
	if (ret)
		pr_notice("[%s] trigger fail, ret = %d\n", __func__, ret);
	else
		pr_info("[%s] trigger done\n", __func__);

	mdelay(30);
	ret = pinctrl_select_state(g_pinctrl_ptr, g_pin_por_reset_done);
	if (ret)
		pr_notice("[%s] recover fail, ret = %d\n", __func__, ret);
	else
		pr_info("[%s] recover done\n", __func__);

	return 0;
}

static int connv3_plt_pmic_init_por_rst_pin(void)
{
	int ret;

	/* check pinctrl */
	if (IS_ERR(g_pinctrl_ptr)) {
		pr_notice("[%s] Get pinctrl fail, %ld", __func__, PTR_ERR(g_pinctrl_ptr));
		return -1;
	}

	g_pin_por_reset_trigger = pinctrl_lookup_state(
		g_pinctrl_ptr, "connsys-pin-por-reset-trigger");
	g_pin_por_reset_done = pinctrl_lookup_state(
		g_pinctrl_ptr, "connsys-pin-por-reset-done");

	if (IS_ERR_OR_NULL(g_pin_por_reset_trigger) || IS_ERR_OR_NULL(g_pin_por_reset_done)) {
		pr_notice("[%s] g_pin_por_reset_trigger=%p g_pin_por_reset_done=%p\n",
			__func__, g_pin_por_reset_trigger, g_pin_por_reset_done);
		return -1;
	}

	g_por_reset_pin_init_done = true;

	/* PD por reset */
	ret = pinctrl_select_state(g_pinctrl_ptr, g_pin_por_reset_done);
	if (ret)
		pr_notice("[%s] POR_RST PD fail, ret = %d\n", __func__, ret);
	else
		pr_info("[%s] POR_RST PD\n", __func__);

	return 0;
}

static int connv3_plt_pmic_set_pmic_en0_mt6995(int enable)
{
	struct pinctrl_state *pinctrl_set;
	int ret = 0;

	if (enable == 1) {
		pinctrl_set = pinctrl_lookup_state(
				g_pinctrl_ptr, "connsys-pin-pmic-en-set");
		if (!IS_ERR(pinctrl_set)) {
			ret = pinctrl_select_state(g_pinctrl_ptr, pinctrl_set);
			if (ret)
				pr_info("[%s] pinctrl on fail, %d", __func__, ret);
		} else {
			pr_info("[%s] fail to get \"connsys-pin-pmic-en-set\"",  __func__);
		}

		pr_info("[%s] enable=[%d] Done\n", __func__, enable);
	} else if (enable == 0){
		pinctrl_set = pinctrl_lookup_state(
				g_pinctrl_ptr, "connsys-pin-pmic-en-clr");
		if (!IS_ERR(pinctrl_set)) {
			ret = pinctrl_select_state(g_pinctrl_ptr, pinctrl_set);
			if (ret)
				pr_info("[%s] pinctrl on fail, %d", __func__, ret);
		} else {
			pr_info("[%s] fail to get \"connsys-pin-pmic-en-clr\"",	__func__);
		}

		pr_info("[%s] enable=[%d] Done\n", __func__, enable);
	}

	return ret;
}

int connv3_plt_pmic_initial_setting_mt6995(
	struct platform_device *pdev, struct connv3_dev_cb* dev_cb)
{
	int ret;
	unsigned int irq_num = 0;

	g_dev_cb = dev_cb;

	INIT_WORK(&g_pmic_faultb_work_mt6995, check_faultb_status);
	g_faultb_gpio_mt6995 = of_get_named_gpio(pdev->dev.of_node, "mt6376-gpio", 0);
	g_pmic_en_gpio_mt6995 = of_get_named_gpio(pdev->dev.of_node, "mt6376-gpio", 1);

	g_pinctrl_ptr = devm_pinctrl_get(&pdev->dev);
	if (IS_ERR(g_pinctrl_ptr)) {
		pr_notice("[%s] Get pinctrl fail, %ld", __func__, PTR_ERR(g_pinctrl_ptr));
		return -1;
	}

	/* Init por_rst pin */
	connv3_plt_pmic_init_por_rst_pin();

	irq_num = irq_of_parse_and_map(pdev->dev.of_node, 0);
	pr_info("[%s][%d], irqNum of CONNSYS = %d", __func__, __LINE__, irq_num);

	ret = enable_irq_wake(irq_num);
	if (ret)
		pr_notice("[%s][%d], fail to enable FaultB wake, ret=%d\n", __func__, __LINE__, ret);

	ret = devm_request_threaded_irq(&pdev->dev, irq_num, NULL,
				pmic_fault_handler, IRQF_TRIGGER_FALLING | IRQF_ONESHOT,
				"MT6376_FAULT", platform_get_drvdata(pdev));
	if (ret) {
		pr_notice("[%s][%d], request irq fail with irq_num=%d\n", __func__, __LINE__, irq_num);
		return ret;
	}
	connv3_plt_pmic_rt4803_probe(pdev);
	return 0;
}

void connv3_plt_pmic_vbat_status_mt6995(void)
{
	struct power_supply *psy;
	union power_supply_propval val;
	int ret;

	psy = power_supply_get_by_name("battery");
	if (!psy) {
		pr_info("[%s] Failed to get battery psy\n", __func__);
		return;
	}

	ret = power_supply_get_property(psy, POWER_SUPPLY_PROP_VOLTAGE_NOW, &val);
	if (ret) {
		pr_info("[%s] Failed to get voltage property, ret = %d\n", __func__, ret);
		return;
	}

	pr_info("[%s] voltage now: %d(mv)\n", __func__, (val.intval/1000));
}

static int32_t connv3_plt_pmic_rt4803_probe(struct platform_device *pdev)
{
	struct regulator *temp = NULL;

	// 1. Get the regulator by its name
	temp = devm_regulator_get_exclusive(&pdev->dev, "rt4803-regulator");
	if (IS_ERR_OR_NULL(temp)) {
		pr_notice("[%s] Failed to get regulator\n", __func__);
		return -ENODEV;
	}

	rt4803_regulator_mt6995 = temp;
	return 0;
}

void connv3_plt_pmic_check_status_mt6995(void)
{
#ifdef CONFIG_CONNINFRA_BUILD_MODE
#if (CONFIG_CONNINFRA_BUILD_MODE == 1) || (CONFIG_CONNINFRA_BUILD_MODE == 2)

	unsigned int flags;
	int ret;

	if (IS_ERR_OR_NULL(rt4803_regulator_mt6995)) {
		return;
	}

	// flags will contain error bitmask defined by driver
	ret = regulator_get_error_flags(rt4803_regulator_mt6995, &flags);
	if (ret < 0) {
		pr_notice("[%s] regulator_get_error_flags failed: %d\n", __func__, ret);
	} else {
		pr_info("[%s] regulator error flags = 0x%x\n", __func__, flags);
	}
#endif /* (CONFIG_CONNINFRA_BUILD_MODE == 1) || (CONFIG_CONNINFRA_BUILD_MODE == 2) */
#endif /* CONFIG_CONNINFRA_BUILD_MODE */
}

