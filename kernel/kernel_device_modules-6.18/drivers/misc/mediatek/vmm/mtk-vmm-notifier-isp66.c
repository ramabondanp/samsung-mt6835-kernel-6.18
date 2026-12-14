// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 * Author: Eric Chien <eric.chien@mediatek.com>
 */

#include <linux/io.h>
#include <linux/poll.h>
#include <linux/iopoll.h>
#include <linux/device.h>
#include <linux/module.h>
#include <linux/of_platform.h>
#include <linux/notifier.h>
#include <linux/timekeeping.h>
#include <linux/remoteproc/mtk_ccu.h>
#include <linux/pm_domain.h>
#include <linux/delay.h>
#include <linux/bug.h>
#include <linux/clk.h>
#include <mt-plat/mtk-vmm-avs-isp66.h>
#include <soc/mediatek/mmdvfs_v3.h>
#include <mt-plat/mtk-vmm-notifier.h>
#include <linux/of_address.h>
#include "clk-mtk.h"
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/kernel.h>
#include <linux/of.h>
#include <linux/platform_device.h>

#define IS_HVS_OPP(lvl)		(((lvl) >= OPP_LEVEL_1) && ((lvl) <= OPP_LEVEL_4))
#if IS_ENABLED(CONFIG_MTK_HWCCF)
#include "hwccf_provider.h"
#include "hwccf_provider_data.h"
#include "clkchk.h"
#endif

#define CONFIG_VMM_AVS_READY 1

#define ISP_LOGI(fmt, args...) \
	pr_notice("%s(): " fmt "\n", \
		__func__, ##args)
#define ISP_LOGE(fmt, args...) \
	pr_notice("error %s(),%d: " fmt "\n", \
		__func__, __LINE__, ##args)
#define ISP_LOGF(fmt, args...) \
	pr_notice("fatal %s(),%d: " fmt "\n", \
		__func__, __LINE__, ##args)

#define SEL_MASK								(0xff)
// Time setting
#define POLL_DELAY_US						(1)
#define TIMEOUT_500US						(500)
#define TIMEOUT_1000US						(1000)
#define TIMEOUT_100000US					(100000)

// HWCCF setting
#define HW_CCF_BACKUP_AP_VOTER_BIT			(6)
#define HW_CCF_BACKUP_MMDVFS_VOTER_BIT			(9)
#define HW_CCF_BACKUP_CAM_SEL_VOTER_BIT			(4)
#define HW_CCF_BACKUP_IMG_SEL_VOTER_BIT			(5)

#define GET_SEL_COUNT(value, sel) (((value) >> ((sel) * 8)) & SEL_MASK)

#define ENCODE_USER_VOTE(value, sel, newCount) \
	((value) = ((value) & ~(SEL_MASK << ((sel) * 8))) | ((newCount) << ((sel) * 8)))

#define CHECK_CVFS_VOTE_OVERFLOW(vote, currVal) \
	(((vote) > 0 && (currVal) == SEL_MASK) ? CVFS_POSITIVE_OVERFLOW : \
	(((vote) < 0 && (currVal) == 0) ? CVFS_NEGATIVE_OVERFLOW : 0))

#define CHECK_CVFS_VOTE_TOGGLE(vote, currVal) \
	(((vote) > 0 && (currVal) == 0) ? CVFS_ENABLE_TOGGLE : \
	(((vote) < 0 && (currVal) == 1) ? CVFS_DISABLE_TOGGLE : 0))
#define NAME_REG(NAME) NAME##_REG
#define NAME_VAL(NAME) NAME##_VAL
#define VMM_WRITE_REG_BY_NAME(NAME) writel_relaxed(NAME_VAL(NAME).Raw, NAME_REG(NAME))

#define STEP_TO_MARGIN(step)		(VMM_ONE_STEP_MARGIN * (step))
#define MARGIN_TO_STEP(vol)			((vol) / VMM_ONE_STEP_MARGIN)
#define ISP_GUARDBAND_MARGIN_MICROVOLT	STEP_TO_MARGIN(2)
#define ISP_AGING_MARGIN_MICROVOLT		STEP_TO_MARGIN(1)
#define ISP_TEMP_PHASE1_MARGIN_STEP		(8)
#define ISP_TEMP_PHASE1_MARGIN_MICROVOLT	STEP_TO_MARGIN(ISP_TEMP_PHASE1_MARGIN_STEP)
#define ISP_CONST_MARGIN_MICROVOLT	(ISP_GUARDBAND_MARGIN_MICROVOLT + ISP_AGING_MARGIN_MICROVOLT + \
							ISP_TEMP_PHASE1_MARGIN_MICROVOLT)
#define VDE_GUARDBAND_MARGIN_MICROVOLT	STEP_TO_MARGIN(2)
#define VDE_AGING_MARGIN_MICROVOLT		STEP_TO_MARGIN(2)
#define VDE_CONST_MARGIN_MICROVOLT	(VDE_GUARDBAND_MARGIN_MICROVOLT + VDE_AGING_MARGIN_MICROVOLT)
#define AGING_DEGRADE_STEP		(1)
#define SLTTWO_DEGRADE_STEP		(3)
#define EXTRA_DEGRADE_STEP		(5)
#define AGING_DEGRADE_MICROVOLT		STEP_TO_MARGIN(AGING_DEGRADE_STEP)
#define SLTTWO_DEGRADE_MICROVOLT		STEP_TO_MARGIN(SLTTWO_DEGRADE_STEP)
#define EXTRA_DEGRADE_MICROVOLT		STEP_TO_MARGIN(EXTRA_DEGRADE_STEP)
#define VMM_ROUNDUP(x, y)			((((x) + (y - 1)) / y) * y)
#define DBG_VMM_DUMP_EFUSE_VAL		(520)
#define TEMP_MARGIN_DIFF		(3)
#define CVFS_TARGET		(2)
#define ISP_DBG_MARGIN	(4)

enum temp_zone_idx {
	TEMP_ZONE_1 = 0,
	TEMP_ZONE_2,
	TEMP_ZONE_3,
	TEMP_ZONE_4,
	TEMP_ZONE_MAX,
};

enum OPP_LEVELS {
	OPP_LEVEL_0 = 0, // 0.575(aov)
	OPP_LEVEL_1, // 0.575
	OPP_LEVEL_2, // 0.600
	OPP_LEVEL_3, // 0.650
	OPP_LEVEL_4, // 0.700
	OPP_LEVEL_5, // 0.950
	OPP_LEVEL_TOTAL
};

enum AVS_SUBSYS {
	VMM_AVS_ISP,
	VMM_AVS_VDE,
	VMM_AVS_USR_TOTAL,
};

struct vmm_regs_t {
	void __iomem *vmm_efuse_va;
	void __iomem *vmm_cvfs_va;
	void __iomem *vmm_ov_va;
} vmm_regs;

struct tag_chipid {
	u32 size;
	u32 hw_code;
	u32 hw_subcode;
	u32 hw_ver;
	u32 sw_ver;
};

struct mutex ctrl_mutex;
static int vmm_user_counter;

struct mutex cvfs_mutex;
typedef struct {
	uint32_t sumSEL;
	uint32_t user_count[VMM_CVFS_USR_MAX];
} CVFSCounter;

CVFSCounter cvfsCNT;

#if IS_ENABLED(CONFIG_VMM_AVS_READY)
static const unsigned int isp_temperature_margin[TEMP_ZONE_MAX][OPP_LEVEL_TOTAL] = {
	{0, 8, 8, 8, 8, 0},	// zone 1: no vb, please use signed off
	{0, 8, 8, 8, 8, 0},	// zone 2
	{0, 5, 5, 5, 5, 0},	// zone 3
	{0, 8, 8, 8, 8, 0},	// zone 4
};

static const unsigned int isp_mssv_margin[OPP_LEVEL_TOTAL] = {
	0, 0, 2, 3, 3, 0,
};

static const unsigned int vde_temperature_margin[TEMP_ZONE_MAX][OPP_LEVEL_TOTAL] = {
	{0, 10, 7, 7, 7, 0},	// zone 1: no vb, please use signed off
	{0, 10, 7, 7, 7, 0},	// zone 2
	{0, 7, 4, 4, 4, 0},	// zone 3
	{0, 10, 7, 7, 7, 0},	// zone 4
};


static const unsigned int vde_mssv_margin[OPP_LEVEL_TOTAL] = {
	0, 4, 4, 4, 4, 0,
};

static unsigned int isp_avs20_floor_margin[OPP_LEVEL_TOTAL] = {
	0, 10, 10, 10, 12, 0  // zone 2
};

static unsigned int vde_avs20_floor_margin[OPP_LEVEL_TOTAL] = {
	0, 9, 11, 9, 13, 0  // zone 2
};

static unsigned int cross_avs20_floor_margin[OPP_LEVEL_TOTAL] = {
	0, 0, 0, 0, 0, 0
};

static unsigned int isp_sft_margin[OPP_LEVEL_TOTAL] = {
	0, 0, 0, 0, 0, 0
};

static int avs20_diff[VMM_AVS_USR_TOTAL][OPP_LEVEL_TOTAL] = {
	{0, 0, 0, 0, 0, 0},  // ISP
	{0, 0, 0, 0, 0, 0},  // VDEC
};

static int cross_avs20_diff[OPP_LEVEL_TOTAL] = {
	0, 0, 0, 0, 0, 0
};

static unsigned int vmm_mcl50[VMM_AVS_USR_TOTAL][OPP_LEVEL_TOTAL] = {
	{575000, 510000, 535000, 585000, 625000, 950000},  // ISP
	{575000, 545000, 560000, 615000, 640000, 950000},  // VDEC
};

static unsigned int vmm_cross_mcl50[OPP_LEVEL_TOTAL];
#endif  // CONFIG_VMM_AVS_READY

bool vmm_debug_dump;
bool g_vmm_disable_avs;
bool g_vmm_disable_cvfs;
bool vmm_ov_enable;
int g_vmm_avs_dbg_flag;
#if IS_ENABLED(CONFIG_VMM_AVS_READY)
bool vmm_aging;
bool vmm_slttwo_deterioration;
bool vmm_extra_deterioration;
bool vmm_customer_mcl50;
static void vmm_update_isp_avs_info(bool enable_avs);
static void vmm_update_vde_avs20_info(bool enable_avs);
static void vmm_update_isp_vde_avs20_info(bool enable_avs);
static void vmm_update_aging_degrade_info(bool enable_avs);
static void vmm_update_sft_table(bool enable_avs);
static int vmm_compare_ceiling(unsigned int OPP, unsigned int vol, unsigned int sign, enum AVS_SUBSYS mode);

static unsigned int vmm_cal_avs_phase1(unsigned int OPP, unsigned int efuse_bin, enum AVS_SUBSYS mode);
static unsigned int vmm_comp_cross_avs_phase1(unsigned int OPP);
static unsigned int vmm_cal_cross_avs20_phase1(unsigned int OPP);
static void vmm_compare_cross_floor_phase1(bool enable_avs);
static int vmm_cvfs_reg_open(struct inode *inode, struct file *file);
static int vmm_cvfs_reg_show(struct seq_file *m, void *v);
static unsigned int vmm_dbg_clear_temp_margin(void);
static unsigned int vmm_dbg_clear_hvs_table(void);
#endif  // CONFIG_VMM_AVS_READY
int mtk_vmm_ctrl(struct cb_params *cb_para);
int mtk_vmm_notify_ut_ctrl(const char *val, const struct kernel_param *kp);
int mtk_vmm_ccf_ut_ctrl(const char *val, const struct kernel_param *kp);
int mtk_vmm_cvfs_ut_ctrl(const char *val, const struct kernel_param *kp);
int mtk_vmm_cvfs_ut_ctrl(const char *val, const struct kernel_param *kp);
int mtk_vmm_dump_debug_ctrl(const char *val, const struct kernel_param *kp);

static int update_cvfs_table(CVFSCounter *cnts, enum VMM_CVFS_USR_ID usrID, enum VMM_CVFS_SEL_ID selID, int8_t vote)
{
	int ret = 0;
	uint8_t currVal = 0;

	if (cnts == NULL) {
		ret = CVFS_NULL_POINTER;
		goto updateEnd;
	}

	if (usrID < VMM_CVFS_USR_START || usrID >= VMM_CVFS_USR_MAX ||
		selID < VMM_CVFS_SEL_ID_START || selID >= VMM_CVFS_SEL_ID_END) {
		ret = CVFS_INVALID_PARAM;
		goto updateEnd;
	}

	/* update UsrTable */
	currVal = GET_SEL_COUNT(cnts->user_count[usrID], selID);
	ret = CHECK_CVFS_VOTE_OVERFLOW(vote, currVal);
	if (ret != 0)
		goto updateEnd;

	ENCODE_USER_VOTE(cnts->user_count[usrID], selID, currVal+vote);

	/* update SumTable */
	currVal = GET_SEL_COUNT(cnts->sumSEL, selID);
	ret = CHECK_CVFS_VOTE_OVERFLOW(vote, currVal);
	if (ret != 0)
		goto updateEnd;

	ENCODE_USER_VOTE(cnts->sumSEL, selID, currVal+vote);
	ret = CHECK_CVFS_VOTE_TOGGLE(vote, currVal);

updateEnd:
	switch (ret) {
	case CVFS_NULL_POINTER:
		ISP_LOGE("cvfs_update null pointer");
		break;
	case CVFS_INVALID_PARAM:
		ISP_LOGE("cvfs_update invalid usrID: %d", usrID);
		break;
	case CVFS_POSITIVE_OVERFLOW:
	case CVFS_NEGATIVE_OVERFLOW:
		ISP_LOGE("cvfs_update overflow, vote:%d", vote);
		break;
	default:
		if (vmm_debug_dump) {
			ISP_LOGI("SUM cvfs: 0x%08x", cnts->sumSEL);
			ISP_LOGI("CAMSYS:0x%08x,IMGSYS:0x%08x,PDA:0x%08x,SENINF:0x%08x,UISP:0x%08x,VDE:0x%08x",
				cnts->user_count[VMM_CVFS_USR_CAMSYS],
				cnts->user_count[VMM_CVFS_USR_IMGSYS],
				cnts->user_count[VMM_CVFS_USR_PDA],
				cnts->user_count[VMM_CVFS_USR_SENINF],
				cnts->user_count[VMM_CVFS_USR_UISP],
				cnts->user_count[VMM_CVFS_USR_VDE]);
		}
		break;
	}

	return ret;
}

int vmm_enable_cvfs(enum VMM_CVFS_USR_ID user_id, enum VMM_CVFS_SEL_ID vmm_cvfs_sel_id)
{
	int ret = 0;
#if IS_ENABLED(CONFIG_MTK_HWCCF)
#if IS_ENABLED(CONFIG_VMM_AVS_READY)
	int hwccf_ret = 0;
#endif
#endif  // CONFIG_VMM_AVS_READY

	if (g_vmm_disable_cvfs)
		return ret;

	switch(vmm_cvfs_sel_id) {
	case VMM_CVFS_CAM_SEL:
	case VMM_CVFS_IMG_SEL:
		mutex_lock(&cvfs_mutex);
		ret = update_cvfs_table(&cvfsCNT, user_id, vmm_cvfs_sel_id, (int8_t)1);
		mutex_unlock(&cvfs_mutex);
		if (ret == CVFS_ENABLE_TOGGLE) {
			if (vmm_debug_dump)
				ISP_LOGI("do cvfs_enable, with %d", vmm_cvfs_sel_id);
#if IS_ENABLED(CONFIG_MTK_HWCCF)
#if IS_ENABLED(CONFIG_VMM_AVS_READY)
			hwccf_ret = hwccf_irq_voter_ctrl(
				MM_HWCCF, HW_CCF_BACKUP_GRP_0, HWCCF_VOTE,
				vmm_cvfs_sel_id == VMM_CVFS_CAM_SEL ? HW_CCF_BACKUP_CAM_SEL_VOTER_BIT :
				HW_CCF_BACKUP_IMG_SEL_VOTER_BIT);
			if (hwccf_ret) {
				ISP_LOGE("HWCCF cvfs unvoter failed, ret: %d", hwccf_ret);
				clkchk_external_dump();
				BUG_ON(1);
			}
#endif
#endif  // CONFIG_VMM_AVS_READY
		} else if (ret == CVFS_DISABLE_TOGGLE) {
			ISP_LOGE("vmm_enable should NOT disable %d", vmm_cvfs_sel_id);
			ret = CVFS_UPDATE_EXCEPTION;
		} else if (ret != CVFS_UPDATE_SUCCESS) {
			ISP_LOGE("vmm_enable failed, ret: %d", ret);
			vmm_cvfs_dump();  // temp use
		}
		break;
	case VMM_CVFS_IPE_SEL:
		if (vmm_debug_dump)
			ISP_LOGE("ap not support to vote ISP_SEL");
		break;
	case VMM_CVFS_VDE_SEL:
		ISP_LOGE("ap not support to vote VDE_SEL");
		break;
	default:
		ISP_LOGE("[user:%d] [sel:%d] unknown sel id", user_id, vmm_cvfs_sel_id);
		ret = CVFS_INVALID_PARAM;
		break;
	}

	return ret;
}
EXPORT_SYMBOL_GPL(vmm_enable_cvfs);

int vmm_disable_cvfs(enum VMM_CVFS_USR_ID user_id, enum VMM_CVFS_SEL_ID vmm_cvfs_sel_id)
{
	int ret = 0;
#if IS_ENABLED(CONFIG_MTK_HWCCF)
#if IS_ENABLED(CONFIG_VMM_AVS_READY)
	int hwccf_ret = 0;
#endif
#endif  // CONFIG_VMM_AVS_READY

	if (g_vmm_disable_cvfs)
		return ret;

	switch(vmm_cvfs_sel_id) {
	case VMM_CVFS_CAM_SEL:
	case VMM_CVFS_IMG_SEL:
		mutex_lock(&cvfs_mutex);
		ret = update_cvfs_table(&cvfsCNT, user_id, vmm_cvfs_sel_id, (int8_t)-1);
		mutex_unlock(&cvfs_mutex);
		if (ret == CVFS_DISABLE_TOGGLE) {
			if (vmm_debug_dump)
				ISP_LOGI("do cvfs_disable, with %d", vmm_cvfs_sel_id);
#if IS_ENABLED(CONFIG_MTK_HWCCF)
#if IS_ENABLED(CONFIG_VMM_AVS_READY)
			hwccf_ret = hwccf_irq_voter_ctrl(
				MM_HWCCF, HW_CCF_BACKUP_GRP_0, HWCCF_UNVOTE,
				vmm_cvfs_sel_id == VMM_CVFS_CAM_SEL ? HW_CCF_BACKUP_CAM_SEL_VOTER_BIT :
				HW_CCF_BACKUP_IMG_SEL_VOTER_BIT);
			if (hwccf_ret) {
				ISP_LOGE("HWCCF cvfs unvoter failed, ret: %d", hwccf_ret);
				clkchk_external_dump();
				BUG_ON(1);
			}
#endif
#endif  // CONFIG_VMM_AVS_READY
		} else if (ret == CVFS_ENABLE_TOGGLE) {
			ISP_LOGE("vmm_disable should NOT enable %d", vmm_cvfs_sel_id);
			ret = CVFS_UPDATE_EXCEPTION;
		} else if (ret != CVFS_UPDATE_SUCCESS) {
			ISP_LOGE("vmm_disable failed, ret: %d", ret);
			vmm_cvfs_dump();  // temp use
		}
		break;
	case VMM_CVFS_IPE_SEL:
		if (vmm_debug_dump)
			ISP_LOGE("ap not support to unvote IPE_SEL");
		break;
	case VMM_CVFS_VDE_SEL:
		ISP_LOGE("ap not support to unvote VDE_SEL");
		break;
	default:
		ISP_LOGE("[user:%d] [sel:%d] unknown sel id", user_id, vmm_cvfs_sel_id);
		ret = CVFS_INVALID_PARAM;
		break;
	}

	return ret;
}
EXPORT_SYMBOL_GPL(vmm_disable_cvfs);

int vmm_cvfs_dump(void)
{
	ISP_LOGI("vmm_cvfs_dump");

	return 0;
}
EXPORT_SYMBOL_GPL(vmm_cvfs_dump);

static int vmm_locked_buck_ctrl(bool enable)
{
	int ret = 0;

#if IS_ENABLED(CONFIG_MTK_HWCCF)
	int pre_cnt = vmm_user_counter;

	vmm_user_counter += (enable ? 1 : -1);
	if (vmm_debug_dump)
		ISP_LOGI("vmm_cnt: %d", vmm_user_counter);

	// Check if we're transitioning from 0 to 1 (enabling) or from 1 to 0 (disabling)
	if ((pre_cnt == 0 && vmm_user_counter == 1) || (pre_cnt == 1 && vmm_user_counter == 0)) {
		bool is_activating = (pre_cnt == 0 && vmm_user_counter == 1);
		ret = hwccf_irq_voter_ctrl(
				MM_HWCCF, HW_CCF_BACKUP_GRP_0,
				is_activating ? HWCCF_VOTE : HWCCF_UNVOTE, HW_CCF_BACKUP_AP_VOTER_BIT);
		if (ret) {
			ISP_LOGE("HWCCF_irq_voter_ctrl fail, ret: %d", ret);
			clkchk_external_dump();
			BUG_ON(1);
		}
	}
#endif

	return ret;
}

int mtk_vmm_ctrl_dbg_use(bool enable)
{
	int ret = 0;

#if IS_ENABLED(CONFIG_MTK_HWCCF)
	ISP_LOGI("[%s][%d] vmm mtk_vmm_ctrl_dbg_use[%u]", __func__, __LINE__, enable);

	ret = hwccf_irq_voter_ctrl(
				MM_HWCCF, HW_CCF_BACKUP_GRP_0,
				enable ? HWCCF_VOTE : HWCCF_UNVOTE, HW_CCF_BACKUP_MMDVFS_VOTER_BIT);
	if (ret) {
		ISP_LOGE("HWCCF_voter_ctrl fail, ret: %d", ret);
		clkchk_external_dump();
		BUG_ON(1);
	}
#endif

	return ret;
}
EXPORT_SYMBOL_GPL(mtk_vmm_ctrl_dbg_use);

static unsigned int mtk_vmm_get_chipid(void)
{
	struct device_node *node;
	struct tag_chipid *chip_id = NULL;
	int len;

	node = of_find_node_by_path("/chosen");
	if (!node)
		node = of_find_node_by_path("/chosen@0");

	if (node == NULL) {
		ISP_LOGE("vmm could not find chosen node");
		return -ENODEV;
	}

	chip_id = (struct tag_chipid *)of_get_property(node, "atag,chipid", &len);
	if (!chip_id) {
		ISP_LOGE("vmm could not find atag, chipid in chosen");
		return -ENODEV;
	}

	ISP_LOGI("vmm get chip id: %d", chip_id->sw_ver);

	return chip_id->sw_ver;
}

static void vmm_check_overdrive_efuse(void)
{
	unsigned int val = EFUSE_OVERDRIVE_REG;

	ISP_LOGI("EFUSE_OV_REG: 0x%x", val);
	val = (val >> 14) & 0x3;
	switch (val) {
	case 0x0:
	case 0x1:
	case 0x2:
		vmm_ov_enable = true;
		break;
	case 0x3:
		vmm_ov_enable = false;
		break;
	default:
		vmm_ov_enable = true;
		break;
	}
}

#if IS_ENABLED(CONFIG_VMM_AVS_READY)
static bool vmm_check_efuse_valid(void)
{
	ISP_LOGI("EFUSE_ISP_VMIN_REG: %d", EFUSE_ISP_VMIN_REG);
	ISP_LOGI("EFUSE_VDE_VMIN_REG: %d", EFUSE_VDE_VMIN_REG);
	if (ISP_575_VBIN_VAL < 4 || ISP_600_VBIN_VAL < 4 ||
		ISP_650_VBIN_VAL < 4 || ISP_700_VBIN_VAL < 4 ||
		VDE_575_VBIN_VAL < 4 || VDE_600_VBIN_VAL < 4 ||
		VDE_650_VBIN_VAL < 4 || VDE_700_VBIN_VAL < 4) {
		ISP_LOGI("vmin efuse check fail. Disable AVS flow!");
		return false;
	}

	return true;
}

static unsigned int vmm_dump_voltage_cal(unsigned int reg_val, int temp_diff)
{
	unsigned int recover_degrade = 0;

	if (vmm_aging)
		recover_degrade = 1;
	else if (vmm_slttwo_deterioration)
		recover_degrade = 3;
	else if (vmm_extra_deterioration)
		recover_degrade = 5;

	if (vmm_check_efuse_valid() && !g_vmm_disable_avs)
		reg_val += recover_degrade - temp_diff;

	return reg_val*(VMM_ONE_STEP_MARGIN/1000);
}

static void vmm_update_cvfs_table(void)
{
	/* get efuse */
	bool enable_avs = false;

	/* check efuse valid */
	enable_avs = vmm_check_efuse_valid() || vmm_customer_mcl50;

	vmm_compare_cross_floor_phase1(enable_avs);

	vmm_update_sft_table(enable_avs);
	vmm_update_isp_avs_info(enable_avs);
	vmm_update_vde_avs20_info(enable_avs);
	vmm_update_isp_vde_avs20_info(enable_avs);
	vmm_update_aging_degrade_info(enable_avs);
}
#endif  // CONFIG_VMM_AVS_READY

int mtk_vmm_ctrl(struct cb_params *cb_para)
{
	int ret = 0;

	mutex_lock(&ctrl_mutex);
	if (vmm_debug_dump)
		ISP_LOGI("vmm_api, %d, %s", cb_para->onoff, cb_para->name);
	ret = vmm_locked_buck_ctrl(cb_para->onoff ? true : false);
	mutex_unlock(&ctrl_mutex);

	return ret;
}

static int vmm_notifier_probe(struct platform_device *pdev)
{
	int ret;
	struct device *dev = &pdev->dev;
	u32 pd_id;
	struct resource *res;
	void __iomem *base;
	unsigned int val;
#if IS_ENABLED(CONFIG_VMM_AVS_READY)
	struct device_node *np = of_find_node_by_path("/chosen");

	vmm_aging = false;
	vmm_slttwo_deterioration = false;
	vmm_extra_deterioration = false;
	vmm_customer_mcl50 = false;
	g_vmm_avs_dbg_flag = 0;
#endif  // CONFIG_VMM_AVS_READY

	vmm_debug_dump = false;
	vmm_ov_enable = false;

	ret = of_property_read_u32(dev->of_node, "pd-id", &pd_id);
	if (ret) {
		ISP_LOGE("vmm property read fail(%d)", ret);
		return -ENODEV;
	}

	for (int i = 0; i < 3; i++) {
		res = platform_get_resource(pdev, IORESOURCE_MEM, i);
		if (!res) {
			ISP_LOGE("no mem resource %d", i);
			return -ENODEV;
		}
		base = devm_ioremap_resource(&pdev->dev, res);
		if (IS_ERR(base)) {
			ISP_LOGE("failed to ioremap resource %d", i);
			return PTR_ERR(base);
		}
		switch (i) {
		case 0:
			vmm_regs.vmm_efuse_va = base;
			break;
		case 1:
			vmm_regs.vmm_cvfs_va = base;
			break;
		case 2:
			vmm_regs.vmm_ov_va = base;
			break;
		}
	}

#if IS_ENABLED(CONFIG_VMM_AVS_READY)
	vmm_aging = of_property_read_bool(dev->of_node, "vmm-aging");
	if (vmm_aging)
		ISP_LOGI("vmm aging load enabled");

	vmm_slttwo_deterioration =
		of_property_read_bool(dev->of_node, "vmm-slttwo-deterioration");
	if (vmm_slttwo_deterioration)
		ISP_LOGI("vmm slt2 deterioration load enabled");

	vmm_extra_deterioration =
		of_property_read_bool(dev->of_node, "vmm-extra-deterioration");
	if (vmm_extra_deterioration)
		ISP_LOGI("vmm slt2 avsq deterioration load enabled");

	if (!np)
		np = of_find_node_by_path("/chosen@0");
	if (!np)
		ISP_LOGE("vmm cannot find chosen node");
	if (np && of_property_read_bool(np, "mtk-force-mcl50")) {
		vmm_customer_mcl50 = true;
		writel_relaxed(0x1, VMM_CVFS_BASE + 0x494);  // write customized reg
		ISP_LOGI("vmm force mcl50 enabled");
	}
	vmm_customer_mcl50 = vmm_customer_mcl50 || (readl(VMM_CVFS_BASE + 0x494) & 0x1);
#endif  // CONFIG_VMM_AVS_READY

	ISP_LOGI("register mtk_vmm for hwccf api");
	register_mtk_clk_external_api_cb(CLK_REQUEST_VMM_CB, &mtk_vmm_ctrl, NULL);

	g_vmm_disable_avs = false;
	g_vmm_disable_cvfs = false;

	/* check A0 overdrive */
	if (mtk_vmm_get_chipid() == 0x0000)
		vmm_check_overdrive_efuse();

#if IS_ENABLED(CONFIG_VMM_AVS_READY)
	val = readl(VMM_CVFS_BASE + 0x490);
	g_vmm_avs_dbg_flag = val & 0x3;
	ISP_LOGI("vmm avs flag IC detect: %d", g_vmm_avs_dbg_flag);
	vmm_update_cvfs_table();
#endif  // CONFIG_VMM_AVS_READY

	/* vmm hwccf backup voter init & buck off */
	vmm_locked_buck_ctrl(true);
	vmm_locked_buck_ctrl(false);

	return 0;
}

#if IS_ENABLED(CONFIG_VMM_AVS_READY)
static const struct proc_ops vmm_cvfs_reg_fops = {
	.proc_open = vmm_cvfs_reg_open,
	.proc_read = seq_read,
	.proc_lseek = seq_lseek,
	.proc_release = single_release,
};
#endif  // CONFIG_VMM_AVS_READY

static const struct of_device_id of_vmm_notifier_match_tbl[] = {
	{
		.compatible = "mediatek,vmm_notifier_isp66",
	},
	{}
};

static struct platform_driver drv_vmm_notifier = {
	.probe = vmm_notifier_probe,
	.driver = {
		.name = "mtk-vmm-notifier-isp66",
		.of_match_table = of_vmm_notifier_match_tbl,
	},
};

static int __init mtk_vmm_notifier_init(void)
{
	s32 status;

	mutex_init(&ctrl_mutex);
	mutex_init(&cvfs_mutex);

	ISP_LOGI("[%s][%d] start\n", __func__, __LINE__);
	vmm_user_counter = 0;
	memset(&cvfsCNT, 0, sizeof(cvfsCNT));

	status = platform_driver_register(&drv_vmm_notifier);
	if (status) {
		pr_notice("Failed to register VMM dbg driver(%d)\n", status);
		return -ENODEV;
	}

#if IS_ENABLED(CONFIG_VMM_AVS_READY)
	proc_create("vmm_cvfs_reg", 0, NULL, &vmm_cvfs_reg_fops);
#endif  // CONFIG_VMM_AVS_READY

	return 0;
}

static void __exit mtk_vmm_notifier_exit(void)
{
	remove_proc_entry("vmm_cvfs_reg", NULL);
	platform_driver_unregister(&drv_vmm_notifier);
}

int vmm_isp_ctrl_notify(int openIsp)
{
	return 0;
}
EXPORT_SYMBOL_GPL(vmm_isp_ctrl_notify);

int mtk_vmm_wa_avs_hint(int retry)
{
	bool enable_avs = false;
#if IS_ENABLED(CONFIG_VMM_AVS_READY)
	int ret = 0;

	ISP_LOGI("vmm wa avs hint times: %d", retry);

	g_vmm_avs_dbg_flag = retry;

	if (retry == 1) {
#if IS_ENABLED(CONFIG_MTK_HWCCF)
		ret = hwccf_irq_voter_ctrl(
			MM_HWCCF, HW_CCF_BACKUP_GRP_0, HWCCF_UNVOTE, HW_CCF_BACKUP_CAM_SEL_VOTER_BIT);
		if (ret) {
			ISP_LOGE("HWCCF wa cvfs unvoter failed, ret: %d", ret);
			clkchk_external_dump();
			BUG_ON(1);
		}

		ret = hwccf_irq_voter_ctrl(
			MM_HWCCF, HW_CCF_BACKUP_GRP_0, HWCCF_UNVOTE, HW_CCF_BACKUP_IMG_SEL_VOTER_BIT);
		if (ret) {
			ISP_LOGE("HWCCF wa cvfs unvoter failed, ret: %d", ret);
			clkchk_external_dump();
			BUG_ON(1);
		}
#endif
		g_vmm_disable_cvfs = true;
		enable_avs = vmm_check_efuse_valid();
		vmm_update_isp_avs_info(enable_avs);
		vmm_update_vde_avs20_info(enable_avs);
		vmm_update_isp_vde_avs20_info(enable_avs);
		vmm_update_aging_degrade_info(enable_avs);
	} else if (retry >= 2) {
		g_vmm_disable_avs = true;
		g_vmm_disable_cvfs = true;
		vmm_dbg_clear_hvs_table();
		vmm_dbg_clear_temp_margin();
		memset(&avs20_diff, 0, sizeof(avs20_diff));
	}
#endif

	return ret;
}
EXPORT_SYMBOL_GPL(mtk_vmm_wa_avs_hint);

#if IS_ENABLED(CONFIG_VMM_AVS_READY)
static void vmm_update_isp_avs_info(bool enable_avs)
{
	if (enable_avs == false)
		return;

	/* vmin */
	AVS_PHASE1_VMIN_1_VAL.Bits.AVS_PHASE1_OPP0 =
		vmm_cal_avs_phase1(OPP_LEVEL_0, 0, VMM_AVS_ISP);
	AVS_PHASE1_VMIN_1_VAL.Bits.AVS_PHASE1_OPP1 =
		vmm_cal_avs_phase1(OPP_LEVEL_1, ISP_575_VBIN_VAL, VMM_AVS_ISP);
	AVS_PHASE1_VMIN_1_VAL.Bits.AVS_PHASE1_OPP2 =
		vmm_cal_avs_phase1(OPP_LEVEL_2, ISP_600_VBIN_VAL, VMM_AVS_ISP);
	AVS_PHASE1_VMIN_1_VAL.Bits.AVS_PHASE1_OPP3 =
		vmm_cal_avs_phase1(OPP_LEVEL_3, ISP_650_VBIN_VAL, VMM_AVS_ISP);
	VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_1);
	AVS_PHASE1_VMIN_2_VAL.Bits.AVS_PHASE1_OPP4 =
		vmm_cal_avs_phase1(OPP_LEVEL_4, ISP_700_VBIN_VAL, VMM_AVS_ISP);
	AVS_PHASE1_VMIN_2_VAL.Bits.AVS_PHASE1_OPP5 =
		vmm_cal_avs_phase1(OPP_LEVEL_5, 0, VMM_AVS_ISP);

	/* temp margin */
	/* OPP_lvl 0: non avs opp */
	AVS_MARGIN_TEMP_OPP0_1_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z1 = 0;
	AVS_MARGIN_TEMP_OPP0_1_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z2 = 0;
	AVS_MARGIN_TEMP_OPP0_1_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z3 = 0;
	AVS_MARGIN_TEMP_OPP0_1_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP0_1);

	AVS_MARGIN_TEMP_OPP0_2_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z5 = 0;
	AVS_MARGIN_TEMP_OPP0_2_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP0_2);

	AVS_MARGIN_TEMP_OPP1_1_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z1 = 0;
	AVS_MARGIN_TEMP_OPP1_1_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z2 = 0;
	AVS_MARGIN_TEMP_OPP1_1_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z3 = avs20_diff[VMM_AVS_ISP][OPP_LEVEL_1];
	AVS_MARGIN_TEMP_OPP1_1_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP1_1);

	AVS_MARGIN_TEMP_OPP1_2_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z5 = 0;
	AVS_MARGIN_TEMP_OPP1_2_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP1_2);

	AVS_MARGIN_TEMP_OPP2_1_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z1 = 0;
	AVS_MARGIN_TEMP_OPP2_1_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z2 = 0;
	AVS_MARGIN_TEMP_OPP2_1_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z3 = avs20_diff[VMM_AVS_ISP][OPP_LEVEL_2];
	AVS_MARGIN_TEMP_OPP2_1_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP2_1);

	AVS_MARGIN_TEMP_OPP2_2_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z5 = 0;
	AVS_MARGIN_TEMP_OPP2_2_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP2_2);

	AVS_MARGIN_TEMP_OPP3_1_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z1 = 0;
	AVS_MARGIN_TEMP_OPP3_1_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z2 = 0;
	AVS_MARGIN_TEMP_OPP3_1_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z3 = avs20_diff[VMM_AVS_ISP][OPP_LEVEL_3];
	AVS_MARGIN_TEMP_OPP3_1_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP3_1);

	AVS_MARGIN_TEMP_OPP3_2_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z5 = 0;
	AVS_MARGIN_TEMP_OPP3_2_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP3_2);

	AVS_MARGIN_TEMP_OPP4_1_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z1 = 0;
	AVS_MARGIN_TEMP_OPP4_1_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z2 = 0;
	AVS_MARGIN_TEMP_OPP4_1_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z3 = avs20_diff[VMM_AVS_ISP][OPP_LEVEL_4];
	AVS_MARGIN_TEMP_OPP4_1_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP4_1);

	AVS_MARGIN_TEMP_OPP4_2_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z5 = 0;
	AVS_MARGIN_TEMP_OPP4_2_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP4_2);
	/* OPP_lvl 5: non avs opp */
	AVS_MARGIN_TEMP_OPP5_1_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z1 = 0;
	AVS_MARGIN_TEMP_OPP5_1_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z2 = 0;
	AVS_MARGIN_TEMP_OPP5_1_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z3 = 0;
	AVS_MARGIN_TEMP_OPP5_1_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP5_1);

	AVS_MARGIN_TEMP_OPP5_2_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z5 = 0;
	AVS_MARGIN_TEMP_OPP5_2_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP5_2);

	/* lower bound vmin */
	AVS_PHASE1_VMIN_1_partial_VAL.Bits.AVS_PHASE1_OPP0_partial =
		AVS_PHASE1_VMIN_1_VAL.Bits.AVS_PHASE1_OPP0;
	AVS_PHASE1_VMIN_1_partial_VAL.Bits.AVS_PHASE1_OPP1_partial =
		AVS_PHASE1_VMIN_1_VAL.Bits.AVS_PHASE1_OPP1 - CVFS_TARGET;
	AVS_PHASE1_VMIN_1_partial_VAL.Bits.AVS_PHASE1_OPP2_partial =
		AVS_PHASE1_VMIN_1_VAL.Bits.AVS_PHASE1_OPP2 - CVFS_TARGET;
	AVS_PHASE1_VMIN_1_partial_VAL.Bits.AVS_PHASE1_OPP3_partial =
		AVS_PHASE1_VMIN_1_VAL.Bits.AVS_PHASE1_OPP3;
	VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_1_partial);
	AVS_PHASE1_VMIN_2_partial_VAL.Bits.AVS_PHASE1_OPP4_partial =
		AVS_PHASE1_VMIN_2_VAL.Bits.AVS_PHASE1_OPP4;
	AVS_PHASE1_VMIN_2_partial_VAL.Bits.AVS_PHASE1_OPP5_partial =
		AVS_PHASE1_VMIN_2_VAL.Bits.AVS_PHASE1_OPP5;

	/* lower bound temp */
	AVS_MARGIN_TEMP_OPP0_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP0_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP0_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP0_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP0_partial_1);

	AVS_MARGIN_TEMP_OPP0_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP0_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP0_partial_2);

	AVS_MARGIN_TEMP_OPP1_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP1_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP1_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z3_partial = avs20_diff[VMM_AVS_ISP][OPP_LEVEL_1];
	AVS_MARGIN_TEMP_OPP1_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP1_partial_1);

	AVS_MARGIN_TEMP_OPP1_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP1_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP1_partial_2);

	AVS_MARGIN_TEMP_OPP2_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP2_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP2_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z3_partial = avs20_diff[VMM_AVS_ISP][OPP_LEVEL_2];
	AVS_MARGIN_TEMP_OPP2_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP2_partial_1);

	AVS_MARGIN_TEMP_OPP2_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP2_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP2_partial_2);

	AVS_MARGIN_TEMP_OPP3_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP3_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP3_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z3_partial = avs20_diff[VMM_AVS_ISP][OPP_LEVEL_3];
	AVS_MARGIN_TEMP_OPP3_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP3_partial_1);

	AVS_MARGIN_TEMP_OPP3_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP3_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP3_partial_2);

	AVS_MARGIN_TEMP_OPP4_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP4_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP4_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z3_partial = avs20_diff[VMM_AVS_ISP][OPP_LEVEL_4];
	AVS_MARGIN_TEMP_OPP4_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP4_partial_1);

	AVS_MARGIN_TEMP_OPP4_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP4_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP4_partial_2);

	AVS_MARGIN_TEMP_OPP5_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP5_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP5_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP5_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP5_partial_1);

	AVS_MARGIN_TEMP_OPP5_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP5_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP5_partial_2);
}

static void vmm_update_vde_avs20_info(bool enable_avs)
{
	if (enable_avs == false)
		return;

	/* vmin */
	AVS_PHASE1_VMIN_2_VAL.Bits.AVS_PHASE1_OPP6 =
		vmm_cal_avs_phase1(OPP_LEVEL_1, VDE_575_VBIN_VAL, VMM_AVS_VDE);
	AVS_PHASE1_VMIN_2_VAL.Bits.AVS_PHASE1_OPP7 =
		vmm_cal_avs_phase1(OPP_LEVEL_2, VDE_600_VBIN_VAL, VMM_AVS_VDE);
	VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_2);
	AVS_PHASE1_VMIN_3_VAL.Bits.AVS_PHASE1_OPP8 =
		vmm_cal_avs_phase1(OPP_LEVEL_3, VDE_650_VBIN_VAL, VMM_AVS_VDE);
	AVS_PHASE1_VMIN_3_VAL.Bits.AVS_PHASE1_OPP9 =
		vmm_cal_avs_phase1(OPP_LEVEL_4, VDE_700_VBIN_VAL, VMM_AVS_VDE);

	/* temp margin */
	AVS_MARGIN_TEMP_OPP6_1_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z1 = 0;
	AVS_MARGIN_TEMP_OPP6_1_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z2 = 0;
	AVS_MARGIN_TEMP_OPP6_1_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z3 = avs20_diff[VMM_AVS_VDE][OPP_LEVEL_1];
	AVS_MARGIN_TEMP_OPP6_1_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP6_1);

	AVS_MARGIN_TEMP_OPP6_2_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z5 = 0;
	AVS_MARGIN_TEMP_OPP6_2_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP6_2);

	AVS_MARGIN_TEMP_OPP7_1_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z1 = 0;
	AVS_MARGIN_TEMP_OPP7_1_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z2 = 0;
	AVS_MARGIN_TEMP_OPP7_1_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z3 = avs20_diff[VMM_AVS_VDE][OPP_LEVEL_2];
	AVS_MARGIN_TEMP_OPP7_1_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP7_1);

	AVS_MARGIN_TEMP_OPP7_2_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z5 = 0;
	AVS_MARGIN_TEMP_OPP7_2_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP7_2);

	AVS_MARGIN_TEMP_OPP8_1_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z1 = 0;
	AVS_MARGIN_TEMP_OPP8_1_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z2 = 0;
	AVS_MARGIN_TEMP_OPP8_1_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z3 = avs20_diff[VMM_AVS_VDE][OPP_LEVEL_3];
	AVS_MARGIN_TEMP_OPP8_1_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP8_1);

	AVS_MARGIN_TEMP_OPP8_2_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z5 = 0;
	AVS_MARGIN_TEMP_OPP8_2_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP8_2);

	AVS_MARGIN_TEMP_OPP9_1_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z1 = 0;
	AVS_MARGIN_TEMP_OPP9_1_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z2 = 0;
	AVS_MARGIN_TEMP_OPP9_1_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z3 = avs20_diff[VMM_AVS_VDE][OPP_LEVEL_4];
	AVS_MARGIN_TEMP_OPP9_1_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP9_1);

	AVS_MARGIN_TEMP_OPP9_2_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z5 = 0;
	AVS_MARGIN_TEMP_OPP9_2_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP9_2);

	/* lower bound vmin */
	AVS_PHASE1_VMIN_2_partial_VAL.Bits.AVS_PHASE1_OPP6_partial =
		AVS_PHASE1_VMIN_2_VAL.Bits.AVS_PHASE1_OPP6;
	AVS_PHASE1_VMIN_2_partial_VAL.Bits.AVS_PHASE1_OPP7_partial =
		AVS_PHASE1_VMIN_2_VAL.Bits.AVS_PHASE1_OPP7;
	VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_2_partial);
	AVS_PHASE1_VMIN_3_partial_VAL.Bits.AVS_PHASE1_OPP8_partial =
		AVS_PHASE1_VMIN_3_VAL.Bits.AVS_PHASE1_OPP8;
	AVS_PHASE1_VMIN_3_partial_VAL.Bits.AVS_PHASE1_OPP9_partial =
		AVS_PHASE1_VMIN_3_VAL.Bits.AVS_PHASE1_OPP9;

	/* lower bound temp margin */
	AVS_MARGIN_TEMP_OPP6_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP6_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP6_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z3_partial = avs20_diff[VMM_AVS_VDE][OPP_LEVEL_1];
	AVS_MARGIN_TEMP_OPP6_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP6_partial_1);

	AVS_MARGIN_TEMP_OPP6_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP6_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP6_partial_2);

	AVS_MARGIN_TEMP_OPP7_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP7_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP7_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z3_partial = avs20_diff[VMM_AVS_VDE][OPP_LEVEL_2];
	AVS_MARGIN_TEMP_OPP7_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP7_partial_1);

	AVS_MARGIN_TEMP_OPP9_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP9_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP9_partial_2);

	AVS_MARGIN_TEMP_OPP8_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP8_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP8_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z3_partial = avs20_diff[VMM_AVS_VDE][OPP_LEVEL_3];
	AVS_MARGIN_TEMP_OPP8_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP8_partial_1);

	AVS_MARGIN_TEMP_OPP8_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP8_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP8_partial_2);

	AVS_MARGIN_TEMP_OPP9_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP9_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP9_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z3_partial = avs20_diff[VMM_AVS_VDE][OPP_LEVEL_4];
	AVS_MARGIN_TEMP_OPP9_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP9_partial_1);

	AVS_MARGIN_TEMP_OPP9_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP9_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP9_partial_2);
}

static void vmm_update_isp_vde_avs20_info(bool enable_avs)
{
	if (enable_avs == false)
		return;

	/* vmin */
	AVS_PHASE1_VMIN_3_VAL.Bits.AVS_PHASE1_OPP10 =
		vmm_cal_cross_avs20_phase1(OPP_LEVEL_1);
	AVS_PHASE1_VMIN_3_VAL.Bits.AVS_PHASE1_OPP11 =
		vmm_cal_cross_avs20_phase1(OPP_LEVEL_2);
	VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_3);
	AVS_PHASE1_VMIN_4_VAL.Bits.AVS_PHASE1_OPP12 =
		vmm_cal_cross_avs20_phase1(OPP_LEVEL_3);
	AVS_PHASE1_VMIN_4_VAL.Bits.AVS_PHASE1_OPP13 =
		vmm_cal_cross_avs20_phase1(OPP_LEVEL_4);
	VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_4);

	/* temp margin */
	AVS_MARGIN_TEMP_OPP10_1_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z1 = 0;
	AVS_MARGIN_TEMP_OPP10_1_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z2 = 0;
	AVS_MARGIN_TEMP_OPP10_1_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z3 = cross_avs20_diff[OPP_LEVEL_1];
	AVS_MARGIN_TEMP_OPP10_1_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP10_1);

	AVS_MARGIN_TEMP_OPP10_2_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z5 = 0;
	AVS_MARGIN_TEMP_OPP10_2_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP10_2);

	AVS_MARGIN_TEMP_OPP11_1_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z1 = 0;
	AVS_MARGIN_TEMP_OPP11_1_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z2 = 0;
	AVS_MARGIN_TEMP_OPP11_1_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z3 = cross_avs20_diff[OPP_LEVEL_2];
	AVS_MARGIN_TEMP_OPP11_1_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP11_1);

	AVS_MARGIN_TEMP_OPP11_2_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z5 = 0;
	AVS_MARGIN_TEMP_OPP11_2_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP11_2);

	AVS_MARGIN_TEMP_OPP12_1_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z1 = 0;
	AVS_MARGIN_TEMP_OPP12_1_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z2 = 0;
	AVS_MARGIN_TEMP_OPP12_1_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z3 = cross_avs20_diff[OPP_LEVEL_3];
	AVS_MARGIN_TEMP_OPP12_1_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP12_1);

	AVS_MARGIN_TEMP_OPP12_2_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z5 = 0;
	AVS_MARGIN_TEMP_OPP12_2_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP12_2);

	AVS_MARGIN_TEMP_OPP13_1_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z1 = 0;
	AVS_MARGIN_TEMP_OPP13_1_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z2 = 0;
	AVS_MARGIN_TEMP_OPP13_1_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z3 = cross_avs20_diff[OPP_LEVEL_4];
	AVS_MARGIN_TEMP_OPP13_1_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP13_1);

	AVS_MARGIN_TEMP_OPP13_2_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z5 = 0;
	AVS_MARGIN_TEMP_OPP13_2_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP13_2);

	/* lower bound vmin */
	AVS_PHASE1_VMIN_3_partial_VAL.Bits.AVS_PHASE1_OPP10_partial =
		AVS_PHASE1_VMIN_3_VAL.Bits.AVS_PHASE1_OPP10;
	AVS_PHASE1_VMIN_3_partial_VAL.Bits.AVS_PHASE1_OPP11_partial =
		AVS_PHASE1_VMIN_3_VAL.Bits.AVS_PHASE1_OPP11;
	VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_3_partial);
	AVS_PHASE1_VMIN_4_partial_VAL.Bits.AVS_PHASE1_OPP12_partial =
		AVS_PHASE1_VMIN_4_VAL.Bits.AVS_PHASE1_OPP12;
	AVS_PHASE1_VMIN_4_partial_VAL.Bits.AVS_PHASE1_OPP13_partial =
		AVS_PHASE1_VMIN_4_VAL.Bits.AVS_PHASE1_OPP13;
	VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_4_partial);

	/* lower bound temp */
	AVS_MARGIN_TEMP_OPP10_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP10_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP10_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z3_partial = cross_avs20_diff[OPP_LEVEL_1];
	AVS_MARGIN_TEMP_OPP10_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP10_partial_1);

	AVS_MARGIN_TEMP_OPP10_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP10_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP10_partial_2);

	AVS_MARGIN_TEMP_OPP11_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP11_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP11_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z3_partial = cross_avs20_diff[OPP_LEVEL_2];
	AVS_MARGIN_TEMP_OPP11_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP11_partial_1);

	AVS_MARGIN_TEMP_OPP11_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP11_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP11_partial_2);

	AVS_MARGIN_TEMP_OPP12_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP12_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP12_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z3_partial = cross_avs20_diff[OPP_LEVEL_3];
	AVS_MARGIN_TEMP_OPP12_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP12_partial_1);

	AVS_MARGIN_TEMP_OPP12_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP12_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP12_partial_2);

	AVS_MARGIN_TEMP_OPP13_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP13_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP13_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z3_partial = cross_avs20_diff[OPP_LEVEL_4];
	AVS_MARGIN_TEMP_OPP13_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP13_partial_1);

	AVS_MARGIN_TEMP_OPP13_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP13_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP13_partial_2);
}

static void vmm_update_aging_degrade_info(bool enable_avs)
{
	if (enable_avs == false)
		return;

	AVS_MARGIN_AGING_1_VAL.Bits.AVS_MARGIN_AGING_OPP0 = FORCE_ZERO;
	AVS_MARGIN_AGING_1_VAL.Bits.AVS_MARGIN_AGING_OPP1 = FORCE_ZERO;
	AVS_MARGIN_AGING_1_VAL.Bits.AVS_MARGIN_AGING_OPP2 = FORCE_ZERO;
	AVS_MARGIN_AGING_1_VAL.Bits.AVS_MARGIN_AGING_OPP3 = FORCE_ZERO;
	AVS_MARGIN_AGING_1_VAL.Bits.AVS_MARGIN_AGING_OPP4 = FORCE_ZERO;
	AVS_MARGIN_AGING_1_VAL.Bits.AVS_MARGIN_AGING_OPP5 = FORCE_ZERO;
	AVS_MARGIN_AGING_1_VAL.Bits.AVS_MARGIN_AGING_OPP6 = FORCE_ZERO;
	AVS_MARGIN_AGING_1_VAL.Bits.AVS_MARGIN_AGING_OPP7 = FORCE_ZERO;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_AGING_1);

	AVS_MARGIN_AGING_2_VAL.Bits.AVS_MARGIN_AGING_OPP8 = FORCE_ZERO;
	AVS_MARGIN_AGING_2_VAL.Bits.AVS_MARGIN_AGING_OPP9 = FORCE_ZERO;
	AVS_MARGIN_AGING_2_VAL.Bits.AVS_MARGIN_AGING_OPP10 = FORCE_ZERO;
	AVS_MARGIN_AGING_2_VAL.Bits.AVS_MARGIN_AGING_OPP11 = FORCE_ZERO;
	AVS_MARGIN_AGING_2_VAL.Bits.AVS_MARGIN_AGING_OPP12 = FORCE_ZERO;
	AVS_MARGIN_AGING_2_VAL.Bits.AVS_MARGIN_AGING_OPP13 = FORCE_ZERO;
	AVS_MARGIN_AGING_2_VAL.Bits.AVS_MARGIN_AGING_OPP14 = FORCE_ZERO;
	AVS_MARGIN_AGING_2_VAL.Bits.AVS_MARGIN_AGING_OPP15 = FORCE_ZERO;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_AGING_2);

	AVS_MARGIN_AGING_1_partial_VAL.Bits.AVS_MARGIN_AGING_OPP0_partial = FORCE_ZERO;
	AVS_MARGIN_AGING_1_partial_VAL.Bits.AVS_MARGIN_AGING_OPP1_partial = FORCE_ZERO;
	AVS_MARGIN_AGING_1_partial_VAL.Bits.AVS_MARGIN_AGING_OPP2_partial = FORCE_ZERO;
	AVS_MARGIN_AGING_1_partial_VAL.Bits.AVS_MARGIN_AGING_OPP3_partial = FORCE_ZERO;
	AVS_MARGIN_AGING_1_partial_VAL.Bits.AVS_MARGIN_AGING_OPP4_partial = FORCE_ZERO;
	AVS_MARGIN_AGING_1_partial_VAL.Bits.AVS_MARGIN_AGING_OPP5_partial = FORCE_ZERO;
	AVS_MARGIN_AGING_1_partial_VAL.Bits.AVS_MARGIN_AGING_OPP6_partial = FORCE_ZERO;
	AVS_MARGIN_AGING_1_partial_VAL.Bits.AVS_MARGIN_AGING_OPP7_partial = FORCE_ZERO;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_AGING_1_partial);

	AVS_MARGIN_AGING_2_partial_VAL.Bits.AVS_MARGIN_AGING_OPP8_partial = FORCE_ZERO;
	AVS_MARGIN_AGING_2_partial_VAL.Bits.AVS_MARGIN_AGING_OPP9_partial = FORCE_ZERO;
	AVS_MARGIN_AGING_2_partial_VAL.Bits.AVS_MARGIN_AGING_OPP10_partial = FORCE_ZERO;
	AVS_MARGIN_AGING_2_partial_VAL.Bits.AVS_MARGIN_AGING_OPP11_partial = FORCE_ZERO;
	AVS_MARGIN_AGING_2_partial_VAL.Bits.AVS_MARGIN_AGING_OPP12_partial = FORCE_ZERO;
	AVS_MARGIN_AGING_2_partial_VAL.Bits.AVS_MARGIN_AGING_OPP13_partial = FORCE_ZERO;
	AVS_MARGIN_AGING_2_partial_VAL.Bits.AVS_MARGIN_AGING_OPP14_partial = FORCE_ZERO;
	AVS_MARGIN_AGING_2_partial_VAL.Bits.AVS_MARGIN_AGING_OPP15_partial = FORCE_ZERO;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_AGING_2_partial);
}

static unsigned int vmm_cal_avs_phase1(unsigned int OPP, unsigned int efuse_bin, enum AVS_SUBSYS mode)
{
	unsigned int result_vol = 0;
	unsigned int vmm_sign = 0;
	unsigned int degrade = 0;
	bool has_deterioration = vmm_slttwo_deterioration || vmm_extra_deterioration;

	switch (OPP) {
	case OPP_LEVEL_0:
		result_vol = SIGNED_OFF_575V;
		if (vmm_customer_mcl50)
			result_vol = vmm_mcl50[mode][OPP];
		return MARGIN_TO_STEP(result_vol);
	case OPP_LEVEL_1:
		result_vol = ATE_575V;
		vmm_sign = SIGNED_OFF_575V;
		result_vol += g_vmm_avs_dbg_flag >= 1 ? STEP_TO_MARGIN(ISP_DBG_MARGIN) : 0;
		break;
	case OPP_LEVEL_2:
		result_vol = ATE_600V;
		vmm_sign = SIGNED_OFF_600V;
		break;
	case OPP_LEVEL_3:
		result_vol = ATE_650V;
		vmm_sign = SIGNED_OFF_650V;
		break;
	case OPP_LEVEL_4:
		result_vol = ATE_700V;
		vmm_sign = SIGNED_OFF_700V;
		break;
	case OPP_LEVEL_5:
		/* Use ATE voltage if deterioration detected, otherwise use signed-off voltage */
		result_vol = has_deterioration ? ATE_950V : SIGNED_OFF_950V;

		/* Apply voltage adjustments only when no deterioration */
		if (!has_deterioration) {
			if (vmm_customer_mcl50)
				result_vol = vmm_mcl50[mode][OPP];
		}

		return MARGIN_TO_STEP(result_vol);
	default:
		return SIGNED_OFF_950V_NORM;
	}

	if (vmm_customer_mcl50)
		return MARGIN_TO_STEP(vmm_mcl50[mode][OPP]);

	if (efuse_bin >= ATE_BASE_BIN)
		result_vol = result_vol - (efuse_bin-ATE_BASE_BIN) * VMM_ONE_STEP_MARGIN;

	/* Margin */
	switch (mode) {
	case VMM_AVS_ISP:
		result_vol = (ISP_SFT_SIGNOFF_FLAG >> (4-OPP)) & 0x1 ? vmm_sign + STEP_TO_MARGIN(TEMP_MARGIN_DIFF) :
			result_vol + ISP_CONST_MARGIN_MICROVOLT + STEP_TO_MARGIN(isp_mssv_margin[OPP])
			+ STEP_TO_MARGIN(isp_sft_margin[OPP]);
		break;
	case VMM_AVS_VDE:
		result_vol = result_vol + VDE_CONST_MARGIN_MICROVOLT + STEP_TO_MARGIN(vde_mssv_margin[OPP])
				+ STEP_TO_MARGIN(vde_temperature_margin[TEMP_ZONE_2][OPP]);
		break;
	default:
		return SIGNED_OFF_950V_NORM;
	}

	if (vmm_aging) {
		degrade = AGING_DEGRADE_MICROVOLT;
	} else if (vmm_slttwo_deterioration) {
		degrade = SLTTWO_DEGRADE_MICROVOLT;
		vmm_sign = vmm_sign*95/100;
	} else if (vmm_extra_deterioration) {
		degrade = EXTRA_DEGRADE_MICROVOLT;
		vmm_sign = vmm_sign*95/100;
	}
	/* Degrade */
	result_vol = result_vol-degrade;
	/* Floor */
	switch (mode) {
	case VMM_AVS_ISP:
		result_vol = result_vol < (vmm_sign-STEP_TO_MARGIN(isp_avs20_floor_margin[OPP])) ?
				(vmm_sign-STEP_TO_MARGIN(isp_avs20_floor_margin[OPP])) : result_vol;
		break;
	case VMM_AVS_VDE:
		result_vol = result_vol < (vmm_sign-STEP_TO_MARGIN(vde_avs20_floor_margin[OPP])) ?
				(vmm_sign-STEP_TO_MARGIN(vde_avs20_floor_margin[OPP])) : result_vol;
		break;
	default:
		return SIGNED_OFF_950V_NORM;
	}

	/* Normalize Voltage to PMIC_STEP */
	result_vol = VMM_ROUNDUP(result_vol, VMM_ONE_STEP_MARGIN);
	/* Ceil */
	result_vol = vmm_compare_ceiling(OPP, result_vol, vmm_sign, mode) ?
		vmm_sign : result_vol;

	return MARGIN_TO_STEP(result_vol);
}

static unsigned int vmm_comp_cross_avs_phase1(unsigned int OPP)
{
	unsigned int result_vol = 0;
	unsigned int efuse_isp = 0;
	unsigned int efuse_vde = 0;

	switch (OPP) {
	case OPP_LEVEL_1:
		efuse_isp = ISP_575_VBIN_VAL;
		efuse_vde = VDE_575_VBIN_VAL;
		break;
	case OPP_LEVEL_2:
		efuse_isp = ISP_600_VBIN_VAL;
		efuse_vde = VDE_600_VBIN_VAL;
		break;
	case OPP_LEVEL_3:
		efuse_isp = ISP_650_VBIN_VAL;
		efuse_vde = VDE_650_VBIN_VAL;
		break;
	case OPP_LEVEL_4:
		efuse_isp = ISP_700_VBIN_VAL;
		efuse_vde = VDE_700_VBIN_VAL;
		break;
	default:
		return 0;
	}

	result_vol = (vmm_cal_avs_phase1(OPP, efuse_isp, VMM_AVS_ISP) >
				 vmm_cal_avs_phase1(OPP, efuse_vde, VMM_AVS_VDE)) ?
				 vmm_cal_avs_phase1(OPP, efuse_isp, VMM_AVS_ISP) :
				 vmm_cal_avs_phase1(OPP, efuse_vde, VMM_AVS_VDE);

	return result_vol;
}

static unsigned int vmm_cal_cross_avs20_phase1(unsigned int OPP)
{
	unsigned int result_vol = 0;
	unsigned int vmm_sign = 0;

	switch (OPP) {
	case OPP_LEVEL_1:
		vmm_sign = SIGNED_OFF_575V_NORM;
		break;
	case OPP_LEVEL_2:
		vmm_sign = SIGNED_OFF_600V_NORM;
		break;
	case OPP_LEVEL_3:
		vmm_sign = SIGNED_OFF_650V_NORM;
		break;
	case OPP_LEVEL_4:
		vmm_sign = SIGNED_OFF_700V_NORM;
		break;
	default:
		return 0;
	}

	if (vmm_customer_mcl50)
		return MARGIN_TO_STEP(vmm_cross_mcl50[OPP]);

	result_vol = vmm_comp_cross_avs_phase1(OPP) > (vmm_sign - cross_avs20_floor_margin[OPP]) ?
		vmm_comp_cross_avs_phase1(OPP) : (vmm_sign - cross_avs20_floor_margin[OPP]);

	/* result_vol <= vmm_sign */
	if (result_vol == vmm_sign)
		cross_avs20_diff[OPP] = (avs20_diff[VMM_AVS_ISP][OPP] > avs20_diff[VMM_AVS_VDE][OPP]) ?
			avs20_diff[VMM_AVS_VDE][OPP] : avs20_diff[VMM_AVS_ISP][OPP];
	else
		cross_avs20_diff[OPP] = TEMP_MARGIN_DIFF;

	return result_vol;
}

static void vmm_compare_cross_floor_phase1(bool enable_avs)
{
	unsigned int degrade = 0;
	if (enable_avs == false)
		return;

	/* Initialize vmm_cross_mcl50 array */
	vmm_cross_mcl50[OPP_LEVEL_0] = 575000;
	vmm_cross_mcl50[OPP_LEVEL_5] = 950000;
	for (int i = OPP_LEVEL_1; i <= OPP_LEVEL_4; i++) {
		vmm_cross_mcl50[i] = vmm_mcl50[VMM_AVS_ISP][i] > vmm_mcl50[VMM_AVS_VDE][i] ?
			vmm_mcl50[VMM_AVS_ISP][i] : vmm_mcl50[VMM_AVS_VDE][i];
	}

	if (vmm_aging)
		degrade = AGING_DEGRADE_STEP;
	else if (vmm_slttwo_deterioration)
		degrade = SLTTWO_DEGRADE_STEP;
	else if (vmm_extra_deterioration)
		degrade = EXTRA_DEGRADE_STEP;

	for (int i = OPP_LEVEL_0; i <= OPP_LEVEL_5; i++) {
		isp_avs20_floor_margin[i] = isp_avs20_floor_margin[i] + degrade;

		vde_avs20_floor_margin[i] = vde_avs20_floor_margin[i] + degrade;

		cross_avs20_floor_margin[i] = isp_avs20_floor_margin[i] > vde_avs20_floor_margin[i] ?
			 vde_avs20_floor_margin[i] : isp_avs20_floor_margin[i];
	}
}

static void vmm_update_sft_table(bool enable_avs)
{
	if (enable_avs == false)
		return;

	if (EFUSE_ISP_SFT_VERSION >= 1) {
		isp_sft_margin[OPP_LEVEL_1] = ISP_CAM_575_SFT_MARGIN;
		isp_sft_margin[OPP_LEVEL_2] = ISP_CAM_600_SFT_MARGIN;
		isp_sft_margin[OPP_LEVEL_3] = ISP_CAM_650_SFT_MARGIN;
		isp_sft_margin[OPP_LEVEL_4] = ISP_CAM_700_SFT_MARGIN;
	}
}

static unsigned int vmm_dbg_clear_temp_margin(void)
{
	/* Univ margin */
	AVS_MARGIN_TEMP_OPP0_1_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z1 = 0;
	AVS_MARGIN_TEMP_OPP0_1_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z2 = 0;
	AVS_MARGIN_TEMP_OPP0_1_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z3 = 0;
	AVS_MARGIN_TEMP_OPP0_1_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP0_1);

	AVS_MARGIN_TEMP_OPP0_2_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z5 = 0;
	AVS_MARGIN_TEMP_OPP0_2_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP0_2);

	AVS_MARGIN_TEMP_OPP1_1_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z1 = 0;
	AVS_MARGIN_TEMP_OPP1_1_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z2 = 0;
	AVS_MARGIN_TEMP_OPP1_1_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z3 = 0;
	AVS_MARGIN_TEMP_OPP1_1_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP1_1);

	AVS_MARGIN_TEMP_OPP1_2_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z5 = 0;
	AVS_MARGIN_TEMP_OPP1_2_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP1_2);

	AVS_MARGIN_TEMP_OPP2_1_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z1 = 0;
	AVS_MARGIN_TEMP_OPP2_1_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z2 = 0;
	AVS_MARGIN_TEMP_OPP2_1_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z3 = 0;
	AVS_MARGIN_TEMP_OPP2_1_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP2_1);

	AVS_MARGIN_TEMP_OPP2_2_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z5 = 0;
	AVS_MARGIN_TEMP_OPP2_2_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP2_2);

	AVS_MARGIN_TEMP_OPP3_1_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z1 = 0;
	AVS_MARGIN_TEMP_OPP3_1_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z2 = 0;
	AVS_MARGIN_TEMP_OPP3_1_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z3 = 0;
	AVS_MARGIN_TEMP_OPP3_1_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP3_1);

	AVS_MARGIN_TEMP_OPP3_2_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z5 = 0;
	AVS_MARGIN_TEMP_OPP3_2_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP3_2);

	AVS_MARGIN_TEMP_OPP4_1_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z1 = 0;
	AVS_MARGIN_TEMP_OPP4_1_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z2 = 0;
	AVS_MARGIN_TEMP_OPP4_1_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z3 = 0;
	AVS_MARGIN_TEMP_OPP4_1_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP4_1);

	AVS_MARGIN_TEMP_OPP4_2_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z5 = 0;
	AVS_MARGIN_TEMP_OPP4_2_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP4_2);

	AVS_MARGIN_TEMP_OPP5_1_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z1 = 0;
	AVS_MARGIN_TEMP_OPP5_1_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z2 = 0;
	AVS_MARGIN_TEMP_OPP5_1_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z3 = 0;
	AVS_MARGIN_TEMP_OPP5_1_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP5_1);

	AVS_MARGIN_TEMP_OPP5_2_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z5 = 0;
	AVS_MARGIN_TEMP_OPP5_2_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP5_2);

	AVS_MARGIN_TEMP_OPP6_1_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z1 = 0;
	AVS_MARGIN_TEMP_OPP6_1_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z2 = 0;
	AVS_MARGIN_TEMP_OPP6_1_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z3 = 0;
	AVS_MARGIN_TEMP_OPP6_1_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP6_1);

	AVS_MARGIN_TEMP_OPP6_2_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z5 = 0;
	AVS_MARGIN_TEMP_OPP6_2_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP6_2);

	AVS_MARGIN_TEMP_OPP7_1_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z1 = 0;
	AVS_MARGIN_TEMP_OPP7_1_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z2 = 0;
	AVS_MARGIN_TEMP_OPP7_1_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z3 = 0;
	AVS_MARGIN_TEMP_OPP7_1_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP7_1);

	AVS_MARGIN_TEMP_OPP7_2_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z5 = 0;
	AVS_MARGIN_TEMP_OPP7_2_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP7_2);

	AVS_MARGIN_TEMP_OPP8_1_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z1 = 0;
	AVS_MARGIN_TEMP_OPP8_1_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z2 = 0;
	AVS_MARGIN_TEMP_OPP8_1_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z3 = 0;
	AVS_MARGIN_TEMP_OPP8_1_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP8_1);

	AVS_MARGIN_TEMP_OPP8_2_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z5 = 0;
	AVS_MARGIN_TEMP_OPP8_2_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP8_2);

	AVS_MARGIN_TEMP_OPP9_1_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z1 = 0;
	AVS_MARGIN_TEMP_OPP9_1_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z2 = 0;
	AVS_MARGIN_TEMP_OPP9_1_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z3 = 0;
	AVS_MARGIN_TEMP_OPP9_1_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP9_1);

	AVS_MARGIN_TEMP_OPP9_2_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z5 = 0;
	AVS_MARGIN_TEMP_OPP9_2_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP9_2);

	AVS_MARGIN_TEMP_OPP10_1_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z1 = 0;
	AVS_MARGIN_TEMP_OPP10_1_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z2 = 0;
	AVS_MARGIN_TEMP_OPP10_1_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z3 = 0;
	AVS_MARGIN_TEMP_OPP10_1_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP10_1);

	AVS_MARGIN_TEMP_OPP10_2_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z5 = 0;
	AVS_MARGIN_TEMP_OPP10_2_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP10_2);

	AVS_MARGIN_TEMP_OPP11_1_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z1 = 0;
	AVS_MARGIN_TEMP_OPP11_1_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z2 = 0;
	AVS_MARGIN_TEMP_OPP11_1_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z3 = 0;
	AVS_MARGIN_TEMP_OPP11_1_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP11_1);

	AVS_MARGIN_TEMP_OPP11_2_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z5 = 0;
	AVS_MARGIN_TEMP_OPP11_2_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP11_2);

	AVS_MARGIN_TEMP_OPP12_1_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z1 = 0;
	AVS_MARGIN_TEMP_OPP12_1_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z2 = 0;
	AVS_MARGIN_TEMP_OPP12_1_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z3 = 0;
	AVS_MARGIN_TEMP_OPP12_1_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP12_1);

	AVS_MARGIN_TEMP_OPP12_2_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z5 = 0;
	AVS_MARGIN_TEMP_OPP12_2_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP12_2);

	AVS_MARGIN_TEMP_OPP13_1_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z1 = 0;
	AVS_MARGIN_TEMP_OPP13_1_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z2 = 0;
	AVS_MARGIN_TEMP_OPP13_1_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z3 = 0;
	AVS_MARGIN_TEMP_OPP13_1_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP13_1);

	AVS_MARGIN_TEMP_OPP13_2_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z5 = 0;
	AVS_MARGIN_TEMP_OPP13_2_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP13_2);

	AVS_MARGIN_TEMP_OPP14_1_VAL.Bits.AVS_MARGIN_TEMP_OPP14_Z1 = 0;
	AVS_MARGIN_TEMP_OPP14_1_VAL.Bits.AVS_MARGIN_TEMP_OPP14_Z2 = 0;
	AVS_MARGIN_TEMP_OPP14_1_VAL.Bits.AVS_MARGIN_TEMP_OPP14_Z3 = 0;
	AVS_MARGIN_TEMP_OPP14_1_VAL.Bits.AVS_MARGIN_TEMP_OPP14_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP14_1);

	AVS_MARGIN_TEMP_OPP14_2_VAL.Bits.AVS_MARGIN_TEMP_OPP14_Z5 = 0;
	AVS_MARGIN_TEMP_OPP14_2_VAL.Bits.AVS_MARGIN_TEMP_OPP14_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP14_2);

	AVS_MARGIN_TEMP_OPP15_1_VAL.Bits.AVS_MARGIN_TEMP_OPP15_Z1 = 0;
	AVS_MARGIN_TEMP_OPP15_1_VAL.Bits.AVS_MARGIN_TEMP_OPP15_Z2 = 0;
	AVS_MARGIN_TEMP_OPP15_1_VAL.Bits.AVS_MARGIN_TEMP_OPP15_Z3 = 0;
	AVS_MARGIN_TEMP_OPP15_1_VAL.Bits.AVS_MARGIN_TEMP_OPP15_Z4 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP15_1);

	AVS_MARGIN_TEMP_OPP15_2_VAL.Bits.AVS_MARGIN_TEMP_OPP15_Z5 = 0;
	AVS_MARGIN_TEMP_OPP15_2_VAL.Bits.AVS_MARGIN_TEMP_OPP15_Z6 = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP15_2);

	/* Partial margin */
	AVS_MARGIN_TEMP_OPP0_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP0_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP0_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP0_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP0_partial_1);

	AVS_MARGIN_TEMP_OPP0_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP0_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP0_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP0_partial_2);

	AVS_MARGIN_TEMP_OPP1_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP1_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP1_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP1_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP1_partial_1);

	AVS_MARGIN_TEMP_OPP1_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP1_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP1_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP1_partial_2);

	AVS_MARGIN_TEMP_OPP2_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP2_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP2_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP2_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP2_partial_1);

	AVS_MARGIN_TEMP_OPP2_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP2_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP2_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP2_partial_2);

	AVS_MARGIN_TEMP_OPP3_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP3_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP3_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP3_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP3_partial_1);

	AVS_MARGIN_TEMP_OPP3_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP3_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP3_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP3_partial_2);

	AVS_MARGIN_TEMP_OPP4_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP4_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP4_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP4_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP4_partial_1);

	AVS_MARGIN_TEMP_OPP4_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP4_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP4_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP4_partial_2);

	AVS_MARGIN_TEMP_OPP5_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP5_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP5_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP5_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP5_partial_1);

	AVS_MARGIN_TEMP_OPP5_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP5_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP5_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP5_partial_2);

	AVS_MARGIN_TEMP_OPP6_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP6_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP6_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP6_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP6_partial_1);

	AVS_MARGIN_TEMP_OPP6_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP6_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP6_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP6_partial_2);

	AVS_MARGIN_TEMP_OPP7_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP7_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP7_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP7_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP7_partial_1);

	AVS_MARGIN_TEMP_OPP7_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP7_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP7_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP7_partial_2);

	AVS_MARGIN_TEMP_OPP8_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP8_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP8_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP8_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP8_partial_1);

	AVS_MARGIN_TEMP_OPP8_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP8_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP8_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP8_partial_2);

	AVS_MARGIN_TEMP_OPP9_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP9_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP9_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP9_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP9_partial_1);

	AVS_MARGIN_TEMP_OPP9_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP9_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP9_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP9_partial_2);

	AVS_MARGIN_TEMP_OPP10_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP10_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP10_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP10_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP10_partial_1);

	AVS_MARGIN_TEMP_OPP10_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP10_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP10_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP10_partial_2);

	AVS_MARGIN_TEMP_OPP11_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP11_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP11_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP11_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP11_partial_1);

	AVS_MARGIN_TEMP_OPP11_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP11_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP11_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP11_partial_2);

	AVS_MARGIN_TEMP_OPP12_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP12_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP12_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP12_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP12_partial_1);

	AVS_MARGIN_TEMP_OPP12_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP12_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP12_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP12_partial_2);

	AVS_MARGIN_TEMP_OPP13_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP13_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP13_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP13_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP13_partial_1);

	AVS_MARGIN_TEMP_OPP13_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP13_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP13_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP13_partial_2);

	AVS_MARGIN_TEMP_OPP14_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP14_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP14_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP14_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP14_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP14_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP14_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP14_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP14_partial_1);

	AVS_MARGIN_TEMP_OPP14_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP14_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP14_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP14_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP14_partial_2);

	AVS_MARGIN_TEMP_OPP15_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP15_Z1_partial = 0;
	AVS_MARGIN_TEMP_OPP15_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP15_Z2_partial = 0;
	AVS_MARGIN_TEMP_OPP15_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP15_Z3_partial = 0;
	AVS_MARGIN_TEMP_OPP15_partial_1_VAL.Bits.AVS_MARGIN_TEMP_OPP15_Z4_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP15_partial_1);

	AVS_MARGIN_TEMP_OPP15_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP15_Z5_partial = 0;
	AVS_MARGIN_TEMP_OPP15_partial_2_VAL.Bits.AVS_MARGIN_TEMP_OPP15_Z6_partial = 0;
	VMM_WRITE_REG_BY_NAME(AVS_MARGIN_TEMP_OPP15_partial_2);

	return 0;
}

static unsigned int vmm_dbg_clear_hvs_table(void)
{
	unsigned int overdrive = vmm_ov_enable && !vmm_check_efuse_valid() ?
		50000/VMM_ONE_STEP_MARGIN : 0;

	AVS_PHASE1_VMIN_1_VAL.Bits.AVS_PHASE1_OPP0 = SIGNED_OFF_575V_NORM + overdrive;
	AVS_PHASE1_VMIN_1_VAL.Bits.AVS_PHASE1_OPP1 = SIGNED_OFF_575V_NORM + overdrive;
	AVS_PHASE1_VMIN_1_VAL.Bits.AVS_PHASE1_OPP2 = SIGNED_OFF_600V_NORM + overdrive;
	AVS_PHASE1_VMIN_1_VAL.Bits.AVS_PHASE1_OPP3 = SIGNED_OFF_650V_NORM + overdrive;
	VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_1);
	AVS_PHASE1_VMIN_2_VAL.Bits.AVS_PHASE1_OPP4 = SIGNED_OFF_700V_NORM + overdrive;
	AVS_PHASE1_VMIN_2_VAL.Bits.AVS_PHASE1_OPP5 =
		SIGNED_OFF_950V_NORM + 75000/VMM_ONE_STEP_MARGIN;

	AVS_PHASE1_VMIN_1_partial_VAL.Bits.AVS_PHASE1_OPP0_partial =
		SIGNED_OFF_575V_NORM + overdrive;
	AVS_PHASE1_VMIN_1_partial_VAL.Bits.AVS_PHASE1_OPP1_partial =
		SIGNED_OFF_575V_NORM + overdrive;
	AVS_PHASE1_VMIN_1_partial_VAL.Bits.AVS_PHASE1_OPP2_partial =
		SIGNED_OFF_600V_NORM + overdrive;
	AVS_PHASE1_VMIN_1_partial_VAL.Bits.AVS_PHASE1_OPP3_partial =
		SIGNED_OFF_650V_NORM + overdrive;
	VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_1_partial);
	AVS_PHASE1_VMIN_2_partial_VAL.Bits.AVS_PHASE1_OPP4_partial =
		SIGNED_OFF_700V_NORM + overdrive;
	AVS_PHASE1_VMIN_2_partial_VAL.Bits.AVS_PHASE1_OPP5_partial =
		SIGNED_OFF_950V_NORM + 75000/VMM_ONE_STEP_MARGIN;

	AVS_PHASE1_VMIN_2_VAL.Bits.AVS_PHASE1_OPP6 = SIGNED_OFF_575V_NORM + overdrive;
	AVS_PHASE1_VMIN_2_VAL.Bits.AVS_PHASE1_OPP7 = SIGNED_OFF_600V_NORM + overdrive;
	VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_2);
	AVS_PHASE1_VMIN_3_VAL.Bits.AVS_PHASE1_OPP8 = SIGNED_OFF_650V_NORM + overdrive;
	AVS_PHASE1_VMIN_3_VAL.Bits.AVS_PHASE1_OPP9 = SIGNED_OFF_700V_NORM + overdrive;

	AVS_PHASE1_VMIN_2_partial_VAL.Bits.AVS_PHASE1_OPP6_partial =
		SIGNED_OFF_575V_NORM + overdrive;
	AVS_PHASE1_VMIN_2_partial_VAL.Bits.AVS_PHASE1_OPP7_partial =
		SIGNED_OFF_600V_NORM + overdrive;
	VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_2_partial);
	AVS_PHASE1_VMIN_3_partial_VAL.Bits.AVS_PHASE1_OPP8_partial =
		SIGNED_OFF_650V_NORM + overdrive;
	AVS_PHASE1_VMIN_3_partial_VAL.Bits.AVS_PHASE1_OPP9_partial =
		SIGNED_OFF_700V_NORM + overdrive;

	AVS_PHASE1_VMIN_3_VAL.Bits.AVS_PHASE1_OPP10 =
		SIGNED_OFF_575V_NORM + overdrive;
	AVS_PHASE1_VMIN_3_VAL.Bits.AVS_PHASE1_OPP11 =
		SIGNED_OFF_600V_NORM + overdrive;
	VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_3);
	AVS_PHASE1_VMIN_4_VAL.Bits.AVS_PHASE1_OPP12 =
		SIGNED_OFF_650V_NORM + overdrive;
	AVS_PHASE1_VMIN_4_VAL.Bits.AVS_PHASE1_OPP13 =
		SIGNED_OFF_700V_NORM + overdrive;
	VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_4);

	AVS_PHASE1_VMIN_3_partial_VAL.Bits.AVS_PHASE1_OPP10_partial =
		SIGNED_OFF_575V_NORM + overdrive;
	AVS_PHASE1_VMIN_3_partial_VAL.Bits.AVS_PHASE1_OPP11_partial =
		SIGNED_OFF_600V_NORM + overdrive;
	VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_3_partial);
	AVS_PHASE1_VMIN_4_partial_VAL.Bits.AVS_PHASE1_OPP12_partial =
		SIGNED_OFF_650V_NORM + overdrive;
	AVS_PHASE1_VMIN_4_partial_VAL.Bits.AVS_PHASE1_OPP13_partial =
		SIGNED_OFF_700V_NORM + overdrive;
	VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_4_partial);

	return 0;
}

static int vmm_compare_ceiling(unsigned int OPP, unsigned int vol, unsigned int sign, enum AVS_SUBSYS mode)
{
	unsigned int diff_avs_sign;

	if (IS_HVS_OPP(OPP) == false) {
		ISP_LOGE("Invalid OPP for compare ceiling, OPP:%d", OPP);
		return 1;
	}

	if (vol <= sign) {
		avs20_diff[mode][OPP] = TEMP_MARGIN_DIFF;  // tempREG = TEMP_MARGIN_DIFF
		return 0;
	}

	diff_avs_sign = MARGIN_TO_STEP(vol-sign);
	avs20_diff[mode][OPP] = diff_avs_sign <= TEMP_MARGIN_DIFF ?
		TEMP_MARGIN_DIFF - diff_avs_sign : 0;

	return 1;
}

static int vmm_cvfs_reg_show(struct seq_file *m, void *v)
{
	seq_printf(m, "VMM_DRV_FLAG: %d\n", g_vmm_avs_dbg_flag);
	seq_printf(m, "EFUSE_ISP_VMIN_REG: 0x%x\n", EFUSE_ISP_VMIN_REG);
	seq_printf(m, "ISP_VBIN_VAL: [%d/%d/%d/%d]\n",
		ISP_700_VBIN_VAL, ISP_650_VBIN_VAL, ISP_600_VBIN_VAL, ISP_575_VBIN_VAL);
	seq_printf(m, "EFUSE_ISP_VB_VERSION: 0x%x\n", EFUSE_ISP_VB_VERSION);
	seq_printf(m, "EFUSE_VDE_VMIN_REG: 0x%x\n", EFUSE_VDE_VMIN_REG);
	seq_printf(m, "VDEC_VBIN_VAL: [%d/%d/%d/%d]\n",
		VDE_700_VBIN_VAL, VDE_650_VBIN_VAL, VDE_600_VBIN_VAL, VDE_575_VBIN_VAL);
	seq_printf(m, "EFUSE_CAM_DMIN_OP5760: 0x%x\n", EFUSE_CAM_DMIN_OP5760);
	seq_printf(m, "EFUSE_IMG_DMIN_OP5760: 0x%x\n", EFUSE_IMG_DMIN_OP5760);
	seq_printf(m, "EFUSE_IPE_DMIN_OP5760: 0x%x\n", EFUSE_IPE_DMIN_OP5760);
	seq_printf(m, "EFUSE_ISP_CAM_SFT: 0x%x\n", EFUSE_ISP_CAM_SFT);
	seq_printf(m, "EFUSE_ISP_CAM_SFT_FLAG: 0x%x\n", EFUSE_ISP_CAM_SFT_FLAG);
	seq_printf(m, "EFUSE_OVERDRIVE_REG: 0x%x\n", EFUSE_OVERDRIVE_REG);

	seq_printf(m, "VB_SEARCH_VMM_ISP_0p575: %dmV\n",
		vmm_dump_voltage_cal((readl(AVS_PHASE1_VMIN_1_REG) >> 8) & 0xff,
		avs20_diff[VMM_AVS_ISP][OPP_LEVEL_1]));
	seq_printf(m, "VB_SEARCH_VMM_ISP_0p60: %dmV\n",
		vmm_dump_voltage_cal((readl(AVS_PHASE1_VMIN_1_REG) >> 16) & 0xff,
		avs20_diff[VMM_AVS_ISP][OPP_LEVEL_2]));
	seq_printf(m, "VB_SEARCH_VMM_ISP_0p65: %dmV\n",
		vmm_dump_voltage_cal((readl(AVS_PHASE1_VMIN_1_REG) >> 24) & 0xff,
		avs20_diff[VMM_AVS_ISP][OPP_LEVEL_3]));
	seq_printf(m, "VB_SEARCH_VMM_ISP_0p70: %dmV\n",
		vmm_dump_voltage_cal(readl(AVS_PHASE1_VMIN_2_REG) & 0xff,
		avs20_diff[VMM_AVS_ISP][OPP_LEVEL_4]));

	seq_printf(m, "VB_SEARCH_VDEC_0P575V: %dmV\n",
		vmm_dump_voltage_cal((readl(AVS_PHASE1_VMIN_2_REG) >> 16) & 0xff,
		avs20_diff[VMM_AVS_VDE][OPP_LEVEL_1]));
	seq_printf(m, "VB_SEARCH_VDEC_0P60V: %dmV\n",
		vmm_dump_voltage_cal((readl(AVS_PHASE1_VMIN_2_REG) >> 24) & 0xff,
		avs20_diff[VMM_AVS_VDE][OPP_LEVEL_2]));
	seq_printf(m, "VB_SEARCH_VDEC_0P65V: %dmV\n",
		vmm_dump_voltage_cal(readl(AVS_PHASE1_VMIN_3_REG) & 0xff,
		avs20_diff[VMM_AVS_VDE][OPP_LEVEL_3]));
	seq_printf(m, "VB_SEARCH_VDEC_0P70V: %dmV\n",
		vmm_dump_voltage_cal((readl(AVS_PHASE1_VMIN_3_REG) >> 8) & 0xff,
		avs20_diff[VMM_AVS_VDE][OPP_LEVEL_4]));

	seq_printf(m, "AVS_PHASE1_OPP0~3: 0x%x\n", readl(AVS_PHASE1_VMIN_1_REG));
	seq_printf(m, "AVS_PARTIAL_OPP0~3: 0x%x\n", readl(AVS_PHASE1_VMIN_1_partial_REG));
	seq_printf(m, "AVS_TEMP_OPP0~3: 0x%x, 0x%x, 0x%x, 0x%x\n",
		readl(AVS_MARGIN_TEMP_OPP0_1_REG),
		readl(AVS_MARGIN_TEMP_OPP1_1_REG),
		readl(AVS_MARGIN_TEMP_OPP2_1_REG),
		readl(AVS_MARGIN_TEMP_OPP3_1_REG));
	seq_printf(m, "AVS_PARTIAL_TEMP_OPP0~3: 0x%x, 0x%x, 0x%x, 0x%x\n",
		readl(AVS_MARGIN_TEMP_OPP0_partial_1_REG),
		readl(AVS_MARGIN_TEMP_OPP1_partial_1_REG),
		readl(AVS_MARGIN_TEMP_OPP2_partial_1_REG),
		readl(AVS_MARGIN_TEMP_OPP3_partial_1_REG));

	seq_printf(m, "AVS_PHASE1_OPP4~7: 0x%x\n", readl(AVS_PHASE1_VMIN_2_REG));
	seq_printf(m, "AVS_PARTIAL_OPP4~7: 0x%x\n", readl(AVS_PHASE1_VMIN_2_partial_REG));
	seq_printf(m, "AVS_TEMP_OPP4~7: 0x%x, 0x%x, 0x%x, 0x%x\n",
		readl(AVS_MARGIN_TEMP_OPP4_1_REG),
		readl(AVS_MARGIN_TEMP_OPP5_1_REG),
		readl(AVS_MARGIN_TEMP_OPP6_1_REG),
		readl(AVS_MARGIN_TEMP_OPP7_1_REG));
	seq_printf(m, "AVS_PARTIAL_TEMP_OPP4~7: 0x%x, 0x%x, 0x%x, 0x%x\n",
		readl(AVS_MARGIN_TEMP_OPP4_partial_1_REG),
		readl(AVS_MARGIN_TEMP_OPP5_partial_1_REG),
		readl(AVS_MARGIN_TEMP_OPP6_partial_1_REG),
		readl(AVS_MARGIN_TEMP_OPP7_partial_1_REG));

	seq_printf(m, "AVS_PHASE1_OPP8~11: 0x%x\n", readl(AVS_PHASE1_VMIN_3_REG));
	seq_printf(m, "AVS_PARTIAL_OPP8~11: 0x%x\n", readl(AVS_PHASE1_VMIN_3_partial_REG));
	seq_printf(m, "AVS_TEMP_OPP8~11: 0x%x, 0x%x, 0x%x, 0x%x\n",
		readl(AVS_MARGIN_TEMP_OPP8_1_REG),
		readl(AVS_MARGIN_TEMP_OPP9_1_REG),
		readl(AVS_MARGIN_TEMP_OPP10_1_REG),
		readl(AVS_MARGIN_TEMP_OPP11_1_REG));
	seq_printf(m, "AVS_PARTIAL_TEMP_OPP8~11: 0x%x, 0x%x, 0x%x, 0x%x\n",
		readl(AVS_MARGIN_TEMP_OPP8_partial_1_REG),
		readl(AVS_MARGIN_TEMP_OPP9_partial_1_REG),
		readl(AVS_MARGIN_TEMP_OPP10_partial_1_REG),
		readl(AVS_MARGIN_TEMP_OPP11_partial_1_REG));

	seq_printf(m, "AVS_PHASE1_OPP12~15: 0x%x\n", readl(AVS_PHASE1_VMIN_4_REG));
	seq_printf(m, "AVS_PARTIAL_OPP12~15: 0x%x\n", readl(AVS_PHASE1_VMIN_4_partial_REG));
	seq_printf(m, "AVS_TEMP_OPP12~15: 0x%x, 0x%x, 0x%x, 0x%x\n",
		readl(AVS_MARGIN_TEMP_OPP12_1_REG),
		readl(AVS_MARGIN_TEMP_OPP13_1_REG),
		readl(AVS_MARGIN_TEMP_OPP14_1_REG),
		readl(AVS_MARGIN_TEMP_OPP15_1_REG));
	seq_printf(m, "AVS_PARTIAL_TEMP_OPP12~15: 0x%x, 0x%x, 0x%x, 0x%x\n",
		readl(AVS_MARGIN_TEMP_OPP12_partial_1_REG),
		readl(AVS_MARGIN_TEMP_OPP13_partial_1_REG),
		readl(AVS_MARGIN_TEMP_OPP14_partial_1_REG),
		readl(AVS_MARGIN_TEMP_OPP15_partial_1_REG));

	return 0;
}

static int vmm_cvfs_reg_open(struct inode *inode, struct file *file)
{
	return single_open(file, vmm_cvfs_reg_show, NULL);
}
#endif  // CONFIG_VMM_AVS_READY

int mtk_vmm_notify_ut_ctrl(const char *val, const struct kernel_param *kp)
{
	unsigned int enable;
	unsigned int vote_bit;
	int ret;

	ret = sscanf(val, "%u %u", &enable, &vote_bit);
	if (ret <= 0) {
		ISP_LOGI("sscanf ret is wrong %d\n", ret);
		return 0;
	}
	ISP_LOGI("[%s][%d] en[%u] vote_bit[%u]\n", __func__, __LINE__, enable, vote_bit);

#if IS_ENABLED(CONFIG_MTK_HWCCF)
	ret = hwccf_irq_voter_ctrl(
				MM_HWCCF, HW_CCF_BACKUP_GRP_0,
				(enable>0) ? HWCCF_VOTE : HWCCF_UNVOTE, HW_CCF_BACKUP_AP_VOTER_BIT);
	if (ret) {
		ISP_LOGE("HWCCF_voter_ctrl fail, ret: %d", ret);
		clkchk_external_dump();
		BUG_ON(1);
	}
#endif

	return 0;
}

static const struct kernel_param_ops vmm_notify_ut_ctrl_ops = {
	.set = mtk_vmm_notify_ut_ctrl,
};

int mtk_vmm_ccf_ut_ctrl(const char *val, const struct kernel_param *kp)
{
	unsigned int enable;
	unsigned int vote_bit;
	struct cb_params cb_para;
	int ret;

	ret = sscanf(val, "%u %u", &enable, &vote_bit);
	if (ret <= 0) {
		ISP_LOGI("sscanf ret is wrong %d\n", ret);
		return 0;
	}
	ISP_LOGI("[%s][%d] en[%u] vote_bit[%u]\n", __func__, __LINE__, enable, vote_bit);
	cb_para.onoff = enable;
	mtk_vmm_ctrl(&cb_para);

	return 0;
}

static const struct kernel_param_ops vmm_ccf_ut_ctrl_ops = {
	.set = mtk_vmm_ccf_ut_ctrl,
};

int mtk_vmm_cvfs_ut_ctrl(const char *val, const struct kernel_param *kp)
{
	unsigned int enable;
	unsigned int user_id;
	unsigned int vmm_cvfs_sel_id;
	int ret;

	ret = sscanf(val, "%u %u %u", &enable, &user_id, &vmm_cvfs_sel_id);
	if (ret <= 0) {
		ISP_LOGI("sscanf ret is wrong %d\n", ret);
		return 0;
	}
	ISP_LOGI("[%s][%d] en[%u] usr_id[%u] sel[%u]",
		__func__, __LINE__, enable, user_id, vmm_cvfs_sel_id);
	switch (enable) {
	case 0:
		vmm_disable_cvfs(user_id, vmm_cvfs_sel_id);
		break;
	case 1:
		vmm_enable_cvfs(user_id, vmm_cvfs_sel_id);
		break;
	default:
		break;
	}

	return 0;
}

static const struct kernel_param_ops vmm_cvfs_ut_ctrl_ops = {
	.set = mtk_vmm_cvfs_ut_ctrl,
};

#if IS_ENABLED(CONFIG_VMM_AVS_READY)
int mtk_vmm_dbg_ctrl(const char *val, const struct kernel_param *kp)
{
	int enable;
	int ret;

	ret = kstrtouint(val, 0, &enable);
	if (ret)
		return ret;
	ISP_LOGI("[%s][%d] vmm adb cmd[%u]", __func__, __LINE__, enable);

	switch (enable) {
	case VMM_DBG_DISABLE_AVS:
		vmm_dbg_clear_hvs_table();
		g_vmm_disable_avs = true;
		fallthrough;
	case VMM_DBG_DISABLE_AVS20:
		vmm_dbg_clear_temp_margin();
		memset(&avs20_diff, 0, sizeof(avs20_diff));
		fallthrough;
	case VMM_DBG_DISABLE_CVFS:
		g_vmm_disable_cvfs = true;
		break;
	case VMM_DBG_VDEC_SLT2_OVERDRIVE_ENABLE:
		if (vmm_slttwo_deterioration || vmm_extra_deterioration) {
			AVS_PHASE1_VMIN_2_VAL.Bits.AVS_PHASE1_OPP5 = 0xCE;
			VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_2);
			AVS_PHASE1_VMIN_2_partial_VAL.Bits.AVS_PHASE1_OPP5_partial =
				AVS_PHASE1_VMIN_2_VAL.Bits.AVS_PHASE1_OPP5;
			VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_2_partial);
		}
		break;
	case VMM_DBG_VDEC_SLT2_OVERDRIVE_DISABLE:
		if (vmm_slttwo_deterioration || vmm_extra_deterioration) {
			AVS_PHASE1_VMIN_2_VAL.Bits.AVS_PHASE1_OPP5 = 0xB5;
			VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_2);
			AVS_PHASE1_VMIN_2_partial_VAL.Bits.AVS_PHASE1_OPP5_partial =
				AVS_PHASE1_VMIN_2_VAL.Bits.AVS_PHASE1_OPP5;
			VMM_WRITE_REG_BY_NAME(AVS_PHASE1_VMIN_2_partial);
		}
		break;
	default:
		break;
	}

	return 0;
}

static const struct kernel_param_ops vmm_dbg_ctrl_ops = {
	.set = mtk_vmm_dbg_ctrl,
};
#endif  // CONFIG_VMM_AVS_READY

int mtk_vmm_dump_debug_ctrl(const char *val, const struct kernel_param *kp)
{
	unsigned int enable;
	int ret;

	ret = kstrtouint(val, 0, &enable);
	if (ret)
		return ret;
	ISP_LOGI("[%s][%d] dump debug en[%u]", __func__, __LINE__, enable);

	switch (enable) {
	case 0:
		ISP_LOGI("vmm_dump_debug_ctrl: disable");
		vmm_debug_dump = false;
		break;
	case 1:
		ISP_LOGI("vmm_dump_debug_ctrl: enable");
		vmm_debug_dump = true;
		break;
	default:
		break;
	}

	return 0;
}

static const struct kernel_param_ops vmm_dump_debug_ctrl_ops = {
	.set = mtk_vmm_dump_debug_ctrl,
};

module_param_cb(vmm_notify_ut_ctrl, &vmm_notify_ut_ctrl_ops, NULL, 0644);
MODULE_PARM_DESC(vmm_notify_ut_ctrl, "vmm_notify_ut_ctrl");

module_param_cb(vmm_ccf_ut_ctrl, &vmm_ccf_ut_ctrl_ops, NULL, 0644);
MODULE_PARM_DESC(vmm_ccf_ut_ctrl, "vmm_ccf_ut_ctrl");

module_param_cb(vmm_cvfs_ut_ctrl, &vmm_cvfs_ut_ctrl_ops, NULL, 0644);
MODULE_PARM_DESC(vmm_cvfs_ut_ctrl, "vmm_cvfs_ut_ctrl");

#if IS_ENABLED(CONFIG_VMM_AVS_READY)
module_param_cb(vmm_dbg_ctrl, &vmm_dbg_ctrl_ops, NULL, 0644);
MODULE_PARM_DESC(vmm_dbg_ctrl, "vmm_dbg_ctrl");
#endif  // CONFIG_VMM_AVS_READY

module_param_cb(vmm_dump_debug_ctrl, &vmm_dump_debug_ctrl_ops, NULL, 0644);
MODULE_PARM_DESC(vmm_dump_debug_ctrl, "vmm_dump_debug_ctrl");

module_init(mtk_vmm_notifier_init);
module_exit(mtk_vmm_notifier_exit);
MODULE_DESCRIPTION("MTK VMM notifier driver");
MODULE_AUTHOR("Eric Chien <eric.chien@mediatek.com>");
MODULE_SOFTDEP("pre:mtk-scpsys");
MODULE_SOFTDEP("pre:mtk-scpsys-mt6991");
MODULE_SOFTDEP("pre:mtk-scpsys.ko");
MODULE_SOFTDEP("pre:mtk-scpsys-mt6991.ko");
MODULE_LICENSE("GPL");
