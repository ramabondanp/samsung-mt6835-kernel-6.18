// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <linux/device.h>
#include <linux/fs.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_device.h>
#include <linux/stdarg.h>

#include <lpm_module.h>
#include <mtk_platform_igov_sysfs.h>
#include <platform_igov.h>

#define platform_igov_dbg_log(fmt, args...) \
	do { \
		int l = scnprintf(p, sz, fmt, ##args); \
		p += l; \
		sz -= l; \
	} while (0)

struct platform_igov_setting_tbl {
	char name[16];
	unsigned int smc_sel_con;
	unsigned long value;
};

struct platform_igov_setting {
	unsigned int dts_enable;
	unsigned int attr_size;
	unsigned int state_cnt;
	unsigned int config_lock;
	struct platform_igov_setting_tbl *tbl;
};

static struct platform_igov_setting_tbl igov_setting_tbl[] = {
	{"residency",	IGOV_SMC_SEL_CON_RESIDENCY,	 0},
	{"binning",	IGOV_SMC_SEL_CON_BINNING,	 0},
	{"threshold",	IGOV_SMC_SEL_CON_THRESHOLD,	 0},
	{"resource",	IGOV_SMC_SEL_CON_RESOURCE,	 0},
	{"disable",	IGOV_SMC_SEL_CON_DISABLE,	 0},
	{"force",	IGOV_SMC_SEL_CON_FORCEREQ,	 0},
	{"monitor",	IGOV_SMC_SEL_CON_MONITOR,	 0},
};

static struct platform_igov_setting_tbl igov_monitor_tbl[] = {
	{"failcnt",	IGOV_SMC_SEL_MON_FAILCNT,	 0},
	{"duration",	IGOV_SMC_SEL_MON_DURATION,	 0},
	{"binning_1",	IGOV_SMC_SEL_MON_BINNING_1,	 0},
	{"binning_2",	IGOV_SMC_SEL_MON_BINNING_2,	 0},
};


static struct platform_igov_setting igov_setting = {
	.dts_enable = 0,
	.attr_size = 0,
	.state_cnt = 0,
	.config_lock = 0,
	.tbl = igov_setting_tbl,
};

static ssize_t platform_igov_config_read(char *ToUserBuf, size_t sz, void *priv)
{
	char *p = ToUserBuf;
	unsigned int sel_para, sel_type, command;

	if (!igov_setting.dts_enable){
		platform_igov_dbg_log("[platform igov] enable = 0\n");
		return p - ToUserBuf;
	}

	command = (IGOV_SMC_SW_CTRL_MODE & IGOV_SMC_CTRL_MASK) << IGOV_SMC_CTRL_CMD_SHIFT;
	platform_igov_dbg_log("sw_ctrl: %lu\n",
				lpm_smc_platform_igov(PLATFORM_IGOV_SMC_FUNC_CTRL,
				MT_LPM_SMC_ACT_GET, command, 0));
	command = (IGOV_SMC_ENABLE & IGOV_SMC_CTRL_MASK) << IGOV_SMC_CTRL_CMD_SHIFT;
	platform_igov_dbg_log("enable: %lu\n",
				lpm_smc_platform_igov(PLATFORM_IGOV_SMC_FUNC_CTRL,
				MT_LPM_SMC_ACT_GET, command, 0));
	command = (IGOV_SMC_FORCE_ENABLE & IGOV_SMC_CTRL_MASK) << IGOV_SMC_CTRL_CMD_SHIFT;
	platform_igov_dbg_log("force_enable: %lu\n",
				lpm_smc_platform_igov(PLATFORM_IGOV_SMC_FUNC_CTRL,
				MT_LPM_SMC_ACT_GET, command, 0));

	command = (IGOV_SMC_DEBUG_MODE & IGOV_SMC_CTRL_MASK) << IGOV_SMC_CTRL_CMD_SHIFT;
	platform_igov_dbg_log("debug_mode: %lu\n",
				lpm_smc_platform_igov(PLATFORM_IGOV_SMC_FUNC_CTRL,
				MT_LPM_SMC_ACT_GET, command, 0));

	platform_igov_dbg_log("config_lock: %d\n", igov_setting.config_lock);
	platform_igov_dbg_log("state_cnt: %d\n", igov_setting.state_cnt);

	for (int state_sel = 0; state_sel < igov_setting.state_cnt; state_sel++) {
		platform_igov_dbg_log("[%d]:\n", state_sel);
		sel_para = (state_sel & IGOV_SMC_USER_SEL_MASK) << IGOV_SMC_USER_SEL_PARM_SHIFT;

		for (int i = 0; i < sizeof(igov_setting_tbl) /
				sizeof(struct platform_igov_setting_tbl); i++) {
			sel_type = (igov_setting.tbl[i].smc_sel_con & IGOV_SMC_USER_SEL_MASK)
					<< IGOV_SMC_USER_SEL_TYPE_SHIFT;

			platform_igov_dbg_log("\t%s = %lu\n", igov_setting.tbl[i].name,
					lpm_smc_platform_igov(PLATFORM_IGOV_SMC_CONFIG_CTRL,
					MT_LPM_SMC_ACT_GET, sel_para | sel_type, 0));
		}
	}

	return p - ToUserBuf;
}

static ssize_t platform_igov_config_write(char *FromUserBuf, size_t sz, void *priv)
{
	char *str = FromUserBuf;
	char *token;
	char cmd[128], c_parm[64], c_value[64];
	unsigned int token_cnt = 0;
	unsigned int u_parm, u_value, sel_parm, sel_type, command;
	const char *delim = " ";

	if (!str)
		return -EINVAL;

	if (!igov_setting.dts_enable)
		return sz;

	/* sep the str into the first token and the rest of the string */
	token = strsep(&str, delim);
	if (!token)
		return -EINVAL;
	token_cnt++;

	/* return if the first token is number */
	if (kstrtouint(token, 10, &u_parm) == 0)
		return sz;

	/* copy the token as command */
	strscpy(cmd, token, sizeof(cmd));

	/* get the conditional second token */
	token = strsep(&str, delim);
	if (token) {
		token_cnt++;
		strscpy(c_parm, token, sizeof(c_parm));

		/* return if the second token is not number */
		if (kstrtouint(c_parm, 10, &u_parm))
			return -EINVAL;
	}

	/* get the conditional third token */
	token = strsep(&str, delim);
	if (token) {
		token_cnt++;
		strscpy(c_value, token, sizeof(c_value));

		/* return if the second token is not number */
		if (kstrtouint(c_value, 10, &u_value))
			return -EINVAL;
	}

	/* take action based on the token_cnt */
	switch (token_cnt) {
	case 2:
		if (!strcmp(cmd, "sw_ctrl_mode"))
			command = (IGOV_SMC_SW_CTRL_MODE & IGOV_SMC_CTRL_MASK) <<
					IGOV_SMC_CTRL_CMD_SHIFT;
		else if (!strcmp(cmd, "enable"))
			command = (IGOV_SMC_ENABLE & IGOV_SMC_CTRL_MASK) <<
					IGOV_SMC_CTRL_CMD_SHIFT;
		else if (!strcmp(cmd, "force_enable"))
			command = (IGOV_SMC_FORCE_ENABLE & IGOV_SMC_CTRL_MASK) <<
					IGOV_SMC_CTRL_CMD_SHIFT;
		else if (!strcmp(cmd, "debug_mode"))
			command = (IGOV_SMC_DEBUG_MODE & IGOV_SMC_CTRL_MASK) <<
					IGOV_SMC_CTRL_CMD_SHIFT;
		else if (!strcmp(cmd, "config_lock"))
			command = (IGOV_SMC_CONFIG_LOCK & IGOV_SMC_CTRL_MASK) <<
					IGOV_SMC_CTRL_CMD_SHIFT;
		else if (!strcmp(cmd, "debug_latch"))
			command = (IGOV_SMC_DEBUG_LATCH & IGOV_SMC_CTRL_MASK) <<
					IGOV_SMC_CTRL_CMD_SHIFT;
		else if (!strcmp(cmd, "debug_reset"))
			command = (IGOV_SMC_DEBUG_RESET & IGOV_SMC_CTRL_MASK) <<
					IGOV_SMC_CTRL_CMD_SHIFT;
		else if (!strcmp(cmd, "sw_reset"))
			command = (IGOV_SMC_SW_RESET & IGOV_SMC_CTRL_MASK) <<
					IGOV_SMC_CTRL_CMD_SHIFT;
		else if (!strcmp(cmd, "reinit"))
			command = (IGOV_SMC_REINIT & IGOV_SMC_CTRL_MASK) <<
					IGOV_SMC_CTRL_CMD_SHIFT;
		else
			return -EINVAL;

		lpm_smc_platform_igov(PLATFORM_IGOV_SMC_FUNC_CTRL,
					MT_LPM_SMC_ACT_SET,
					command, u_parm);
		return sz;
	case 3:
		for (int i = 0; i < sizeof(igov_setting_tbl) /
				sizeof(struct platform_igov_setting_tbl); i++) {
			if (!strcmp(cmd, igov_setting_tbl[i].name)) {
				sel_parm = (u_parm & IGOV_SMC_USER_SEL_MASK) <<
						IGOV_SMC_USER_SEL_PARM_SHIFT;
				sel_type = (igov_setting.tbl[i].smc_sel_con &
						IGOV_SMC_USER_SEL_MASK) <<
						IGOV_SMC_USER_SEL_TYPE_SHIFT;
				lpm_smc_platform_igov(PLATFORM_IGOV_SMC_CONFIG_CTRL,
							MT_LPM_SMC_ACT_SET,
							sel_parm | sel_type, u_value);
				return sz;
			}
		}
		return -EINVAL;
	default:
		return -EINVAL;
	}

	return sz;
}

static const struct mtk_lp_sysfs_op platform_igov_config_fops = {
	.fs_read = platform_igov_config_read,
	.fs_write = platform_igov_config_write,
};

static ssize_t platform_igov_dump_latch_read(char *ToUserBuf, size_t sz, void *priv)
{
	char *p = ToUserBuf;
	unsigned int sel_para, sel_type, command;
	unsigned long total_cnt;

	if (!igov_setting.dts_enable)
		return p - ToUserBuf;

	command = (IGOV_SMC_DEBUG_DUMP_SEL & IGOV_SMC_CTRL_MASK) <<
			IGOV_SMC_CTRL_CMD_SHIFT;

	for (int state_sel = 0; state_sel < igov_setting.state_cnt; state_sel++) {
		platform_igov_dbg_log("[%d]\n", state_sel);
		sel_para = (state_sel & IGOV_SMC_USER_SEL_MASK) <<
				IGOV_SMC_USER_SEL_PARM_SHIFT;

		for (int mon = 0; mon < sizeof(igov_monitor_tbl) /
				sizeof(struct platform_igov_setting_tbl); mon++) {
			sel_type = (igov_monitor_tbl[mon].smc_sel_con & IGOV_SMC_USER_SEL_MASK) <<
					IGOV_SMC_USER_SEL_TYPE_SHIFT;

			igov_monitor_tbl[mon].value = lpm_smc_platform_igov(PLATFORM_IGOV_SMC_FUNC_CTRL,
							MT_LPM_SMC_ACT_GET, command, sel_type | sel_para);

		}
		total_cnt = igov_monitor_tbl[2].value + igov_monitor_tbl[3].value;
		platform_igov_dbg_log("\t%s: %lu\n", "total_cnt", total_cnt);
		platform_igov_dbg_log("\t%s: %lu %lu%%\n", "failcnt",
					igov_monitor_tbl[0].value,
					total_cnt ? (igov_monitor_tbl[0].value * 100 / total_cnt) : 0);
		platform_igov_dbg_log("\t%s: %lu\n", "duration(ms)",
					igov_monitor_tbl[1].value / 6500);
		platform_igov_dbg_log("\t%s: %lu %lu%%\n", "binning_1",
					igov_monitor_tbl[2].value,
					total_cnt ? (igov_monitor_tbl[2].value * 100 / total_cnt) : 0);
		platform_igov_dbg_log("\t%s: %lu %lu%%\n", "binning_2",
					igov_monitor_tbl[3].value,
					total_cnt ? (igov_monitor_tbl[3].value * 100 / total_cnt) : 0);
	}

	return p - ToUserBuf;
}

static const struct mtk_lp_sysfs_op platform_igov_dump_latch_fops = {
	.fs_read = platform_igov_dump_latch_read,
};

void lpm_platform_igov_fs_init(void)
{
	struct device_node *igov_node = NULL;
	struct device_node *np = NULL;
	unsigned int state_id = 0, value = 0;
	unsigned int sel_parm, sel_type, command;

	igov_node = of_find_compatible_node(NULL, NULL, "mediatek,platform-igov-setting");

	if (!igov_node) {
		pr_info("[name:platform_igov][P] - Failed to get platform_igov node (%s:%d)\n",
				__func__, __LINE__);
		return;
	}

	of_property_read_u32(igov_node, "enable", &igov_setting.dts_enable);

	/* enable sw control mode */
	command = (IGOV_SMC_SW_CTRL_MODE & IGOV_SMC_CTRL_MASK) << IGOV_SMC_CTRL_CMD_SHIFT;
	lpm_smc_platform_igov(PLATFORM_IGOV_SMC_FUNC_CTRL, MT_LPM_SMC_ACT_SET, command, 1);

	/* replace the attributes of setting */
	of_property_read_u32(igov_node, "attr-size", &igov_setting.attr_size);
	while ((np = of_parse_phandle(igov_node, "setting-ctrl", igov_setting.state_cnt))) {
		igov_setting.state_cnt += 1;

		of_property_read_u32(np, "id", &state_id);
		for (int i = 0; i < sizeof(igov_setting_tbl) /
				sizeof(struct platform_igov_setting_tbl); i++) {
			of_property_read_u32(np, igov_setting.tbl[i].name, &value);
			igov_setting.tbl[i].value = value;
			sel_parm = (state_id & IGOV_SMC_USER_SEL_MASK) <<
					IGOV_SMC_USER_SEL_PARM_SHIFT;
			sel_type = (igov_setting.tbl[i].smc_sel_con & IGOV_SMC_USER_SEL_MASK) <<
					IGOV_SMC_USER_SEL_TYPE_SHIFT;
			lpm_smc_platform_igov(PLATFORM_IGOV_SMC_CONFIG_CTRL,
						MT_LPM_SMC_ACT_SET, sel_parm | sel_type,
						value);
		}
		of_node_put(np);
	}

	/* do the sw reset */
	command = (IGOV_SMC_SW_RESET & IGOV_SMC_CTRL_MASK) << IGOV_SMC_CTRL_CMD_SHIFT;
	lpm_smc_platform_igov(PLATFORM_IGOV_SMC_FUNC_CTRL, MT_LPM_SMC_ACT_SET, command, 1);

	/* do the re-init */
	command = (IGOV_SMC_REINIT & IGOV_SMC_CTRL_MASK) << IGOV_SMC_CTRL_CMD_SHIFT;
	lpm_smc_platform_igov(PLATFORM_IGOV_SMC_FUNC_CTRL, MT_LPM_SMC_ACT_SET,	command, 1);

	/* enable hw igov */
	command = (IGOV_SMC_ENABLE & IGOV_SMC_CTRL_MASK) << IGOV_SMC_CTRL_CMD_SHIFT;
	lpm_smc_platform_igov(PLATFORM_IGOV_SMC_FUNC_CTRL, MT_LPM_SMC_ACT_SET,	command, igov_setting.dts_enable);

	/* disable sw control mode */
	command = (IGOV_SMC_SW_CTRL_MODE & IGOV_SMC_CTRL_MASK) << IGOV_SMC_CTRL_CMD_SHIFT;
	lpm_smc_platform_igov(PLATFORM_IGOV_SMC_FUNC_CTRL, MT_LPM_SMC_ACT_SET, command, 0);

	/* get the config lock status */
	command = (IGOV_SMC_CONFIG_LOCK & IGOV_SMC_CTRL_MASK) << IGOV_SMC_CTRL_CMD_SHIFT;
	igov_setting.config_lock = lpm_smc_platform_igov(PLATFORM_IGOV_SMC_FUNC_CTRL,
								MT_LPM_SMC_ACT_GET, command, 0);

	pr_info("[name:platform_igov][P] - enable = %d (%s:%d)\n",
			igov_setting.dts_enable, __func__, __LINE__);

	mtk_platform_igov_sysfs_root_entry_create();
	mtk_platform_igov_sysfs_entry_node_add("config", 0644, &platform_igov_config_fops, NULL);
	mtk_platform_igov_sysfs_entry_node_add("dump_latch", 0644, &platform_igov_dump_latch_fops, NULL);
}
EXPORT_SYMBOL(lpm_platform_igov_fs_init);

int lpm_platform_igov_fs_deinit(void)
{
	return 0;
}
EXPORT_SYMBOL(lpm_platform_igov_fs_deinit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("platform idle governor v2 driver");
MODULE_AUTHOR("MediaTek Inc.");
