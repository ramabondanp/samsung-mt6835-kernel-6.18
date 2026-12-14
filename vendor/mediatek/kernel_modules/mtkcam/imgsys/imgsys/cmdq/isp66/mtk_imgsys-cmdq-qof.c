// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
 *
 * Author: Yuan-Jung Kuo <yuan-jung.kuo@mediatek.com>
 *          Nick.wen <nick.wen@mediatek.com>
 *
 */
#include <linux/pm_runtime.h>
#include <linux/platform_device.h>
#include <linux/poll.h>
#include <linux/iopoll.h>
#include <linux/of_device.h>
#include <linux/soc/mediatek/mtk-cmdq-ext.h>
#include <linux/kernel.h>
#include <linux/delay.h>
#include <linux/string.h>
#include <linux/slab.h>
#include <mt-plat/aee.h>
#include "vcp_status.h"
#include "mtk_imgsys-engine-isp66.h"
#include "mtk_imgsys-cmdq.h"
#include "mtk_imgsys-cmdq-plat.h"
#include "mtk_imgsys-cmdq-qof-data.h"
#include "mtk_imgsys-cmdq-qof.h"
#include "mtk-smi-dbg.h"
#include "mtk_imgsys-trace.h"

/* HW event: restore event for qof */
#define CMDQ_EVENT_IMG_QOF_RESTORE_EVENT_0_DIP			(55)
#define CMDQ_EVENT_IMG_QOF_RESTORE_EVENT_1_TRAW			(56)
#define CMDQ_EVENT_IMG_QOF_RESTORE_EVENT_2_WPE_EIS_TNR	(57)
#define CMDQ_EVENT_IMG_QOF_RESTORE_EVENT_3_WPE_LITE		(58)
#define CMDQ_EVENT_IMG_QOF_RESTORE_EVENT_4_MAE			(59)

/* SW event: sw event for qof */
#define CMDQ_SW_EVENT_QOF_DIP							(768)
#define CMDQ_SW_EVENT_QOF_TRAW							(769)
#define CMDQ_SW_EVENT_QOF_WPE_EIS_TNR					(770)
#define CMDQ_SW_EVENT_QOF_LITE							(771)
#define CMDQ_SW_EVENT_QOF_DIP_CINE						(772)
#define CMDQ_SW_EVENT_QOF_MAE							(773)

/* delay cnt */
#define IMG_HWV_DELAY_CNT								(0xFFFF)
#define IMG_CG_UNGATING_DELAY_CNT						(0xFFFF)
#define IMG_MTCMOS_STABLE_CNT							(0xFFFF)
#define INT_STATUS_POLL_TIMES							(20)
#define INT_STATUS_POLL_US								(50000)
#define POLL_DELAY_US									(1)
#define TIMEOUT_500US									(500)
#define TIMEOUT_1000US									(1000)	// = 1ms
#define TIMEOUT_2000US									(2000)	// = 2ms
#define TIMEOUT_100000US								(100000)
/* others */
#define MOD_BIT_OFST									(4)
#define QOF_ERROR_CODE									(0xdead)
/* func */
#define IS_MOD_SUPPORT_QOF(m)		(((m < QOF_TOTAL_MODULE)) && ((g_qof_ver & BIT(m)) == BIT(m)))
#define IS_CON_PWR_ON(val)			((val & (BIT(30)|BIT(31))) == (BIT(30)|BIT(31)) ? TRUE:FALSE)
#define QOF_GET_REMAP_ADDR(addr)	(g_maped_rg[MAPED_RG_QOF_REG_BASE] + (addr - QOF_REG_BASE))
#define QOF_LOGI(fmt, args...)		pr_info("[QOF_LOGI]%s:%d " fmt "\n", __func__, __LINE__, ##args)
#define QOF_LOGE(fmt, args...)		pr_err("[QOF_ERROR]%s:%d " fmt "\n", __func__, __LINE__, ##args)

#define write_mask(addr, val, mask)\
	do {\
		unsigned int tmp = readl(addr) & ~(mask);\
		tmp = tmp | ((val) & mask);\
		writel(tmp, addr);\
	} while(0)

#define QOF_WRITE_VAL(reg_table, val) \
		REG_FLD_SET(reg_table.field, QOF_GET_REMAP_ADDR(reg_table.addr), val)

enum GCE_COND_REVERSE_COND {
	R_CMDQ_NOT_EQUAL = CMDQ_EQUAL,
	R_CMDQ_EQUAL = CMDQ_NOT_EQUAL,
	R_CMDQ_LESS = CMDQ_GREATER_THAN_AND_EQUAL,
	R_CMDQ_GREATER = CMDQ_LESS_THAN_AND_EQUAL,
	R_CMDQ_LESS_EQUAL = CMDQ_GREATER_THAN,
	R_CMDQ_GREATER_EQUAL = CMDQ_LESS_THAN,
};

#define GCE_COND_DECLARE \
	u32 _inst_condi_jump, _inst_jump_end; \
	u64 _jump_pa; \
	u64 *_inst; \
	struct cmdq_pkt *_cond_pkt; \
	u16 _gpr, _reg_jump

#define GCE_COND_ASSIGN(pkt, addr, gpr) do { \
	_cond_pkt = pkt; \
	_reg_jump = addr; \
	_gpr = gpr; \
} while (0)

#define GCE_IF(lop, cond, rop) do { \
	cmdq_pkt_assign_command(_cond_pkt, _reg_jump, 0); \
	_inst_condi_jump = _cond_pkt->cmd_buf_size - 8; \
	cmdq_pkt_cond_jump_abs(_cond_pkt, _reg_jump, &lop, &rop, (enum CMDQ_CONDITION_ENUM) cond); \
	_inst_jump_end = _inst_condi_jump; \
} while (0)

#define GCE_ELSE do { \
	_inst_jump_end = _cond_pkt->cmd_buf_size; \
	cmdq_pkt_jump_addr(_cond_pkt, 0); \
	_inst = cmdq_pkt_get_va_by_offset(_cond_pkt, _inst_condi_jump); \
	_jump_pa = cmdq_pkt_get_pa_by_offset(_cond_pkt, _cond_pkt->cmd_buf_size); \
	*_inst = *_inst & ((u64)0xFFFFFFFF << 32); \
	*_inst = *_inst | CMDQ_REG_SHIFT_ADDR(_jump_pa); \
} while (0)

#define GCE_FI do { \
	_inst = cmdq_pkt_get_va_by_offset(_cond_pkt, _inst_jump_end); \
	_jump_pa = cmdq_pkt_get_pa_by_offset(_cond_pkt, _cond_pkt->cmd_buf_size); \
	if (_inst != NULL) { \
		*_inst = *_inst & ((u64)0xFFFFFFFF << 32); \
		*_inst = *_inst | CMDQ_REG_SHIFT_ADDR(_jump_pa); \
	} \
} while (0)

#define GCE_FI_REUSE(reuse) do { \
	_inst = cmdq_pkt_get_va_by_offset(_cond_pkt, _inst_jump_end); \
	_jump_pa = cmdq_pkt_get_pa_by_offset(_cond_pkt, _cond_pkt->cmd_buf_size); \
	*_inst = *_inst & ((u64)0xFFFFFFFF << 32); \
	*_inst = *_inst | CMDQ_REG_SHIFT_ADDR(_jump_pa); \
	(reuse)->op = CMDQ_CODE_JUMP_C_ABSOLUTE; \
	(reuse)->offset = _inst_condi_jump; \
	(reuse)->val = _cond_pkt->cmd_buf_size; \
} while (0)

/* common params */
static u32 imgsys_voter_cnt_locked;
static u32 g_qof_ver;
static u32 g_ftrace_time;
unsigned int imgsys_cmdq_qof_pwr_by_event_en = 1;

struct mtk_imgsys_dev *g_imgsys_dev;
static void __iomem *g_maped_rg[MAPED_RG_LIST_NUM] = {0};
static struct qof_events qof_events_isp66[ISP66_PWR_NUM];
static struct cmdq_client *imgsys_pwr_clt[QOF_TOTAL_THREAD] = {NULL};

static unsigned int g_qof_smi_cnt[ISP66_PWR_NUM] = {0};

spinlock_t qof_lock;
static bool is_smi_use_qof_locked[ISP66_PWR_NUM] = {false};
static bool is_poll_event_mode;
static unsigned int **g_qof_work_buf_va;
static dma_addr_t g_work_buf_pa;

/* dbg params*/
static bool imgsys_ftrace_qof_thread_en;
static int g_qof_debug_level;

u32 g_imgsys_cg_value[IMG_CG_END]= {0};

module_param(imgsys_ftrace_qof_thread_en, bool, 0644);
MODULE_PARM_DESC(imgsys_ftrace_qof_thread_en, "imgsys ftrace thread enable, 0 (default)");

enum QOF_DEBUG_MODE {
	QOF_DEBUG_MODE_PERFRAME_DUMP = 1,
	QOF_DEBUG_MODE_IMMEDIATE_DUMP = 2,
	QOF_DEBUG_MODE_IMMEDIATE_CG_DUMP = 3,
};

enum QOF_GCE_THREAD_LIST {
	QOF_GCE_THREAD_DIP = IMGSYS_NOR_THD,
	QOF_GCE_THREAD_TRAW,
	QOF_GCE_THREAD_WPE1,
	QOF_GCE_THREAD_WPE2,
	QOF_GCE_THREAD_MAE,
};

u32 sw_event_lock_list[ISP66_PWR_NUM] = {
	CMDQ_SW_EVENT_QOF_DIP,
	CMDQ_SW_EVENT_QOF_TRAW,
	CMDQ_SW_EVENT_QOF_WPE_EIS_TNR,
	CMDQ_SW_EVENT_QOF_LITE,
	CMDQ_SW_EVENT_QOF_MAE
};

u32 hw_event_restore_list[ISP66_PWR_NUM] = {
	CMDQ_EVENT_IMG_QOF_RESTORE_EVENT_0_DIP,
	CMDQ_EVENT_IMG_QOF_RESTORE_EVENT_1_TRAW,
	CMDQ_EVENT_IMG_QOF_RESTORE_EVENT_2_WPE_EIS_TNR,
	CMDQ_EVENT_IMG_QOF_RESTORE_EVENT_3_WPE_LITE,
	CMDQ_EVENT_IMG_QOF_RESTORE_EVENT_4_MAE,
};

struct cmdq_pwr_buf {
	struct cmdq_pkt *restore_pkt;
};

static struct cmdq_pwr_buf pwr_buf_handle[QOF_TOTAL_THREAD] = {
	{
		.restore_pkt = NULL,
	},
	{
		.restore_pkt = NULL,
	},
	{
		.restore_pkt = NULL,
	},
	{
		.restore_pkt = NULL,
	},
	{
		.restore_pkt = NULL,
	},
};

/* mtcmos data */
static void qof_locked_stream_off_sync(void);
static void qof_locked_set_engine_off(const u32 mod);
static void imgsys_cmdq_qof_set_restore_done(struct cmdq_pkt *pkt, u32 pwr_id);
static void qof_module_vote_add(struct cmdq_pkt *pkt, u32 pwr, u32 user);
static void qof_module_vote_sub(struct cmdq_pkt *pkt, u32 pwr, u32 user);
static void qof_stop_all_gce_loop(void);
static void imgsys_qof_set_dbg_thread(bool enable);

static void mtk_qof_print_mtcmos_status(void);

static struct imgsys_mtcmos_data isp66_module_data[] = {
	[ISP66_PWR_DIP] = {
		.pwr_id = ISP66_PWR_DIP,
		.qof_restore_done = imgsys_cmdq_qof_set_restore_done,
	},
	[ISP66_PWR_TRAW] = {
		.pwr_id = ISP66_PWR_TRAW,
		.qof_restore_done = imgsys_cmdq_qof_set_restore_done,
	},
	[ISP66_PWR_WPE_1_EIS_TNR] = {
		.pwr_id = ISP66_PWR_WPE_1_EIS_TNR,
		.qof_restore_done = imgsys_cmdq_qof_set_restore_done,
	},
	[ISP66_PWR_WPE_2_LITE] = {
		.pwr_id = ISP66_PWR_WPE_2_LITE,
		.qof_restore_done = imgsys_cmdq_qof_set_restore_done,
	},
	[ISP66_PWR_MAE] = {
		.pwr_id = ISP66_PWR_MAE,
		.qof_restore_done = imgsys_cmdq_qof_set_restore_done,
	},
};

enum mtk_imgsys_engine transfer_comb(u32 event)
{
	u32 ret = 0;

	switch (event) {
	case IMGSYS_GCE_HW_TOKEN_WPE_EIS:
		ret = IMGSYS_HW_FLAG_WPE_EIS;
	break;
	case IMGSYS_GCE_HW_TOKEN_OMC_TNR:
		ret = IMGSYS_HW_FLAG_WPE_TNR;
	break;
	case IMGSYS_GCE_HW_TOKEN_WPE_LITE:
		ret = IMGSYS_HW_FLAG_WPE_LITE;
	break;
	case IMGSYS_GCE_HW_TOKEN_TRAW:
		ret = IMGSYS_HW_FLAG_TRAW;
	break;
	case IMGSYS_GCE_HW_TOKEN_WPE_DWPE:
		ret = IMGSYS_HW_FLAG_WPE_LITE;
	break;
	case IMGSYS_GCE_HW_TOKEN_DIP:
		ret = IMGSYS_HW_FLAG_DIP;
	break;
	case IMGSYS_GCE_HW_TOKEN_PQDIP_A:
		ret = IMGSYS_HW_FLAG_PQDIP_A;
	break;
	case IMGSYS_GCE_HW_TOKEN_PQDIP_B:
		ret = IMGSYS_HW_FLAG_PQDIP_B;
	break;
	case IMGSYS_GCE_HW_TOKEN_ME:
		ret = IMGSYS_HW_FLAG_ME;
	break;
	case IMGSYS_GCE_HW_TOKEN_VSS_TRAW:
		ret = IMGSYS_HW_FLAG_TRAW;
	break;
	case IMGSYS_GCE_HW_TOKEN_MAE:
		ret = IMGSYS_HW_FLAG_MAE;
	break;
	case IMGSYS_GCE_HW_TOKEN_VSS_DIP:
		ret = IMGSYS_HW_FLAG_DIP;
	break;
	case IMGSYS_GCE_HW_TOKEN_TRAW_SMT:
		ret = IMGSYS_HW_FLAG_TRAW;
	break;
	}
	return ret;
}

void mtk_imgsys_handle_qof_sub_by_event(struct cmdq_pkt *pkt, u32 event_id,
	bool *qof_need_sub, struct img_swfrm_info *user_info,
	unsigned int mode, bool *need_cine)
{
	if ((event_id >= IMGSYS_CMDQ_HW_TOKEN_BEGIN) &&
		(event_id <= IMGSYS_CMDQ_HW_TOKEN_END)) {
		u32 trans_comb = transfer_comb(event_id);

		mtk_imgsys_cmdq_qof_sub(pkt, qof_need_sub, trans_comb,
			user_info, mode, need_cine, true);
	}
}
EXPORT_SYMBOL(mtk_imgsys_handle_qof_sub_by_event);

void mtk_imgsys_handle_qof_add_by_event(struct cmdq_pkt *pkt, u32 event_id,
	bool *qof_need_sub, struct img_swfrm_info *user_info,
	unsigned int mode, bool *need_cine, bool sec)
{
	if ((event_id >= IMGSYS_CMDQ_HW_TOKEN_BEGIN) &&
		(event_id <= IMGSYS_CMDQ_HW_TOKEN_END)) {
		u32 trans_comb = transfer_comb(event_id);

		mtk_imgsys_cmdq_qof_add(pkt, qof_need_sub, trans_comb,
			user_info, mode, need_cine, sec, true);
	}
}
EXPORT_SYMBOL(mtk_imgsys_handle_qof_add_by_event);

static bool rtff_init(u32 mod)
{
	switch(mod) {
	case QOF_SUPPORT_DIP:
		//DIP
		write_mask(g_maped_rg[MAPED_RG_RTFF_DIP_BASE], BIT(1)|BIT(2), 0xffffffff);
		//DIP_CINE
		write_mask(g_maped_rg[MAPED_RG_RTFF_DIP_CINE_BASE], BIT(1)|BIT(2), 0xffffffff);
		break;
	case QOF_SUPPORT_TRAW:
		//TRAW
		write_mask(g_maped_rg[MAPED_RG_RTFF_TRAW_BASE], BIT(1)|BIT(2), 0xffffffff);
		break;
	case QOF_SUPPORT_WPE_EIS_TNR:
		//WPE0
		write_mask(g_maped_rg[MAPED_RG_RTFF_WPE_EIS_TNR_BASE], BIT(1)|BIT(2), 0xffffffff);
		break;
	case QOF_SUPPORT_WPE_LITE:
		//WPE2
		write_mask(g_maped_rg[MAPED_RG_RTFF_WPE_LITE_BASE], BIT(1)|BIT(2), 0xffffffff);
		break;
	case QOF_SUPPORT_MAE:
		//WPE2
		write_mask(g_maped_rg[MAPED_RG_RTFF_MAE_BASE], BIT(1)|BIT(2), 0xffffffff);
		break;
	default:
		QOF_LOGE("module not match\n");
		return false;
	}
	return true;
}

static bool rtff_uninit(u32 mod)
{
	switch(mod) {
	case QOF_SUPPORT_DIP:
		//DIP
		write_mask(g_maped_rg[MAPED_RG_RTFF_DIP_BASE], BIT(1), 0xffffffff);
		//DIP_CINE
		write_mask(g_maped_rg[MAPED_RG_RTFF_DIP_CINE_BASE], BIT(1), 0xffffffff);
		break;
	case QOF_SUPPORT_TRAW:
		//TRAW
		write_mask(g_maped_rg[MAPED_RG_RTFF_TRAW_BASE], BIT(1), 0xffffffff);
		break;
	case QOF_SUPPORT_WPE_EIS_TNR:
		//WPE0
		write_mask(g_maped_rg[MAPED_RG_RTFF_WPE_EIS_TNR_BASE], BIT(1), 0xffffffff);
		break;
	case QOF_SUPPORT_WPE_LITE:
		//WPE1
		write_mask(g_maped_rg[MAPED_RG_RTFF_WPE_LITE_BASE], BIT(1), 0xffffffff);
		break;
	case QOF_SUPPORT_MAE:
		//WPE2
		write_mask(g_maped_rg[MAPED_RG_RTFF_MAE_BASE], BIT(1), 0xffffffff);
		break;
	default:
		QOF_LOGE("module not match\n");
		return false;
	}
	return true;
}

static void hwccf_unlink(int mod)
{
	// unlink == set this reg !
	// it's wired but this is true
	u32 bit = 0;

	switch (mod) {
	case QOF_SUPPORT_DIP:
		bit = BIT(19) | BIT(20);
		break;
	case QOF_SUPPORT_TRAW:
		bit = BIT(21);
		break;
	case QOF_SUPPORT_WPE_EIS_TNR:
		bit = BIT(23);
		break;
	case QOF_SUPPORT_WPE_LITE:
		bit = BIT(24);
		break;
	case QOF_SUPPORT_MAE:
		bit = BIT(25);
		break;
	default:
		QOF_LOGE("module not match\n");
	}
	write_mask(g_maped_rg[MAPED_RG_HWCCF_REG_SET],
				bit,
				bit);
}

static void hwccf_link(int mod)
{
	// link == clr this reg !
	// it's wired but this is true
	u32 bit = 0;

	switch (mod) {
	case QOF_SUPPORT_DIP:
		bit = BIT(19) | BIT(20);
		break;
	case QOF_SUPPORT_TRAW:
		bit = BIT(21);
		break;
	case QOF_SUPPORT_WPE_EIS_TNR:
		bit = BIT(23);
		break;
	case QOF_SUPPORT_WPE_LITE:
		bit = BIT(24);
		break;
	case QOF_SUPPORT_MAE:
		bit = BIT(25);
		break;
	default:
		QOF_LOGE("module not match\n");
	}
	write_mask(g_maped_rg[MAPED_RG_HWCCF_REG_CLR],
				bit,
				bit);
}

static unsigned int get_thread_id_by_pwr_id(u32 pwr)
{
	u32 th_id = IMG_GCE_THREAD_PWR_START;

	switch(pwr) {
	case ISP66_PWR_DIP:
		th_id = IMG_GCE_THREAD_DIP;
		break;
	case ISP66_PWR_TRAW:
		th_id = IMG_GCE_THREAD_TRAW;
		break;
	case ISP66_PWR_WPE_1_EIS_TNR:
		th_id = IMG_GCE_THREAD_WPE_1_EIS_TNR;
		break;
	case ISP66_PWR_WPE_2_LITE:
		th_id = IMG_GCE_THREAD_WPE_2_LITE;
		break;
	case ISP66_PWR_MAE:
		th_id = IMG_GCE_THREAD_MAE;
		break;
	default:
		QOF_LOGI("qof pwr[%u] is not mapping\n", pwr);
		break;
	}
	return th_id;
}

static bool is_qof_engine_enabled(enum ISP66_IMG_PWR mod)
{
	int bit_mod = 0;
	int addr = qof_reg_table[mod][QOF_REG_IMG_QOF_ENG_EN].addr;

	switch(mod) {
	case ISP66_PWR_DIP:
		bit_mod = 4;
		break;
	case ISP66_PWR_TRAW:
		bit_mod = 5;
		break;
	case ISP66_PWR_WPE_1_EIS_TNR:
		bit_mod = 6;
		break;
	case ISP66_PWR_WPE_2_LITE:
		bit_mod = 8;
		break;
	case ISP66_PWR_MAE:
		bit_mod = 9;
		break;
	default:
		QOF_LOGI("qof pwr[%u] is not mapping\n", mod);
		break;
	}

	return (readl(QOF_GET_REMAP_ADDR(addr)) & BIT(bit_mod)) == BIT(bit_mod);
}

static void gce_check_pm_status(struct cmdq_pkt *pkt, u32 pwr)
{
	cmdq_pkt_mem_move_mask(pkt, NULL,
		qof_reg_table[pwr][QOF_REG_IMG_PM_STA].addr,
		qof_reg_table[pwr][QOF_REG_IMG_DUMMY].addr,
		CMDQ_THR_SPR_IDX3,
		~0);

	cmdq_pkt_poll_sleep(pkt, qof_reg_table[pwr][QOF_REG_IMG_PM_STA].val,
		qof_reg_table[pwr][QOF_REG_IMG_PM_STA].addr,
		qof_reg_table[pwr][QOF_REG_IMG_PM_STA].mask);
}

static bool check_cg_status(u32 cg_reg_idx, u32 val)
{
	if((val == 0) || ((readl(g_maped_rg[cg_reg_idx]) & val) != val)) {
		QOF_LOGE("g_maped_rg[%d] CG not ungate(0x%x)!!! backup: (0x%x)\n",
			cg_reg_idx, readl(g_maped_rg[cg_reg_idx]), val);
		mtk_imgsys_cmdq_qof_dump(0, false);
		return false;
	}
	return true;
}

static bool qof_check_module_cg_status(u32 pwr)
{
	void __iomem *addr;

	/*
	if ((readl(g_maped_rg[MAPED_RG_ISP_MAIN_PWR_CON]) & (BIT(30)|BIT(31)))
		!= (BIT(30)|BIT(31))) {
		QOF_LOGI("mod[%u] isp_main is off. sta=0x%x\n",
			pwr, readl(g_maped_rg[MAPED_RG_ISP_MAIN_PWR_CON]));
		return false;
	}
	*/

	addr = QOF_GET_REMAP_ADDR(qof_reg_table[pwr][QOF_REG_IMG_QOF_STATE_DBG].addr);
	if ((readl(addr) & BIT(1)) != BIT(1)) {
		QOF_LOGI("qof[%u] mtcmos is off. sta=0x%x\n", pwr, readl(addr));
		return false;
	}

	switch(pwr) {
	case ISP66_PWR_DIP:
		if (!check_cg_status(MAPED_RG_IMG_CG_DIP_NR3D_CG,
			g_imgsys_cg_value[IMG_CG_DIP_NR3D_CG_TYPE]))
			return false;
		if (!check_cg_status(MAPED_RG_IMG_CG_DIP_NR3D_H_CG,
			g_imgsys_cg_value[IMG_CG_DIP_NR3D_H_CG_TYPE]))
			return false;
		if (!check_cg_status(MAPED_RG_IMG_CG_DIP_SNR_CG,
			g_imgsys_cg_value[IMG_CG_DIP_SNR_CG_TYPE]))
			return false;
		if (!check_cg_status(MAPED_RG_IMG_CG_DIP_SNR_H_CG,
			g_imgsys_cg_value[IMG_CG_DIP_SNR_H_CG_TYPE]))
			return false;
		if (!check_cg_status(MAPED_RG_IMG_CG_DIP_TNC_CG,
			g_imgsys_cg_value[IMG_CG_DIP_TNC_CG_TYPE]))
			return false;
		if (!check_cg_status(MAPED_RG_IMG_CG_DIP_TNC_H_CG,
			g_imgsys_cg_value[IMG_CG_DIP_TNC_H_CG_TYPE]))
			return false;
		if (!check_cg_status(MAPED_RG_IMG_CG_DIP_NR1_CG,
			g_imgsys_cg_value[IMG_CG_DIP_NR1_CG_TYPE]))
			return false;
		if (!check_cg_status(MAPED_RG_IMG_CG_DIP_NR1_H_CG,
			g_imgsys_cg_value[IMG_CG_DIP_NR1_H_CG_TYPE]))
			return false;
		if (!check_cg_status(MAPED_RG_IMG_CG_DIP_NR2_CG,
			g_imgsys_cg_value[IMG_CG_DIP_NR2_CG_TYPE]))
			return false;
		if (!check_cg_status(MAPED_RG_IMG_CG_DIP_NR2_H_CG,
			g_imgsys_cg_value[IMG_CG_DIP_NR2_H_CG_TYPE]))
			return false;
		if (!check_cg_status(MAPED_RG_IMG_CG_DIP_TOP_CG,
			g_imgsys_cg_value[IMG_CG_DIP_TOP_CG_TYPE]))
			return false;
		if (!check_cg_status(MAPED_RG_IMG_CG_DIP_TOP_H_CG,
			g_imgsys_cg_value[IMG_CG_DIP_TOP_H_CG_TYPE]))
			return false;
		break;
	case ISP66_PWR_TRAW:
		if (!check_cg_status(MAPED_RG_IMG_CG_TRAW_CAP_H_CG,
			g_imgsys_cg_value[IMG_CG_TRAW_CAP_H_CG_TYPE]))
			return false;
		if (!check_cg_status(MAPED_RG_IMG_CG_TRAW_MAIN_H_CG,
			g_imgsys_cg_value[IMG_CG_TRAW_MAIN_H_CG_TYPE]))
			return false;
		break;
	case ISP66_PWR_WPE_1_EIS_TNR:
		if (!check_cg_status(MAPED_RG_IMG_CG_WPE_EIS_H_CG,
			g_imgsys_cg_value[IMG_CG_WPE_EIS_H_CG_TYPE]))
			return false;
		if (!check_cg_status(MAPED_RG_IMG_CG_WPE_TNR_H_CG,
			g_imgsys_cg_value[IMG_CG_WPE_TNR_H_CG_TYPE]))
			return false;
		break;
	case ISP66_PWR_WPE_2_LITE:
		if (!check_cg_status(MAPED_RG_IMG_CG_WPE_LITE_H_CG,
			g_imgsys_cg_value[IMG_CG_WPE_LITE_H_CG_TYPE]))
			return false;
		break;
	case ISP66_PWR_MAE:
		if (!check_cg_status(MAPED_RG_IMG_CG_MAE_H_CG,
			g_imgsys_cg_value[IMG_CG_MAE_H_CG_TYPE]))
			return false;
		if (!check_cg_status(MAPED_RG_IMG_CG_MAE_CG,
			g_imgsys_cg_value[IMG_CG_MAE_CG_TYPE]))
			return false;
		break;
	default:
		break;
	}
	return true;
}

static int qof_smi_isp_module_get_if_in_use(void *data, enum ISP66_IMG_PWR module)
{
	int get_result = -1;
	unsigned long flag;
	bool smi_use_qof = false;
	void __iomem *io_addr;
	u32 tmp;

	if (data == NULL) {
		QOF_LOGE("qof get if in use data is null\n");
		return -1;
	}
	if (module < 0 || module >= ISP66_PWR_NUM) {
		QOF_LOGE("qof get_if_in_use module is invalid\n");
		return -1;
	}
	if (g_qof_ver == 0 )
		return 1;
	spin_lock_irqsave(&qof_lock, flag);

	if (imgsys_voter_cnt_locked == 0) {
		// pm get power fail
		smi_use_qof = false;
		get_result = -1;
		goto RETURN_FLOW;
	} else {
		if (is_qof_engine_enabled(module)) {
			if (g_qof_smi_cnt[module] == 0)
				QOF_WRITE_VAL(qof_reg_table[module][QOF_REG_IMG_SCP_SET], 0x1);

			io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[module][QOF_REG_IMG_QOF_STATE_DBG].addr);
			if (readl_poll_timeout_atomic
				(io_addr, tmp, (tmp & BIT(1)) == BIT(1), POLL_DELAY_US, TIMEOUT_1000US) < 0 ||
				qof_check_module_cg_status(module) == false) {
				QOF_LOGE("Error: mod[%d] waiting qof pwr on timeout\n",module);
				smi_use_qof = false;
				get_result = -1;
				goto RETURN_FLOW;
			} else {
				// qof get power success
				smi_use_qof = true;
				g_qof_smi_cnt[module]++;
				get_result = 1;
				imgsys_voter_cnt_locked++;
				goto RETURN_FLOW;
			}
		} else {
			smi_use_qof = false;
			get_result = 1;
		    imgsys_voter_cnt_locked++;
			goto RETURN_FLOW;
		}
	}

RETURN_FLOW:
    //prevent to print log during interrupt disable
	*(bool *)data = smi_use_qof;
	spin_unlock_irqrestore(&qof_lock, flag);
	QOF_LOGI("[%d]get_result=%d, smi_use_qof=%u, mem_cnt=%u, VCORE[0x%x]\n",
		module,
		get_result,
		*(bool *)data,
		g_qof_smi_cnt[module],
		(readl(g_maped_rg[MAPED_RG_ISP_VCORE_PWR_CON])));

	return get_result;
}

#ifndef CONFIG_FPGA_EARLY_PORTING
static int qof_smi_isp_module_get(void *data, enum ISP66_IMG_PWR module)
{
	unsigned long flag;

	if (g_qof_ver == 0)
		return 1;
	/* get is for smi force_all_on dbg mode use */
	if (imgsys_voter_cnt_locked == 0) {
		QOF_LOGI("Staus occur before stream on, turn off qof\n");
		*(bool *)data = false;
		g_qof_ver = 0;
	} else {
		spin_lock_irqsave(&qof_lock, flag);
		imgsys_voter_cnt_locked++;
		spin_unlock_irqrestore(&qof_lock, flag);

		if (qof_smi_isp_module_get_if_in_use(data, module) == -1)
			QOF_LOGE("qof get fail\n");

		spin_lock_irqsave(&qof_lock, flag);
		imgsys_voter_cnt_locked--;
		spin_unlock_irqrestore(&qof_lock, flag);
	}

	return 0;
}
#endif

static int qof_smi_isp_module_put(void *data, int module)
{
	unsigned long flag;
	bool smi_use_qof;

	if (g_qof_ver == 0)
		return 1;
	spin_lock_irqsave(&qof_lock, flag);
	if (data == NULL) {
		QOF_LOGE("data is null,set to default\n");
		smi_use_qof = false;
	} else
		smi_use_qof = *((bool *)data);

	if (imgsys_voter_cnt_locked == 0)
		QOF_LOGE("imgsys_voter_cnt_locked is 0\n");
	else {
		imgsys_voter_cnt_locked--;
		if (smi_use_qof) {
			if (module >= ISP66_PWR_START && module < ISP66_PWR_NUM) {
				g_qof_smi_cnt[module]--;
				if (g_qof_smi_cnt[module] == 0)
					QOF_WRITE_VAL(qof_reg_table[module][QOF_REG_IMG_SCP_CLR], 0x1);
			}
		}
	}
	spin_unlock_irqrestore(&qof_lock, flag);
	if (module >= ISP66_PWR_START && module < ISP66_PWR_NUM) {
		QOF_LOGI("[%d]smi_use_qof=%u, mem_cnt=%u,  VCORE[0x%x]\n",
			module,
			smi_use_qof, g_qof_smi_cnt[module],
			(readl(g_maped_rg[MAPED_RG_ISP_VCORE_PWR_CON])));
	}
	return 0;
}

/* SMI DIP CB */
#ifndef CONFIG_FPGA_EARLY_PORTING
static int smi_isp_dip_get(void *data)
{
	return qof_smi_isp_module_get(data, ISP66_PWR_DIP);
}
#endif

int smi_isp_dip_get_if_in_use(void *data)
{
	return qof_smi_isp_module_get_if_in_use(data, ISP66_PWR_DIP);
}
EXPORT_SYMBOL(smi_isp_dip_get_if_in_use);

int smi_isp_dip_put(void *data)
{
	return qof_smi_isp_module_put(data, ISP66_PWR_DIP);
}
EXPORT_SYMBOL(smi_isp_dip_put);

/* SMI TRAW CB */
#ifndef CONFIG_FPGA_EARLY_PORTING
static int smi_isp_traw_get(void *data)
{
	return qof_smi_isp_module_get(data, ISP66_PWR_TRAW);
}
#endif

int smi_isp_traw_get_if_in_use(void *data)
{
	return qof_smi_isp_module_get_if_in_use(data, ISP66_PWR_TRAW);
}
EXPORT_SYMBOL(smi_isp_traw_get_if_in_use);

int smi_isp_traw_put(void *data)
{
	return qof_smi_isp_module_put(data, ISP66_PWR_TRAW);
}
EXPORT_SYMBOL(smi_isp_traw_put);

/* SMI WPE1 CB */
#ifndef CONFIG_FPGA_EARLY_PORTING
static int smi_isp_wpe1_eis_tnr_get(void *data)
{
	return qof_smi_isp_module_get(data, ISP66_PWR_WPE_1_EIS_TNR);
}
#endif

int smi_isp_wpe1_eis_tnr_get_if_in_use(void *data)
{
	return qof_smi_isp_module_get_if_in_use(data, ISP66_PWR_WPE_1_EIS_TNR);
}
EXPORT_SYMBOL(smi_isp_wpe1_eis_tnr_get_if_in_use);

int smi_isp_wpe1_eis_tnr_put(void *data)
{
	return qof_smi_isp_module_put(data, ISP66_PWR_WPE_1_EIS_TNR);
}
EXPORT_SYMBOL(smi_isp_wpe1_eis_tnr_put);

/* SMI WPE2 CB */
#ifndef CONFIG_FPGA_EARLY_PORTING
static int smi_isp_wpe2_lite_get(void *data)
{
	return qof_smi_isp_module_get(data, ISP66_PWR_WPE_2_LITE);
}
#endif

int smi_isp_wpe2_lite_get_if_in_use(void *data)
{
	return qof_smi_isp_module_get_if_in_use(data, ISP66_PWR_WPE_2_LITE);
}
EXPORT_SYMBOL(smi_isp_wpe2_lite_get_if_in_use);

int smi_isp_wpe2_lite_put(void *data)
{
	return qof_smi_isp_module_put(data, ISP66_PWR_WPE_2_LITE);
}
EXPORT_SYMBOL(smi_isp_wpe2_lite_put);

/* SMI MAE CB */
#ifndef CONFIG_FPGA_EARLY_PORTING
static int smi_isp_mae_get(void *data)
{
	return qof_smi_isp_module_get(data, ISP66_PWR_MAE);
}
#endif

int smi_isp_mae_get_if_in_use(void *data)
{
	return qof_smi_isp_module_get_if_in_use(data, ISP66_PWR_MAE);
}
EXPORT_SYMBOL(smi_isp_mae_get_if_in_use);

int smi_isp_mae_put(void *data)
{
	return qof_smi_isp_module_put(data, ISP66_PWR_MAE);
}
EXPORT_SYMBOL(smi_isp_mae_put);

#ifndef CONFIG_FPGA_EARLY_PORTING
static struct smi_user_pwr_ctrl smi_isp_dip_pwr_cb = {
	 .name = "qof_isp_dip",
	 .data = &is_smi_use_qof_locked[ISP66_PWR_DIP],
	 .smi_user_id =  MTK_SMI_IMG_DIP,
	 .smi_user_get = smi_isp_dip_get,
	 .smi_user_get_if_in_use = smi_isp_dip_get_if_in_use,
	 .smi_user_put = smi_isp_dip_put,
};

static struct smi_user_pwr_ctrl smi_isp_traw_pwr_cb = {
	 .name = "qof_isp_traw",
	 .data = &is_smi_use_qof_locked[ISP66_PWR_TRAW],
	 .smi_user_id =  MTK_SMI_IMG_TRAW,
	 .smi_user_get = smi_isp_traw_get,
	 .smi_user_get_if_in_use = smi_isp_traw_get_if_in_use,
	 .smi_user_put = smi_isp_traw_put,
};

static struct smi_user_pwr_ctrl smi_isp_wpe1_eis_tnr_pwr_cb = {
	 .name = "qof_isp_wpe1_eis_tnr",
	 .data = &is_smi_use_qof_locked[ISP66_PWR_WPE_1_EIS_TNR],
	 .smi_user_id =  MTK_SMI_IMG_WPE_EIS,
	 .smi_user_get = smi_isp_wpe1_eis_tnr_get,
	 .smi_user_get_if_in_use = smi_isp_wpe1_eis_tnr_get_if_in_use,
	 .smi_user_put = smi_isp_wpe1_eis_tnr_put,
};

static struct smi_user_pwr_ctrl smi_isp_wpe2_lite_pwr_cb = {
	 .name = "qof_isp_wpe2_lite",
	 .data = &is_smi_use_qof_locked[ISP66_PWR_WPE_2_LITE],
	 .smi_user_id =  MTK_SMI_IMG_WPE_LITE,
	 .smi_user_get = smi_isp_wpe2_lite_get,
	 .smi_user_get_if_in_use = smi_isp_wpe2_lite_get_if_in_use,
	 .smi_user_put = smi_isp_wpe2_lite_put,
};

static struct smi_user_pwr_ctrl smi_isp_mae_pwr_cb = {
	 .name = "qof_isp_mae",
	 .data = &is_smi_use_qof_locked[ISP66_PWR_MAE],
	 .smi_user_id =  MTK_SMI_IMG_MAE,
	 .smi_user_get = smi_isp_mae_get,
	 .smi_user_get_if_in_use = smi_isp_mae_get_if_in_use,
	 .smi_user_put = smi_isp_mae_put,
};
#endif

static void imgsys_cmdq_qof_set_restore_done(struct cmdq_pkt *pkt, u32 pwr_id)
{
	unsigned int addr;
	unsigned int val;
	unsigned int mask;
	struct qof_events *qof_event;

	if (pkt == NULL || pwr_id >= ISP66_PWR_NUM) {
		QOF_LOGI("qof param wrong!\n");
		return;
	}

	addr = qof_reg_table[pwr_id][QOF_REG_IMG_GCE_RESTORE_DONE].addr;
	val = qof_reg_table[pwr_id][QOF_REG_IMG_GCE_RESTORE_DONE].val;
	mask = qof_reg_table[pwr_id][QOF_REG_IMG_GCE_RESTORE_DONE].mask;
	qof_event = &qof_events_isp66[pwr_id];

	// set restore done
	cmdq_pkt_write(pkt, NULL, addr /* address*/ , val /* val */ , mask /* mask */ );

	// put down hw event
	cmdq_pkt_clear_event(pkt, qof_event->hw_event_restore);

}

static void mtk_imgsys_qof_print_hw_info(u32 mod)
{
	struct qof_events *event;

	if (IS_MOD_SUPPORT_QOF(mod) == false)
		return;

	event = &qof_events_isp66[mod];

	QOF_LOGI("mod[%d]rg(0x%x):0x%x;rg(0x%x):0x%x;rg(0x%x):0x%x;cnt:%u;rg(0x%x):0x%x;rg(0x%x):0x%x;rg(0x%x):0x%x;"
		"rg(0x%x):0x%x;rg(0x%x):0x%x;rg(0x%x):0x%x;rg(0x%x):0x%08x;rg(0x%x):0x%x;rg(0x%x):0x%x;",
	mod,
	qof_reg_table[mod][QOF_REG_IMG_VM_A].addr,
	readl
	(g_maped_rg[MAPED_RG_QOF_CNT_A_REG_BASE] + (qof_reg_table[mod][QOF_REG_IMG_VM_A].addr - QOF_IMG_EVENT_A)),
	qof_reg_table[mod][QOF_REG_IMG_VM_B].addr,
	readl
	(g_maped_rg[MAPED_RG_QOF_CNT_B_REG_BASE] + (qof_reg_table[mod][QOF_REG_IMG_VM_B].addr - QOF_IMG_EVENT_B)),
	qof_reg_table[mod][QOF_REG_IMG_VM_C].addr,
	readl
	(g_maped_rg[MAPED_RG_QOF_CNT_C_REG_BASE] + (qof_reg_table[mod][QOF_REG_IMG_VM_C].addr - QOF_IMG_EVENT_C)),
	**((unsigned int **)g_qof_work_buf_va),
	qof_reg_table[mod][QOF_REG_IMG_QOF_VOTER_DBG].addr,
	readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_QOF_VOTER_DBG].addr)),
	qof_reg_table[mod][QOF_REG_IMG_TRG_ON_CNT].addr,
	readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_TRG_ON_CNT].addr)),
	qof_reg_table[mod][QOF_REG_IMG_ITC_SRC_SEL].addr,
	readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_ITC_SRC_SEL].addr)),
	qof_reg_table[mod][QOF_REG_IMG_PWR_ACK_2ND_WAIT_TH].addr,
	readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_PWR_ACK_2ND_WAIT_TH].addr)),
	qof_reg_table[mod][QOF_REG_IMG_POWER_STATE].addr,
	readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_POWER_STATE].addr)),
	qof_reg_table[mod][QOF_REG_IMG_GCE_SAVE_DONE].addr,
	readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_GCE_SAVE_DONE].addr)),
	QOF_REG_BASE+0xa74,
	readl(QOF_GET_REMAP_ADDR(QOF_REG_BASE+0xa74)),
	qof_reg_table[mod][QOF_REG_IMG_HW_SET_EN].addr,
	readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_HW_SET_EN].addr)),
	qof_reg_table[mod][QOF_REG_IMG_GCE_RESTORE_EN].addr,
	readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_GCE_RESTORE_EN].addr)));


	QOF_LOGI("qof_hw_info:rg(0x%x):0x%x;rg(0x%x):0x%x;rg(0x%x):0x%x;rg(0x%x):0x%x;rg(0x%x):0x%08x;",
	qof_reg_table[mod][QOF_REG_IMG_QOF_DONE_STATUS].addr,
	readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_QOF_DONE_STATUS].addr)),
	qof_reg_table[mod][QOF_REG_IMG_ITC_STATUS].addr,
	readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_ITC_STATUS].addr)),
	qof_reg_table[mod][QOF_REG_IMG_QOF_MTC_ST_LSB].addr,
	readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_QOF_MTC_ST_LSB].addr)),
	qof_reg_table[mod][QOF_REG_IMG_QOF_MTC_ST_MSB2].addr,
	readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_QOF_MTC_ST_MSB2].addr)),
	qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_MTCMOS].addr,
	readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_MTCMOS].addr)));

	if (mod == QOF_SUPPORT_DIP) {
		QOF_LOGI("DIP_CINE extra:rg(0x%x):0x%x;rg(0x%x):0x%x;rg(0x%x):0x%x;",
		qof_reg_table[mod][QOF_REG_IMG_QOF_MTC_ST_LSB_DIP_CINE].addr,
		readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_QOF_MTC_ST_LSB_DIP_CINE].addr)),
		qof_reg_table[mod][QOF_REG_IMG_QOF_MTC_ST_MSB2_DIP_CINE].addr,
		readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_QOF_MTC_ST_MSB2_DIP_CINE].addr)),
		qof_reg_table[mod][QOF_REG_IMG_QOF_VOTER_DBG_DIP_CINE].addr,
		readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_QOF_VOTER_DBG_DIP_CINE].addr)));
	}
}

static void mtk_qof_print_mtcmos_status(void)
{
	QOF_LOGI("MTCMOS:cnt[%u]VCORE[0x%x]Link[0x%x]",
		imgsys_voter_cnt_locked,
		(readl(g_maped_rg[MAPED_RG_ISP_VCORE_PWR_CON])),
		(readl(g_maped_rg[MAPED_RG_HWCCF_REG_STA])));
}

static void mtk_qof_print_pm_status(void)
{
	QOF_LOGI("PM:DIP[0x%x]DIP_CINE[0x%x]TRAW[0x%x]W1[0x%x]W2[0x%x]MAE[0x%x]",
		(readl(g_maped_rg[MAPED_RG_QOF_PM_DIP])),
		(readl(g_maped_rg[MAPED_RG_QOF_PM_DIP_CINE])),
		(readl(g_maped_rg[MAPED_RG_QOF_PM_TRAW])),
		(readl(g_maped_rg[MAPED_RG_QOF_PM_WPE_EIS])),
		(readl(g_maped_rg[MAPED_RG_QOF_PM_WPE_LITE])),
		(readl(g_maped_rg[MAPED_RG_QOF_PM_MAE])));
}

static void mtk_qof_print_rtff_status(void)
{
	QOF_LOGI("DBG:DIP[0x%x]DIP_CINE[0x%x]TRAW[0x%x]W1[0x%x]W2[0x%x]MAE[0x%x]",
		(readl(g_maped_rg[MAPED_RG_RTFF_DIP_BASE])),
		(readl(g_maped_rg[MAPED_RG_RTFF_DIP_CINE_BASE])),
		(readl(g_maped_rg[MAPED_RG_RTFF_TRAW_BASE])),
		(readl(g_maped_rg[MAPED_RG_RTFF_WPE_EIS_TNR_BASE])),
		(readl(g_maped_rg[MAPED_RG_RTFF_WPE_LITE_BASE])),
		(readl(g_maped_rg[MAPED_RG_RTFF_MAE_BASE])));
}

static void mtk_qof_print_debug_dummy_status(void)
{
	QOF_LOGI("DBG:DIP[0x%x]CINE[0x%x]TRAW[0x%x]W1[0x%x]W2[0x%x]MAE[0x%x]",
		(readl(g_maped_rg[MAPED_RG_DIP_DUMMY_REG])),
		(readl(g_maped_rg[MAPED_RG_DIP_CINE_DUMMY_REG])),
		(readl(g_maped_rg[MAPED_RG_TRAW_DUMMY_REG])),
		(readl(g_maped_rg[MAPED_RG_WPE_EIS_TNR_DUMMY_REG])),
		(readl(g_maped_rg[MAPED_RG_WPE_LITE_DUMMY_REG])),
		(readl(g_maped_rg[MAPED_RG_MAE_DUMMY_REG])));
}

static void mtk_qof_print_cg_status(void)
{
	void __iomem *addr;
	unsigned int addr_val;

	addr = QOF_GET_REMAP_ADDR(qof_reg_table[ISP66_PWR_DIP][QOF_REG_IMG_QOF_STATE_DBG].addr);
	addr_val = readl(addr);
	if (((addr_val & BIT(1)) == BIT(1)) ||
		((addr_val & BIT(6)) == BIT(6))) {
		QOF_LOGI("DIP CG: MAIN[0x%x], NR3D[0x%x](0x%x), NR3D_H[0x%x](0x%x), SNR[0x%x](0x%x), SNR_H[0x%x](0x%x)",
		(readl(g_maped_rg[MAPED_RG_IMG_CG_IMGSYS_MAIN])),
		(readl(g_maped_rg[MAPED_RG_IMG_CG_DIP_NR3D_CG])), g_imgsys_cg_value[IMG_CG_DIP_NR3D_CG_TYPE],
		(readl(g_maped_rg[MAPED_RG_IMG_CG_DIP_NR3D_H_CG])), g_imgsys_cg_value[IMG_CG_DIP_NR3D_H_CG_TYPE],
		(readl(g_maped_rg[MAPED_RG_IMG_CG_DIP_SNR_CG])), g_imgsys_cg_value[IMG_CG_DIP_SNR_CG_TYPE],
		(readl(g_maped_rg[MAPED_RG_IMG_CG_DIP_SNR_H_CG])), g_imgsys_cg_value[IMG_CG_DIP_SNR_H_CG_TYPE]);
		QOF_LOGI("DIP CG: TNC[0x%x](0x%x), TNC_H[0x%x](0x%x), NR1[0x%x](0x%x), NR1_H[0x%x](0x%x)",
		(readl(g_maped_rg[MAPED_RG_IMG_CG_DIP_TNC_CG])), g_imgsys_cg_value[IMG_CG_DIP_TNC_CG_TYPE],
		(readl(g_maped_rg[MAPED_RG_IMG_CG_DIP_TNC_H_CG])), g_imgsys_cg_value[IMG_CG_DIP_TNC_H_CG_TYPE],
		(readl(g_maped_rg[MAPED_RG_IMG_CG_DIP_NR1_CG])), g_imgsys_cg_value[IMG_CG_DIP_NR1_CG_TYPE],
		(readl(g_maped_rg[MAPED_RG_IMG_CG_DIP_NR1_H_CG])), g_imgsys_cg_value[IMG_CG_DIP_NR1_H_CG_TYPE]);
		QOF_LOGI("DIP CG: NR2[0x%x](0x%x), NR2_H[0x%x](0x%x), TOP[0x%x](0x%x), TOP_H[0x%x](0x%x)",
		(readl(g_maped_rg[MAPED_RG_IMG_CG_DIP_NR2_CG])), g_imgsys_cg_value[IMG_CG_DIP_NR2_CG_TYPE],
		(readl(g_maped_rg[MAPED_RG_IMG_CG_DIP_NR2_H_CG])), g_imgsys_cg_value[IMG_CG_DIP_NR2_H_CG_TYPE],
		(readl(g_maped_rg[MAPED_RG_IMG_CG_DIP_TOP_CG])), g_imgsys_cg_value[IMG_CG_DIP_TOP_CG_TYPE],
		(readl(g_maped_rg[MAPED_RG_IMG_CG_DIP_TOP_H_CG])), g_imgsys_cg_value[IMG_CG_DIP_TOP_H_CG_TYPE]);
		addr = QOF_GET_REMAP_ADDR(qof_reg_table[ISP66_PWR_DIP][QOF_REG_IMG_PWR_HWCCF_MTCMOS].addr);
		addr_val = readl(addr);
		if (((addr_val & BIT(6)) == BIT(6))) {
			QOF_LOGI("CINE CG: CINE[0x%x](0x%x), CINE_H[0x%x](0x%x), BOK[0x%x](0x%x), BOK_H[0x%x](0x%x)",
			(readl(g_maped_rg[MAPED_RG_IMG_CG_DIP_CINE_CG])),
				g_imgsys_cg_value[IMG_CG_DIP_CINE_CG_TYPE],
			(readl(g_maped_rg[MAPED_RG_IMG_CG_DIP_CINE_H_CG])),
				g_imgsys_cg_value[IMG_CG_DIP_CINE_H_CG_TYPE],
			(readl(g_maped_rg[MAPED_RG_IMG_CG_DIP_BOK_CG])),
				g_imgsys_cg_value[IMG_CG_DIP_BOK_CG_TYPE],
			(readl(g_maped_rg[MAPED_RG_IMG_CG_DIP_BOK_H_CG])),
				g_imgsys_cg_value[IMG_CG_DIP_BOK_H_CG_TYPE]);
		}
	} else
		QOF_LOGI("qof mtcmos DIP is off. sta=0x%x", readl(addr));

	addr = QOF_GET_REMAP_ADDR(qof_reg_table[ISP66_PWR_TRAW][QOF_REG_IMG_QOF_STATE_DBG].addr);
	addr_val = readl(addr);
	if (((addr_val & BIT(1)) == BIT(1)) ||
		((addr_val & BIT(6)) == BIT(6))) {
		QOF_LOGI("TRAW CG: TRAW_CAP[0x%x](0x%x), TRAW_MAIN[0x%x](0x%x)",
		(readl(g_maped_rg[MAPED_RG_IMG_CG_TRAW_CAP_H_CG])), g_imgsys_cg_value[IMG_CG_TRAW_CAP_H_CG_TYPE],
		(readl(g_maped_rg[MAPED_RG_IMG_CG_TRAW_MAIN_H_CG])), g_imgsys_cg_value[IMG_CG_TRAW_MAIN_H_CG_TYPE]);
	} else
		QOF_LOGI("qof mtcmos TRAW is off. sta=0x%x",  readl(addr));

	addr = QOF_GET_REMAP_ADDR(qof_reg_table[ISP66_PWR_WPE_1_EIS_TNR][QOF_REG_IMG_QOF_STATE_DBG].addr);
	addr_val = readl(addr);
	if (((addr_val & BIT(1)) == BIT(1)) ||
		((addr_val & BIT(6)) == BIT(6))) {
		QOF_LOGI("WPE_EIS_TNR CG: WPE_EIS[0x%x](0x%x) WPE_TNR[0x%x](0x%x)",
		(readl(g_maped_rg[MAPED_RG_IMG_CG_WPE_EIS_H_CG])), g_imgsys_cg_value[IMG_CG_WPE_EIS_H_CG_TYPE],
		(readl(g_maped_rg[MAPED_RG_IMG_CG_WPE_TNR_H_CG])), g_imgsys_cg_value[IMG_CG_WPE_TNR_H_CG_TYPE]);
	} else
		QOF_LOGI("qof mtcmos WPE_EIS_TNR is off. sta=0x%x", readl(addr));

	addr = QOF_GET_REMAP_ADDR(qof_reg_table[ISP66_PWR_WPE_2_LITE][QOF_REG_IMG_QOF_STATE_DBG].addr);
	addr_val = readl(addr);
	if (((addr_val & BIT(1)) == BIT(1)) ||
		((addr_val & BIT(6)) == BIT(6))) {
		QOF_LOGI("WPE_LITE CG: WPE_LITE[0x%x](0x%x)",
		(readl(g_maped_rg[MAPED_RG_IMG_CG_WPE_LITE_H_CG])), g_imgsys_cg_value[IMG_CG_WPE_LITE_H_CG_TYPE]);
	} else
		QOF_LOGI("qof mtcmos WPE_LITE is off. sta=0x%x", readl(addr));

	addr = QOF_GET_REMAP_ADDR(qof_reg_table[ISP66_PWR_MAE][QOF_REG_IMG_QOF_STATE_DBG].addr);
	addr_val = readl(addr);
	if (((addr_val & BIT(1)) == BIT(1)) ||
		((addr_val & BIT(6)) == BIT(6))) {
		QOF_LOGI("MAE CG: MAE[0x%x](0x%x),  MAE_H[0x%x](0x%x)",
		(readl(g_maped_rg[MAPED_RG_IMG_CG_MAE_CG])), g_imgsys_cg_value[IMG_CG_MAE_CG_TYPE],
		(readl(g_maped_rg[MAPED_RG_IMG_CG_MAE_H_CG])), g_imgsys_cg_value[IMG_CG_MAE_H_CG_TYPE]);
	} else
		QOF_LOGI("qof mtcmos MAE is off. sta=0x%x", readl(addr));
}

static void imgsys_cmdq_init_qof_events(void)
{
	struct qof_events *event;
	u32 usr_id = 0;

	for(usr_id = ISP66_PWR_START; usr_id < ISP66_PWR_NUM; usr_id++) {
		event = &qof_events_isp66[usr_id];
		event->sw_event_lock = sw_event_lock_list[usr_id];
		event->hw_event_restore = hw_event_restore_list[usr_id];
	}
}

static void imgsys_cmdq_qof_init_pwr_thread(struct mtk_imgsys_dev *imgsys_dev)
{
	struct device *dev = imgsys_dev->dev;
	u32 thd_idx = 0;
	u32 idx = 0;

	for (thd_idx = IMGSYS_NOR_THD; thd_idx < IMGSYS_NOR_THD + IMGSYS_PWR_THD; thd_idx++) {
		idx = thd_idx - IMGSYS_NOR_THD;
		if (idx < QOF_TOTAL_THREAD) {
			imgsys_pwr_clt[thd_idx - IMGSYS_NOR_THD] = cmdq_mbox_create(dev, thd_idx);
			QOF_LOGI(
				"%s: cmdq_mbox_create pwr_thd(%d, 0x%lx)",
				__func__, thd_idx, (unsigned long)imgsys_pwr_clt[thd_idx - IMGSYS_NOR_THD]);
		}
	}
}

static void qof_cmdq_set_module_rst(struct mtk_imgsys_dev *imgsys_dev,
		struct cmdq_pkt *pkt,
		const struct imgsys_mtcmos_data *pwr)
{

	if (imgsys_dev == NULL || pkt == NULL || pwr == NULL) {
		QOF_LOGE("param is null (%d/%d/%d)",
			(imgsys_dev == NULL), (pkt == NULL), (pwr == NULL));
		return;
	}

	switch (pwr->pwr_id) {
	case ISP66_PWR_DIP:
		if (imgsys_dev->modules[IMGSYS_MOD_DIP].cmdq_set)
			imgsys_dev->modules[IMGSYS_MOD_DIP].cmdq_set(imgsys_dev, pkt, REG_MAP_E_DIP);
		else
			QOF_LOGE("cmdq_set function pointer is null");
		break;
	case ISP66_PWR_TRAW:
		if (imgsys_dev->modules[IMGSYS_MOD_TRAW].cmdq_set)
			imgsys_dev->modules[IMGSYS_MOD_TRAW].cmdq_set(imgsys_dev, pkt, REG_MAP_E_TRAW);
		else
			QOF_LOGE("cmdq_set function pointer is null");
		break;
	case ISP66_PWR_WPE_1_EIS_TNR:
		if (imgsys_dev->modules[IMGSYS_MOD_WPE].cmdq_set)
			imgsys_dev->modules[IMGSYS_MOD_WPE].cmdq_set(imgsys_dev, pkt, REG_MAP_E_WPE_EIS);
		else
			QOF_LOGE("cmdq_set function pointer is null");
		if (imgsys_dev->modules[IMGSYS_MOD_WPE].cmdq_set)
			imgsys_dev->modules[IMGSYS_MOD_WPE].cmdq_set(imgsys_dev, pkt, REG_MAP_E_WPE_TNR);
		else
			QOF_LOGE("cmdq_set function pointer is null");
		if (imgsys_dev->modules[IMGSYS_MOD_PQDIP].cmdq_set)
			imgsys_dev->modules[IMGSYS_MOD_PQDIP].cmdq_set(imgsys_dev, pkt, REG_MAP_E_PQDIP_A);
		else
			QOF_LOGE("cmdq_set function pointer is null");
		if (imgsys_dev->modules[IMGSYS_MOD_PQDIP].cmdq_set)
			imgsys_dev->modules[IMGSYS_MOD_PQDIP].cmdq_set(imgsys_dev, pkt, REG_MAP_E_PQDIP_B);
		else
			QOF_LOGE("cmdq_set function pointer is null");
		break;
	case ISP66_PWR_WPE_2_LITE:
		if (imgsys_dev->modules[IMGSYS_MOD_WPE].cmdq_set)
			imgsys_dev->modules[IMGSYS_MOD_WPE].cmdq_set(imgsys_dev, pkt, REG_MAP_E_WPE_LITE);
		else
			QOF_LOGE("cmdq_set function pointer is null");
		if (imgsys_dev->modules[IMGSYS_MOD_ME].cmdq_set)
			imgsys_dev->modules[IMGSYS_MOD_ME].cmdq_set(imgsys_dev, pkt, REG_MAP_E_ME);
		else
			QOF_LOGE("cmdq_set function pointer is null");
		break;
	case ISP66_PWR_MAE:
		if (imgsys_dev->modules[IMGSYS_MOD_MAE].cmdq_set)
			imgsys_dev->modules[IMGSYS_MOD_MAE].cmdq_set(imgsys_dev, pkt, REG_MAP_E_MAE);
		else
			QOF_LOGE("cmdq_set function pointer is null");
		break;
	default:
		QOF_LOGE("case invalid[%u]\n", pwr->pwr_id);
		break;
	}
}

static void imgsys_cmdq_restore_locked(struct mtk_imgsys_dev *imgsys_dev,
		struct cmdq_pkt *pkt,
		const struct imgsys_mtcmos_data *pwr)
{
	if (imgsys_dev == NULL || pkt == NULL || pwr == NULL) {
		QOF_LOGE("param is null (%d/%d/%d)\n",
			(imgsys_dev == NULL), (pkt == NULL), (pwr == NULL));
		return;
	}

	/* set module rst */

	qof_cmdq_set_module_rst(imgsys_dev, pkt, pwr);

	/* register qof */
	if (pwr->qof_restore_done)
		pwr->qof_restore_done(pkt, pwr->pwr_id);

}

static void qof_start_pwr_restore_task(struct mtk_imgsys_dev *imgsys_dev,
		struct cmdq_client *client, u32 pwr_id, u32 th_id,
		struct qof_events *event)
{
	struct cmdq_pkt *restore_pkt;
	int ret;

	if (pwr_id >= ISP66_PWR_NUM || th_id >= IMG_GCE_THREAD_PWR_END) {
		QOF_LOGI("%s:qof id is invalid %u/%u\n", __func__, pwr_id, th_id);
		return;
	}

	restore_pkt = pwr_buf_handle[th_id].restore_pkt;

	/* Power on kernel thread */
	cmdq_mbox_enable(client->chan);

	if (!restore_pkt) {
		restore_pkt = pwr_buf_handle[th_id].restore_pkt = cmdq_pkt_create(client);
		if (!restore_pkt) {
			QOF_LOGI("%s:create cmdq package fail\n", __func__);
			return;
		}
	}

	/* Program start */
	/* Wait for restore hw event */
	cmdq_pkt_wfe(restore_pkt, event->hw_event_restore);

	gce_check_pm_status(restore_pkt, pwr_id);

	// wa for gce thd lacked
	imgsys_cmdq_restore_locked(imgsys_dev, restore_pkt,
		&isp66_module_data[pwr_id]);

	/* Program end */
	restore_pkt->priority = IMGSYS_PRI_HIGH;
	restore_pkt->no_irq = true;
	cmdq_pkt_finalize_loop(restore_pkt);
	ret = cmdq_pkt_flush_async(restore_pkt, NULL, (void *)restore_pkt);
	if (ret < 0)
		QOF_LOGE("cmdq pkt flush fail");
}

//TODO: refine it with qof_start_pwr_loop
static void qof_mapping_pwr_loop(u32 pwr, struct mtk_imgsys_dev *imgsys_dev)
{
	u32 th_id = IMG_GCE_THREAD_PWR_START;

	if (!imgsys_dev) {
		cmdq_err("qof imgsys_dev is NULL");
		return;
	}

	th_id = get_thread_id_by_pwr_id(pwr);
	if (th_id >= QOF_TOTAL_THREAD) {
		cmdq_err("qof th_id mapping wrong[%u]\n", th_id);
		return;
	}

	if (imgsys_pwr_clt[th_id])
		qof_start_pwr_restore_task(imgsys_dev, imgsys_pwr_clt[th_id], pwr, th_id, &qof_events_isp66[pwr]);
	else
		QOF_LOGI("qof imgsys_pwr_clt[%u] = null thid=%d\n", pwr, th_id);
}

static void qof_start_pwr_loop(struct mtk_imgsys_dev *imgsys_dev)
{
	u32 pwr = ISP66_PWR_START;

	if (!imgsys_dev) {
		cmdq_err("qof imgsys_dev is NULL");
		return;
	}

	for (; (pwr < ISP66_PWR_NUM); pwr++) {
		/* Initial power restore thread */
		qof_mapping_pwr_loop(pwr, imgsys_dev);
	}
}

static void qof_start_all_gce_loop(struct mtk_imgsys_dev *imgsys_dev)
{
	qof_start_pwr_loop(imgsys_dev);
}

static void qof_stop_all_gce_loop(void)
{
	int idx = 0;
	u32 thd_idx = 0;

	/* pwr thread */
	for (thd_idx = IMGSYS_NOR_THD; thd_idx < IMGSYS_NOR_THD + IMGSYS_PWR_THD; thd_idx++) {
		idx = thd_idx - IMGSYS_NOR_THD;
		if (idx >= QOF_TOTAL_THREAD || idx < 0) {
			QOF_LOGE("idx is wrong %d\n", idx);
			continue;
		}

		if (imgsys_pwr_clt[idx] != NULL) {
			cmdq_mbox_stop(imgsys_pwr_clt[idx]);
			cmdq_mbox_disable(imgsys_pwr_clt[idx]->chan);
		}
		if (pwr_buf_handle[idx].restore_pkt != NULL) {
			cmdq_pkt_destroy(pwr_buf_handle[idx].restore_pkt);
			pwr_buf_handle[idx].restore_pkt = NULL;
		}
	}
}

static void imgsys_cmdq_qof_alloc_buf(struct cmdq_client *imgsys_clt, u32 **buf_va, dma_addr_t *buf_pa)
{
	int *p;

	if (!imgsys_clt) {
		cmdq_err("param is NULL");
		dump_stack();
		return;
	}

	*buf_va = cmdq_mbox_buf_alloc(imgsys_clt, buf_pa);
	if (*buf_va) {
		p = (int *)*buf_va;
		*p = 0;
	} else {
		pr_err("%s: cmdq mbox buf alloc fail\n", __func__);
	}
}

void mtk_imgsys_cmdq_qof_init(struct mtk_imgsys_dev *imgsys_dev, struct cmdq_client *imgsys_clt)
{
	int ver = 0;
	int rg_idx = 0;
	unsigned long flag;
	u32 pwr = 0;

	QOF_LOGI("+\n");
	if (of_property_read_u32_index(imgsys_dev->dev->of_node,
		"mediatek,imgsys-qof-ver", 0, &ver) == 0)
		QOF_LOGI("[%s] qof version = %u\n", __func__, ver);

	/* init global val */
	imgsys_dev->qof_ver = ver;
	g_qof_ver = ver;
	g_qof_debug_level = 0;
	g_imgsys_dev = imgsys_dev;
	is_poll_event_mode = false;
	spin_lock_init(&qof_lock);
	spin_lock_irqsave(&qof_lock, flag);
	imgsys_voter_cnt_locked = 0;
	for(pwr = ISP66_PWR_START; pwr < ISP66_PWR_NUM; pwr++) {
		is_smi_use_qof_locked[pwr] = false;
		g_qof_smi_cnt[pwr] = 0;
	}
	spin_unlock_irqrestore(&qof_lock, flag);

	if (imgsys_dev->qof_ver == MTK_IMGSYS_QOF_FUNCTION_OFF)
		return;

	QOF_LOGI("qof version = %u, poll_event_mode = %d", ver, is_poll_event_mode);

	//TODO check initial work buffer va

	QOF_LOGI("check imgsys_dev->work_buf_va = %p", imgsys_dev->work_buf_va);

	/* allocate work buf */
	imgsys_cmdq_qof_alloc_buf(imgsys_clt, &(imgsys_dev->work_buf_va), &(imgsys_dev->work_buf_pa));
	g_qof_work_buf_va = &(imgsys_dev->work_buf_va);
	g_work_buf_pa = imgsys_dev->work_buf_pa;

	imgsys_cmdq_qof_init_pwr_thread(imgsys_dev);

	imgsys_cmdq_init_qof_events();

	/* ioremap rg */
	g_maped_rg[MAPED_RG_ISP_VCORE_PWR_CON]		= ioremap(ISP_VCORE_PWR_CON, 4);

	g_maped_rg[MAPED_RG_IMG_CG_IMGSYS_MAIN]		= ioremap(IMG_CG_IMGSYS_MAIN, 4);
	g_maped_rg[MAPED_RG_IMG_CG_DIP_BOK_CG]		= ioremap(IMG_CG_DIP_BOK_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_DIP_BOK_H_CG]	= ioremap(IMG_CG_DIP_BOK_H_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_DIP_NR3D_CG]		= ioremap(IMG_CG_DIP_NR3D_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_DIP_NR3D_H_CG]	= ioremap(IMG_CG_DIP_NR3D_H_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_DIP_SNR_CG]		= ioremap(IMG_CG_DIP_SNR_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_DIP_SNR_H_CG]	= ioremap(IMG_CG_DIP_SNR_H_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_DIP_TNC_CG]		= ioremap(IMG_CG_DIP_TNC_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_DIP_TNC_H_CG]	= ioremap(IMG_CG_DIP_TNC_H_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_DIP_NR1_CG]		= ioremap(IMG_CG_DIP_NR1, 4);
	g_maped_rg[MAPED_RG_IMG_CG_DIP_NR1_H_CG]	= ioremap(IMG_CG_DIP_NR1_H_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_DIP_NR2_CG]		= ioremap(IMG_CG_DIP_NR2, 4);
	g_maped_rg[MAPED_RG_IMG_CG_DIP_NR2_H_CG]	= ioremap(IMG_CG_DIP_NR2_H_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_DIP_TOP_CG]		= ioremap(IMG_CG_DIP_TOP, 4);
	g_maped_rg[MAPED_RG_IMG_CG_DIP_TOP_H_CG]	= ioremap(IMG_CG_DIP_TOP_H_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_DIP_CINE_CG]		= ioremap(IMG_CG_DIP_CINE, 4);
	g_maped_rg[MAPED_RG_IMG_CG_DIP_CINE_H_CG]	= ioremap(IMG_CG_DIP_CINE_H_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_TRAW_CAP_H_CG]	= ioremap(IMG_CG_TRAW_CAP_H_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_TRAW_MAIN_H_CG]	= ioremap(IMG_CG_TRAW_MAIN_H_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_WPE_EIS_H_CG]	= ioremap(IMG_CG_WPE_EIS_H_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_WPE_TNR_H_CG]	= ioremap(IMG_CG_WPE_TNR_H_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_WPE_LITE_H_CG]	= ioremap(IMG_CG_WPE_LITE_H_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_MAE_CG]			= ioremap(IMG_CG_MAE_CG, 4);
	g_maped_rg[MAPED_RG_IMG_CG_MAE_H_CG]		= ioremap(IMG_CG_MAE_H_CG, 4);

	g_maped_rg[MAPED_RG_QOF_REG_BASE]			= ioremap(QOF_REG_BASE, 4);
	g_maped_rg[MAPED_RG_QOF_CNT_A_REG_BASE]		= ioremap(QOF_IMG_EVENT_A, 4);
	g_maped_rg[MAPED_RG_QOF_CNT_B_REG_BASE]		= ioremap(QOF_IMG_EVENT_B, 4);
	g_maped_rg[MAPED_RG_QOF_CNT_C_REG_BASE]		= ioremap(QOF_IMG_EVENT_C, 4);

	g_maped_rg[MAPED_RG_MMPC_REG_BASE]			= ioremap(MMPC_REG_BASE, 4);

	g_maped_rg[MAPED_RG_HWCCF_REG_CLR]			= ioremap(HWCCF_LINK_CLR_ADDR, 4);
	g_maped_rg[MAPED_RG_HWCCF_REG_SET]			= ioremap(HWCCF_LINK_SET_ADDR, 4);
	g_maped_rg[MAPED_RG_HWCCF_REG_STA]			= ioremap(HWCCF_LINK_STA_ADDR, 4);

	g_maped_rg[MAPED_RG_RTFF_DIP_BASE]			= ioremap(RTFF_REG_DIP_BASE, 4);
	g_maped_rg[MAPED_RG_RTFF_DIP_CINE_BASE]		= ioremap(RTFF_REG_DIP_CINE_BASE, 4);
	g_maped_rg[MAPED_RG_RTFF_TRAW_BASE]			= ioremap(RTFF_REG_TRAW_BASE, 4);
	g_maped_rg[MAPED_RG_RTFF_WPE_EIS_TNR_BASE]	= ioremap(RTFF_REG_WPE_EIS_TNR_BASE, 4);
	g_maped_rg[MAPED_RG_RTFF_WPE_LITE_BASE]		= ioremap(RTFF_REG_WPE_LITE_BASE, 4);
	g_maped_rg[MAPED_RG_RTFF_MAE_BASE]			= ioremap(RTFF_REG_MAE_BASE, 4);

	g_maped_rg[MAPED_RG_QOF_PM_DIP]				= ioremap(IMG_PM_DIP, 4);
	g_maped_rg[MAPED_RG_QOF_PM_DIP_CINE]		= ioremap(IMG_PM_DIP_CINE, 4);
	g_maped_rg[MAPED_RG_QOF_PM_TRAW]			= ioremap(IMG_PM_TRAW, 4);
	g_maped_rg[MAPED_RG_QOF_PM_WPE_EIS]			= ioremap(IMG_PM_WPE_EIS, 4);
	g_maped_rg[MAPED_RG_QOF_PM_WPE_TNR]			= ioremap(IMG_PM_WPE_TNR, 4);
	g_maped_rg[MAPED_RG_QOF_PM_WPE_LITE]		= ioremap(IMG_PM_WPE_LITE, 4);
	g_maped_rg[MAPED_RG_QOF_PM_MAE]				= ioremap(IMG_PM_MAE, 4);

	g_maped_rg[MAPED_RG_DIP_DUMMY_REG]			= ioremap(IMG_DIP_DUMMY_REG, 4);
	g_maped_rg[MAPED_RG_DIP_CINE_DUMMY_REG]		= ioremap(IMG_DIP_CINE_DUMMY_REG, 4);
	g_maped_rg[MAPED_RG_TRAW_DUMMY_REG]			= ioremap(IMG_TRAW_DUMMY_REG, 4);
	g_maped_rg[MAPED_RG_WPE_EIS_TNR_DUMMY_REG]	= ioremap(IMG_WPE_EIS_TNR_DUMMY_REG, 4);
	g_maped_rg[MAPED_RG_WPE_LITE_DUMMY_REG]		= ioremap(IMG_WPE_LITE_DUMMY_REG, 4);
	g_maped_rg[MAPED_RG_MAE_DUMMY_REG]			= ioremap(IMG_MAE_DUMMY_REG, 4);

	for (rg_idx = MAPED_RG_LIST_START; rg_idx < MAPED_RG_LIST_NUM; rg_idx++) {
		if (!g_maped_rg[rg_idx]) {
			QOF_LOGI("qof %s Unable to ioremap %d registers !\n",
				__func__, rg_idx);
		}
	}
#ifndef CONFIG_FPGA_EARLY_PORTING
	/* smi cb register */
	if (IS_MOD_SUPPORT_QOF((int)ISP66_PWR_DIP))
		mtk_smi_dbg_register_pwr_ctrl_cb(&smi_isp_dip_pwr_cb);
	if (IS_MOD_SUPPORT_QOF((int)ISP66_PWR_TRAW))
		mtk_smi_dbg_register_pwr_ctrl_cb(&smi_isp_traw_pwr_cb);
	if (IS_MOD_SUPPORT_QOF((int)ISP66_PWR_WPE_1_EIS_TNR))
		mtk_smi_dbg_register_pwr_ctrl_cb(&smi_isp_wpe1_eis_tnr_pwr_cb);
	if (IS_MOD_SUPPORT_QOF((int)ISP66_PWR_WPE_2_LITE))
		mtk_smi_dbg_register_pwr_ctrl_cb(&smi_isp_wpe2_lite_pwr_cb);
	if (IS_MOD_SUPPORT_QOF((int)ISP66_PWR_MAE))
		mtk_smi_dbg_register_pwr_ctrl_cb(&smi_isp_mae_pwr_cb);
#endif
	QOF_LOGI("-\n");
}

void mtk_imgsys_cmdq_qof_release(struct mtk_imgsys_dev *imgsys_dev, struct cmdq_client *imgsys_clt)
{
	/* release resource */
	int idx = 0;
	int rg_idx = 0;
	u32 thd_idx = 0;

	if (!imgsys_clt) {
		cmdq_err("cl is NULL");
		dump_stack();
		return;
	}
	QOF_LOGI("release resource +\n");

	/* pwr thread */
	for (thd_idx = IMGSYS_NOR_THD; thd_idx < IMGSYS_NOR_THD + IMGSYS_PWR_THD; thd_idx++) {
		idx = thd_idx - IMGSYS_NOR_THD;
		if (idx >= QOF_TOTAL_THREAD || idx < 0) {
			QOF_LOGE("idx is wrong %d\n", idx);
			continue;
		}
	}

	/* iounmap */
	for (rg_idx = MAPED_RG_LIST_START; rg_idx < MAPED_RG_LIST_NUM; rg_idx++) {
		if (g_maped_rg[rg_idx])
			iounmap(g_maped_rg[rg_idx]);
	}

	if (imgsys_dev->work_buf_va != NULL)
		cmdq_mbox_buf_free(imgsys_clt, imgsys_dev->work_buf_va, imgsys_dev->work_buf_pa);

	QOF_LOGI("release resource -\n");
}


static void qof_engine_on_setting(const u32 mod)
{
	void __iomem *io_addr;
	u32 tmp;
	u32 chk_val = 0;
	u32 chk_mask = 0;

	/* DIP_CINE setting*/
	if (mod == ISP66_PWR_DIP) {
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[ISP66_PWR_DIP][QOF_REG_IMG_OPT_MTC_ACT].addr);
		write_mask(io_addr,
			qof_reg_table[mod][QOF_REG_IMG_OPT_MTC_ACT].val,
			qof_reg_table[mod][QOF_REG_IMG_OPT_MTC_ACT].mask);

		if (readl_poll_timeout_atomic
			(io_addr, tmp, (tmp & BIT(12)) == BIT(12), POLL_DELAY_US, TIMEOUT_1000US) < 0)
			QOF_LOGE("QOF_REG_IMG_OPT_MTC_ACT vote fail 0x%08x\n", readl(io_addr));
	}

	io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_HW_CLR_EN].addr);
		write_mask(io_addr,
			qof_reg_table[mod][QOF_REG_IMG_HW_CLR_EN].val,
			qof_reg_table[mod][QOF_REG_IMG_HW_CLR_EN].mask);

	io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_HW_SET_EN].addr);
		write_mask(io_addr,
			qof_reg_table[mod][QOF_REG_IMG_HW_SET_EN].val,
			qof_reg_table[mod][QOF_REG_IMG_HW_SET_EN].mask);

	if (mod == ISP66_PWR_DIP) {
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_HW_CLR_EN_DIP_CINE].addr);
		write_mask(io_addr,
			qof_reg_table[mod][QOF_REG_IMG_HW_CLR_EN_DIP_CINE].val,
			qof_reg_table[mod][QOF_REG_IMG_HW_CLR_EN_DIP_CINE].mask);

		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_HW_SET_EN_DIP_CINE].addr);
		write_mask(io_addr,
			qof_reg_table[mod][QOF_REG_IMG_HW_SET_EN_DIP_CINE].val,
			qof_reg_table[mod][QOF_REG_IMG_HW_SET_EN_DIP_CINE].mask);
	}

	io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_POWER_CTRL_MODE_EN].addr);
	write_mask(io_addr,
		qof_reg_table[mod][QOF_REG_IMG_POWER_CTRL_MODE_EN].val,
		qof_reg_table[mod][QOF_REG_IMG_POWER_CTRL_MODE_EN].mask);


	io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_GCE_RESTORE_EN].addr);
	write_mask(io_addr,
		qof_reg_table[mod][QOF_REG_IMG_GCE_RESTORE_EN].val,
		qof_reg_table[mod][QOF_REG_IMG_GCE_RESTORE_EN].mask);

	QOF_WRITE_VAL(qof_reg_table[mod][QOF_REG_IMG_ITC_SRC_SEL], 0x0);
	QOF_WRITE_VAL(qof_reg_table[mod][QOF_REG_IMG_RTC_EN], 0x0);

	if (mod == ISP66_PWR_DIP) {
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_HWCCF_SW_VOTE_ON].addr);
		write_mask(io_addr,
					qof_reg_table[mod][QOF_REG_IMG_HWCCF_SW_VOTE_ON_SUB_DIP_CINE].val |
					qof_reg_table[mod][QOF_REG_IMG_HWCCF_SW_VOTE_ON].val,
					qof_reg_table[mod][QOF_REG_IMG_HWCCF_SW_VOTE_ON_SUB_DIP_CINE].mask |
					qof_reg_table[mod][QOF_REG_IMG_HWCCF_SW_VOTE_ON].mask
		);

		chk_mask = qof_reg_table[mod][QOF_REG_IMG_OPT_MTC_ACT_HW_DIP].mask |
					qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_MTCMOS].mask |
					qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_REQ].mask |
					qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_ACK].mask;

		chk_val |= qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_MTCMOS].val |
					qof_reg_table[mod][QOF_REG_IMG_OPT_MTC_ACT_HW_DIP].val;

	} else {
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_HWCCF_SW_VOTE_ON].addr);
		write_mask(io_addr,
					qof_reg_table[mod][QOF_REG_IMG_HWCCF_SW_VOTE_ON].val,
					qof_reg_table[mod][QOF_REG_IMG_HWCCF_SW_VOTE_ON].mask);
	}

	chk_mask |= qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_MTCMOS].mask |
				qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_REQ].mask |
				qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_ACK].mask;

	chk_val |= qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_MTCMOS].val;

	//polling status
	io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_MTCMOS].addr);
	if (readl_poll_timeout_atomic
		(io_addr, tmp, (tmp & chk_mask) == chk_val, POLL_DELAY_US, TIMEOUT_1000US) < 0)
		QOF_LOGE("[%d] HWCCF SW vote fail 0x%08x\n", mod, readl(io_addr));

	/* UNLINK HWCCF */
	hwccf_unlink(mod);

	/* rtff initial */
	rtff_init(mod);


	/* Add voter */
	if (mod == ISP66_PWR_DIP) {
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_APMCU_SET].addr);
		write_mask(io_addr,
			qof_reg_table[mod][QOF_REG_IMG_APMCU_SET].val |
			qof_reg_table[mod][QOF_REG_IMG_APMCU_SET_DIP_CINE].val,
			qof_reg_table[mod][QOF_REG_IMG_APMCU_SET].mask |
			qof_reg_table[mod][QOF_REG_IMG_APMCU_SET_DIP_CINE].mask);
	} else {
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_APMCU_SET].addr);
		write_mask(io_addr,
			qof_reg_table[mod][QOF_REG_IMG_APMCU_SET].val,
			qof_reg_table[mod][QOF_REG_IMG_APMCU_SET].mask);
	}

	/* qof engine enable */
	io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_QOF_ENG_EN].addr);
	write_mask(io_addr,
		qof_reg_table[mod][QOF_REG_IMG_QOF_ENG_EN].val,
		qof_reg_table[mod][QOF_REG_IMG_QOF_ENG_EN].mask);
}

static void qof_set_engine_on(const u32 mod)
{
	void __iomem *io_addr;
	int tmp;

	if(IS_MOD_SUPPORT_QOF(mod) == false)
		return;

	qof_engine_on_setting(mod);

	io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_QOF_STATE_DBG].addr);
	if (readl_poll_timeout_atomic
		(io_addr, tmp, (tmp & BIT(1)) == BIT(1), POLL_DELAY_US, TIMEOUT_1000US) < 0) {
		QOF_LOGE("mod[%d] waiting for qof state pwr on timeout, disable support\n",mod);
		mtk_imgsys_cmdq_qof_dump(0, false);
		g_qof_ver &= (~BIT(mod));
		return;
	}

	if (mod == QOF_SUPPORT_DIP) {
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_APMCU_CLR].addr);
		write_mask(io_addr,
			qof_reg_table[mod][QOF_REG_IMG_APMCU_CLR].val |
			qof_reg_table[mod][QOF_REG_IMG_APMCU_CLR_DIP_CINE].val,
			qof_reg_table[mod][QOF_REG_IMG_APMCU_CLR].mask |
			qof_reg_table[mod][QOF_REG_IMG_APMCU_CLR_DIP_CINE].mask);
	} else {
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_APMCU_CLR].addr);
		write_mask(io_addr,
			qof_reg_table[mod][QOF_REG_IMG_APMCU_CLR].val,
			qof_reg_table[mod][QOF_REG_IMG_APMCU_CLR].mask);
	}

	io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_QOF_STATE_DBG].addr);
	if (readl_poll_timeout_atomic
		(io_addr, tmp, (tmp & BIT(4)) == BIT(4), POLL_DELAY_US, TIMEOUT_1000US) < 0) {
		QOF_LOGI("Warning: mod[%d] waiting qof state pwr off timeout, qof may be voted by smi\n",mod);
		mtk_imgsys_cmdq_qof_dump(0, true);
	}
}

static void qof_engine_off_setting(const u32 mod)
{
	void __iomem *io_addr;
	int tmp = 0;
	u32 chk_val = 0;
	u32 chk_mask = 0;

	// Set engine enable = 0
	io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_QOF_ENG_EN].addr);
	write_mask(io_addr,
		0,
		qof_reg_table[mod][QOF_REG_IMG_QOF_ENG_EN].mask);

	io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_QOF_STATE_DBG].addr);
	if (readl_poll_timeout_atomic
		(io_addr, tmp, (tmp & BIT(0)) == BIT(0), POLL_DELAY_US, TIMEOUT_1000US) < 0) {
		QOF_LOGE("waiting for engine disable timeout  0x%08x\n", readl(io_addr));
		mtk_imgsys_cmdq_qof_dump(0, false);
	}

	if (mod == QOF_SUPPORT_DIP) {
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_APMCU_CLR].addr);
		write_mask(io_addr,
			qof_reg_table[mod][QOF_REG_IMG_APMCU_CLR].val |
			qof_reg_table[mod][QOF_REG_IMG_APMCU_CLR_DIP_CINE].val,
			qof_reg_table[mod][QOF_REG_IMG_APMCU_CLR].mask |
			qof_reg_table[mod][QOF_REG_IMG_APMCU_CLR_DIP_CINE].mask);
	} else {
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_APMCU_CLR].addr);
		write_mask(io_addr,
			qof_reg_table[mod][QOF_REG_IMG_APMCU_CLR].val,
			qof_reg_table[mod][QOF_REG_IMG_APMCU_CLR].mask);
	}

	hwccf_link(mod);

	/* QOF_REG_IMG_HWCCF_SW_VOTE_OFF, handover HWCCF*/
	io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_HWCCF_SW_VOTE_OFF].addr);
	write_mask(io_addr,
		qof_reg_table[mod][QOF_REG_IMG_HWCCF_SW_VOTE_OFF].val,
		qof_reg_table[mod][QOF_REG_IMG_HWCCF_SW_VOTE_OFF].mask);

	if (mod == QOF_SUPPORT_DIP) {
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_QOF_HWCCF_SW_CTL_DBF].addr);
		write_mask(io_addr,
					qof_reg_table[mod][QOF_REG_IMG_QOF_HWCCF_SW_CTL_DBF].val,
					qof_reg_table[mod][QOF_REG_IMG_QOF_HWCCF_SW_CTL_DBF].mask);

		if (readl_poll_timeout_atomic
			(io_addr, tmp, (tmp & BIT(0)) == BIT(0), POLL_DELAY_US, TIMEOUT_1000US) < 0)
			QOF_LOGE("DIP_CINE SW vote 1 fail 0x%08x\n", readl(io_addr));

		write_mask(io_addr,
					0,
					qof_reg_table[mod][QOF_REG_IMG_QOF_HWCCF_SW_CTL_DBF].mask);

		if (readl_poll_timeout_atomic
			(io_addr, tmp, (tmp & BIT(0)) == 0, POLL_DELAY_US, TIMEOUT_1000US) < 0)
			QOF_LOGE("DIP_CINE SW vote 0 fail 0x%08x\n", readl(io_addr));

		chk_mask |= qof_reg_table[mod][QOF_REG_IMG_OPT_MTC_ACT_HW_DIP].mask |
				qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_MTCMOS].mask |
				qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_REQ].mask |
				qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_ACK].mask;

		chk_val |= qof_reg_table[mod][QOF_REG_IMG_OPT_MTC_ACT_HW_DIP].val;
	}

	chk_mask |= qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_MTCMOS].mask |
				qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_REQ].mask |
				qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_ACK].mask;

	//polling status
	io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_MTCMOS].addr);
	if (readl_poll_timeout_atomic
		(io_addr, tmp, (tmp & chk_mask) == chk_val, POLL_DELAY_US, TIMEOUT_1000US) < 0)
		QOF_LOGE("[%d] HWCCF SW vote fail 0x%08x\n", mod, readl(io_addr));

	// disable rtff
	rtff_uninit(mod);
}

static void qof_locked_set_engine_off(const u32 mod)
{
	void __iomem *io_addr;
	u32 chk_val = 0;
	u32 chk_mask = 0;
	int tmp;

	if (IS_MOD_SUPPORT_QOF(mod) == false)
		return;

	if (mod == QOF_SUPPORT_DIP) {
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_APMCU_SET].addr);
		write_mask(io_addr,
			qof_reg_table[mod][QOF_REG_IMG_APMCU_SET].val |
			qof_reg_table[mod][QOF_REG_IMG_APMCU_SET_DIP_CINE].val,
			qof_reg_table[mod][QOF_REG_IMG_APMCU_SET].mask |
			qof_reg_table[mod][QOF_REG_IMG_APMCU_SET_DIP_CINE].mask);
	} else {
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_APMCU_SET].addr);
		write_mask(io_addr,
			qof_reg_table[mod][QOF_REG_IMG_APMCU_SET].val,
			qof_reg_table[mod][QOF_REG_IMG_APMCU_SET].mask);
	}

	//error-handling for dip already on
	if (mod == QOF_SUPPORT_DIP) {
		chk_val = qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_MTCMOS].val;
		chk_mask = qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_MTCMOS].mask |
			qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_REQ].mask |
			qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_ACK].mask;

		io_addr =  QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_MTCMOS].addr);
		if (readl_poll_timeout_atomic
			(io_addr, tmp, (tmp & chk_mask) == chk_val, POLL_DELAY_US, TIMEOUT_100000US) < 0) {
			QOF_LOGE("fatal error: DIP_CINE waiting for qof state pwr on timeout\n");
		}
	}

	io_addr =  QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_QOF_STATE_DBG].addr);
	if (readl_poll_timeout_atomic
		(io_addr, tmp, (tmp & BIT(1)) == BIT(1), POLL_DELAY_US, TIMEOUT_100000US) < 0) {
		QOF_LOGE("fatal error: mod[%d] waiting for qof state pwr on timeout, disable support\n", mod);
		mtk_imgsys_cmdq_qof_dump(0, false);
		g_qof_ver &= (~BIT(mod));
	}
	qof_engine_off_setting(mod);

}

static void disable_dip_cine(u32 mod)
{
	void __iomem *io_addr;
	u32 tmp;
	if (mod == ISP66_PWR_DIP) {
		/* OPT_MTC_ACT CLR */
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[ISP66_PWR_DIP][QOF_REG_IMG_OPT_MTC_ACT].addr);
		write_mask(io_addr,
			0,
			qof_reg_table[mod][QOF_REG_IMG_OPT_MTC_ACT].mask);

		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[ISP66_PWR_DIP][QOF_REG_IMG_OPT_MTC_ACT].addr);
		if (readl_poll_timeout_atomic
			(io_addr, tmp, (tmp & BIT(12)) == 0, POLL_DELAY_US, TIMEOUT_1000US) < 0)
			QOF_LOGE("QOF_REG_IMG_OPT_MTC_ACT clr fail 0x%08x\n", readl(io_addr));
	}
}

static void enable_dip_cine(u32 mod)
{
	void __iomem *io_addr;
	u32 tmp;

	if (mod == ISP66_PWR_DIP) {
		/* OPT_MTC_ACT SET */
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[ISP66_PWR_DIP][QOF_REG_IMG_OPT_MTC_ACT].addr);
		write_mask(io_addr,
			qof_reg_table[mod][QOF_REG_IMG_OPT_MTC_ACT].val,
			qof_reg_table[mod][QOF_REG_IMG_OPT_MTC_ACT].mask);

		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[ISP66_PWR_DIP][QOF_REG_IMG_OPT_MTC_ACT].addr);
		if (readl_poll_timeout_atomic
			(io_addr, tmp, (tmp & BIT(12)) == BIT(12), POLL_DELAY_US, TIMEOUT_1000US) < 0)
			QOF_LOGE("QOF_REG_IMG_OPT_MTC_ACT set fail 0x%08x\n", readl(io_addr));
	}
}

static void qof_locked_stream_off_sync(void)
{
	u32 qof_module = QOF_SUPPORT_START;

	QOF_LOGI("qof stream off+\n");
	for (; qof_module < QOF_TOTAL_MODULE; qof_module++) {
		if (qof_module == QOF_SUPPORT_DIP)
			enable_dip_cine(qof_module);
		qof_locked_set_engine_off(qof_module);
	}
	mtk_imgsys_cmdq_qof_dump(0, false);
	QOF_LOGI("qof stream off-\n");
}

static void backup_cg_value(void)
{
	enum IMG_CG_TYPE mod;
	u32 cg_idx_offset = MAPED_RG_IMG_CG_DIP_BOK_CG;

	for (mod = IMG_CG_DIP_BOK_CG_TYPE; mod < IMG_CG_END; mod++)
		g_imgsys_cg_value[mod] = (readl(g_maped_rg[mod + cg_idx_offset]));
}

void mtk_imgsys_cmdq_qof_stream_on(struct mtk_imgsys_dev *imgsys_dev)
{
	u32 mod = 0;
	unsigned long flag;

	QOF_LOGI("qof stream on+\n");

	write_mask(g_maped_rg[MAPED_RG_DIP_DUMMY_REG], 0x0, 0xffffffff);

	backup_cg_value();

	qof_start_all_gce_loop(imgsys_dev);

	spin_lock_irqsave(&qof_lock, flag);

	for (mod = QOF_SUPPORT_START; mod < QOF_TOTAL_MODULE; mod++) {
		if (IS_MOD_SUPPORT_QOF(mod)) {
			qof_set_engine_on(mod);
			disable_dip_cine(mod);
		} else
			QOF_LOGI("module[%u] not support QOF, ver[%u]", mod, g_qof_ver);
	}

	imgsys_voter_cnt_locked++;

	(**((unsigned int **)g_qof_work_buf_va)) = 0;

	spin_unlock_irqrestore(&qof_lock, flag);

	mtk_imgsys_cmdq_qof_dump(0, true);

	imgsys_qof_set_dbg_thread(true);

	QOF_LOGI("stream on-. success. imgsys_voter_cnt_locked=%u", imgsys_voter_cnt_locked);
}

void mtk_imgsys_cmdq_get_non_qof_module(u32 *non_qof_modules)
{
	if (non_qof_modules == NULL) {
		QOF_LOGE("ver[%u], param is null!\n", g_qof_ver);
		return;
	}

	*non_qof_modules = 0;
	if ((g_qof_ver & BIT(QOF_SUPPORT_DIP)) == BIT(QOF_SUPPORT_DIP))
		*non_qof_modules |= BIT(IMGSYS_MOD_DIP);
	if ((g_qof_ver & BIT(QOF_SUPPORT_TRAW)) == BIT(QOF_SUPPORT_TRAW))
		*non_qof_modules |= BIT(IMGSYS_MOD_TRAW);
	if ((g_qof_ver & BIT(QOF_SUPPORT_MAE)) == BIT(QOF_SUPPORT_MAE))
		*non_qof_modules |= BIT(IMGSYS_MOD_MAE);
	if (((g_qof_ver & BIT(QOF_SUPPORT_WPE_EIS_TNR)) == BIT(QOF_SUPPORT_WPE_EIS_TNR)) &&
		((g_qof_ver & BIT(QOF_SUPPORT_WPE_LITE)) == BIT(QOF_SUPPORT_WPE_LITE))) {
		*non_qof_modules |=
			(
				BIT(IMGSYS_MOD_PQDIP) |
				BIT(IMGSYS_MOD_WPE) |
				BIT(IMGSYS_MOD_ME)
			);
	}
	*non_qof_modules = ~*non_qof_modules;
}

void mtk_imgsys_cmdq_qof_stream_off(struct mtk_imgsys_dev *imgsys_dev)
{
	unsigned long flag;

	imgsys_qof_set_dbg_thread(false);

	spin_lock_irqsave(&qof_lock, flag);

	imgsys_voter_cnt_locked--;

	qof_locked_stream_off_sync();

	spin_unlock_irqrestore(&qof_lock, flag);

	qof_stop_all_gce_loop();

	QOF_LOGI("stream off success. imgsys_voter_cnt_locked=%u\n", imgsys_voter_cnt_locked);
}


static void qof_module_vote_dip_cine_sub(struct cmdq_pkt *pkt, u32 pwr, u32 user)
{
	u32 chk_mask = 0;

	if (pkt == NULL) {
		QOF_LOGE("parameter wrong !\n");
		return;
	}

	cmdq_pkt_acquire_event(pkt, CMDQ_SW_EVENT_QOF_DIP_CINE);

	GCE_COND_DECLARE;
	struct cmdq_operand lop, rop;

	GCE_COND_ASSIGN(pkt, CMDQ_THR_SPR_IDX1, 0);

	cmdq_pkt_read(pkt, NULL, qof_reg_table[pwr][QOF_REG_IMG_EVENT_CNT_DIP_CINE_ADD].addr, CMDQ_THR_SPR_IDX2);

	lop.reg = true;
	lop.idx = CMDQ_THR_SPR_IDX2;
	rop.reg = false;
	rop.value = 1;

	GCE_IF(lop, R_CMDQ_EQUAL, rop);
	cmdq_pkt_write(pkt, NULL, (qof_reg_table[pwr][QOF_REG_IMG_EVENT_CNT_DIP_CINE_SUB].addr) /*address*/,
		qof_reg_table[pwr][QOF_REG_IMG_EVENT_CNT_DIP_CINE_SUB].val,
		qof_reg_table[pwr][QOF_REG_IMG_EVENT_CNT_DIP_CINE_SUB].mask);

	chk_mask = qof_reg_table[pwr][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_MTCMOS].mask |
		qof_reg_table[pwr][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_REQ].mask |
		qof_reg_table[pwr][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_ACK].mask;

	cmdq_pkt_poll_sleep(pkt, 0/*poll val*/,
		(qof_reg_table[pwr][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_MTCMOS].addr)/*addr*/, chk_mask /*mask*/);
	GCE_ELSE;
	cmdq_pkt_write(pkt, NULL, (qof_reg_table[pwr][QOF_REG_IMG_EVENT_CNT_DIP_CINE_SUB].addr) /*address*/,
		qof_reg_table[pwr][QOF_REG_IMG_EVENT_CNT_DIP_CINE_SUB].val,
		qof_reg_table[pwr][QOF_REG_IMG_EVENT_CNT_DIP_CINE_SUB].mask);
	GCE_FI;

	cmdq_pkt_clear_event(pkt, CMDQ_SW_EVENT_QOF_DIP_CINE);
}

static void qof_module_vote_dip_cine_add(struct cmdq_pkt *pkt, u32 pwr, u32 user)
{
	u32 chk_val = 0;
	u32 chk_mask = 0;

	if (pkt == NULL) {
		QOF_LOGE("parameter wrong !\n");
		return;
	}

	/* Enter critical section */
	cmdq_pkt_acquire_event(pkt, CMDQ_SW_EVENT_QOF_DIP_CINE);

	cmdq_pkt_write(pkt, NULL, (qof_reg_table[pwr][QOF_REG_IMG_EVENT_CNT_DIP_CINE_ADD].addr) /*address*/,
		qof_reg_table[pwr][QOF_REG_IMG_EVENT_CNT_DIP_CINE_ADD].val,
		qof_reg_table[pwr][QOF_REG_IMG_EVENT_CNT_DIP_CINE_ADD].mask);

	chk_val = qof_reg_table[pwr][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_MTCMOS].val;
	chk_mask = qof_reg_table[pwr][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_MTCMOS].mask |
		qof_reg_table[pwr][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_REQ].mask |
		qof_reg_table[pwr][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_ACK].mask;

	cmdq_pkt_poll_sleep(pkt, chk_val,
		qof_reg_table[pwr][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_MTCMOS].addr,
		chk_mask);

	/* End of critical section */
	cmdq_pkt_clear_event(pkt, CMDQ_SW_EVENT_QOF_DIP_CINE);
}

static void qof_module_vote_add(struct cmdq_pkt *pkt, u32 pwr, u32 user)
{
	struct qof_events *qof_event;

	qof_event = &qof_events_isp66[pwr];
	if (pkt == NULL) {
		QOF_LOGE("parameter wrong !\n");
		return;
	}

	/* Enter critical section */
	cmdq_pkt_acquire_event(pkt, qof_event->sw_event_lock);

	cmdq_pkt_write(pkt, NULL, (qof_reg_table[pwr][QOF_REG_IMG_EVENT_CNT_ADD].addr) /*address*/,
		qof_reg_table[pwr][QOF_REG_IMG_EVENT_CNT_ADD].val,
		qof_reg_table[pwr][QOF_REG_IMG_EVENT_CNT_ADD].mask);

	cmdq_pkt_poll_sleep(pkt, BIT(1)/*poll val*/,
		(qof_reg_table[pwr][QOF_REG_IMG_QOF_STATE_DBG].addr)/*addr*/, BIT(1) /*mask*/);

	/* End of critical section */
	cmdq_pkt_clear_event(pkt, qof_event->sw_event_lock);
}

static void qof_module_vote_sub(struct cmdq_pkt *pkt, u32 pwr, u32 user)
{
	struct qof_events *qof_event;

	if(IS_MOD_SUPPORT_QOF(pwr) == false)
		return;

	if (pkt == NULL) {
		QOF_LOGE("parameter wrong !\n");
		return;
	}
	qof_event = &qof_events_isp66[pwr];

	/* Enter critical section */
	cmdq_pkt_acquire_event(pkt, qof_event->sw_event_lock);

	cmdq_pkt_write(pkt, NULL, (qof_reg_table[pwr][QOF_REG_IMG_EVENT_CNT_SUB].addr),
		qof_reg_table[pwr][QOF_REG_IMG_EVENT_CNT_SUB].val,
		qof_reg_table[pwr][QOF_REG_IMG_EVENT_CNT_SUB].mask);

	cmdq_pkt_poll_sleep(pkt, 0,
		(qof_reg_table[pwr][QOF_REG_IMG_QOF_STATE_DBG].addr), BIT(3));

	/* End of critical section */
	cmdq_pkt_clear_event(pkt, qof_event->sw_event_lock);
}

void mtk_imgsys_cmdq_qof_add(struct cmdq_pkt *pkt, bool *qof_need_sub, u32 hw_comb,
		struct img_swfrm_info *user_info, unsigned int mode, bool *need_cine, bool sec,
		bool vote_by_event)
{
	u32 pwr = 0;
	u32 priv_data_idx = 0;

	if(g_qof_debug_level == QOF_DEBUG_MODE_PERFRAME_DUMP)
		mtk_imgsys_cmdq_qof_dump(0, false);

	for (pwr = QOF_SUPPORT_START; pwr < QOF_TOTAL_MODULE; pwr++) {
		if ((IS_MOD_SUPPORT_QOF(pwr)) &&
			(hw_comb & pwr_group[pwr])) {
			if(vote_by_event == true) {
				qof_module_vote_add(pkt, pwr, QOF_USER_GCE);
			} else {
				if (qof_need_sub[pwr] == false) {
					qof_module_vote_add(pkt, pwr, QOF_USER_GCE);
					qof_need_sub[pwr] = true;
				}
			}
			// for sec scenario, enable dip cine without chk_pwr
			if (*need_cine == false && pwr == QOF_SUPPORT_DIP && sec == true) {
				qof_module_vote_dip_cine_add(pkt, pwr, QOF_USER_GCE);
				*need_cine = true;
			}
			if (*need_cine == false && pwr == QOF_SUPPORT_DIP) {
				if (g_imgsys_dev->modules[IMGSYS_MOD_DIP].chk_pwr != NULL) {
					priv_data_idx = imgsys_get_priv_data_idx_of_hw(user_info, IMGSYS_HW_DIP);
					if (likely(priv_data_idx < IMGSYS_DL_HW_MAX))
						*need_cine =
							g_imgsys_dev->modules[IMGSYS_MOD_DIP]
								.chk_pwr(g_imgsys_dev,
										user_info,
										&user_info->priv[priv_data_idx],
										mode);
					if (*need_cine == true)
						qof_module_vote_dip_cine_add(pkt, pwr, QOF_USER_GCE);
				} else {
					QOF_LOGI("dip cine check pwr null\n");
				}
			}
		}
	}

}

void mtk_imgsys_cmdq_qof_sub(struct cmdq_pkt *pkt, bool *qof_need_sub, u32 hw_comb,
		struct img_swfrm_info *user_info, unsigned int mode, bool *need_cine,
		bool vote_by_event)
{
	u32 pwr = 0;

	if(g_qof_debug_level == QOF_DEBUG_MODE_PERFRAME_DUMP)
		mtk_imgsys_cmdq_qof_dump(0, false);

	for (pwr = QOF_SUPPORT_START; pwr < QOF_TOTAL_MODULE; pwr++) {
		if (vote_by_event == true) {
			if ((IS_MOD_SUPPORT_QOF(pwr)) &&
				(hw_comb & pwr_group[pwr])) {
				if (pwr == QOF_SUPPORT_DIP && *need_cine == true) {
					qof_module_vote_dip_cine_sub(pkt, pwr, QOF_USER_GCE);
					*need_cine = false;
				}
				qof_module_vote_sub(pkt, pwr, QOF_USER_GCE);
			}
		} else {
			if (qof_need_sub[pwr] == true) {
				if (pwr == QOF_SUPPORT_DIP && *need_cine == true) {
					qof_module_vote_dip_cine_sub(pkt, pwr, QOF_USER_GCE);
					*need_cine = false;
				}
				qof_module_vote_sub(pkt, pwr, QOF_USER_GCE);
				qof_need_sub[pwr] = false;
			}
		}
	}

}

void mtk_imgsys_cmdq_qof_dump(uint32_t hwcomb, bool need_dump_cg)
{
	int mod = 0;

	if (g_qof_ver == MTK_IMGSYS_QOF_FUNCTION_OFF)
		return;

	QOF_LOGI("Common info ver[%u], hwcomb[0x%x], need_dump_cg[%u]", g_qof_ver, hwcomb, need_dump_cg);
	if ((readl(g_maped_rg[MAPED_RG_IMG_CG_IMGSYS_MAIN]) & (BIT(30)|BIT(31)))
		!= (BIT(30)|BIT(31))) {
		QOF_LOGI("isp_vcore is off. sta=0x%x",
			readl(g_maped_rg[MAPED_RG_IMG_CG_IMGSYS_MAIN]));
		return;
	}
	for (mod = ISP66_PWR_START; mod < ISP66_PWR_NUM; mod++)
		mtk_imgsys_qof_print_hw_info(mod);

	mtk_qof_print_mtcmos_status();

	mtk_qof_print_pm_status();

	mtk_qof_print_rtff_status();

	mtk_qof_print_debug_dummy_status();

	if (need_dump_cg)
		mtk_qof_print_cg_status();
}


int mtk_qof_WPE_EIS_retry_vote_on(void)
{
	int ret = -1;
	u32 tmp;
	void __iomem *io_addr;

	if (is_qof_engine_enabled(ISP66_PWR_WPE_1_EIS_TNR)) {
		QOF_WRITE_VAL(qof_reg_table[ISP66_PWR_WPE_1_EIS_TNR][QOF_REG_IMG_SCP_SET], 0x1);
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[ISP66_PWR_WPE_1_EIS_TNR][QOF_REG_IMG_QOF_STATE_DBG].addr);
		if (readl_poll_timeout_atomic
			(io_addr, tmp, (tmp & BIT(1)) == BIT(1), POLL_DELAY_US, TIMEOUT_1000US) < 0 ||
			qof_check_module_cg_status(ISP66_PWR_WPE_1_EIS_TNR) == false) {
			QOF_LOGE("Error: WPE_EIS waiting qof pwr on timeout");
			mtk_imgsys_cmdq_qof_dump(0, false);
		} else
			ret = 0;
	} else
		QOF_LOGE("QOF engine not ready");
	return ret;
}


int mtk_qof_WPE_EIS_retry_vote_off(void)
{
	int ret = -1;
	u32 tmp;
	void __iomem *io_addr;

	if (is_qof_engine_enabled(ISP66_PWR_WPE_1_EIS_TNR)) {
		QOF_WRITE_VAL(qof_reg_table[ISP66_PWR_WPE_1_EIS_TNR][QOF_REG_IMG_SCP_CLR], 0x1);
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[ISP66_PWR_WPE_1_EIS_TNR][QOF_REG_IMG_QOF_STATE_DBG].addr);
		if (readl_poll_timeout_atomic
			(io_addr, tmp, (tmp & BIT(3)) == 0, POLL_DELAY_US, TIMEOUT_1000US) < 0) {
			QOF_LOGE("Error: WPE_EIS waiting qof pwr off proc timeout");
			mtk_imgsys_cmdq_qof_dump(0, false);
		} else
			ret = 0;
	} else
		QOF_LOGE("QOF engine not ready");
	return ret;
}


int mtk_qof_mae_off_for_cvfs_vote_on(void)
{
	int ret = -1;
	u32 tmp;
	void __iomem *io_addr;

	QOF_LOGI("QOF MAE OFF FOR CVFS");
	if (is_qof_engine_enabled(ISP66_PWR_MAE)) {
		QOF_WRITE_VAL(qof_reg_table[ISP66_PWR_MAE][QOF_REG_IMG_SCP_SET], 0x1);
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[ISP66_PWR_MAE][QOF_REG_IMG_QOF_STATE_DBG].addr);
		if (readl_poll_timeout_atomic
			(io_addr, tmp, (tmp & BIT(1)) == BIT(1), POLL_DELAY_US, TIMEOUT_1000US) < 0 ||
			qof_check_module_cg_status(ISP66_PWR_MAE) == false) {
			QOF_LOGE("Error: MAE waiting qof pwr on timeout");
			mtk_imgsys_cmdq_qof_dump(0, false);
		} else
			ret = 0;
	} else
		QOF_LOGE("QOF engine not ready");

	return ret;
}
EXPORT_SYMBOL(mtk_qof_mae_off_for_cvfs_vote_on);

int mtk_qof_mae_on_for_cvfs_vote_off(void)
{
	int ret = -1;
	u32 tmp;
	void __iomem *io_addr;

	QOF_LOGI("QOF MAE ON FOR CVFS");
	if (is_qof_engine_enabled(ISP66_PWR_MAE)) {
		QOF_WRITE_VAL(qof_reg_table[ISP66_PWR_MAE][QOF_REG_IMG_SCP_CLR], 0x1);
		io_addr = QOF_GET_REMAP_ADDR(qof_reg_table[ISP66_PWR_MAE][QOF_REG_IMG_QOF_STATE_DBG].addr);
		if (readl_poll_timeout_atomic
			(io_addr, tmp, (tmp & BIT(3)) == 0, POLL_DELAY_US, TIMEOUT_1000US) < 0) {
			QOF_LOGE("Error: MAE waiting qof pwr off proc timeout");
			mtk_imgsys_cmdq_qof_dump(0, false);
		} else
			ret = 0;
	} else
		QOF_LOGE("QOF engine not ready");

	return ret;
}
EXPORT_SYMBOL(mtk_qof_mae_on_for_cvfs_vote_off);

static void imgsys_qof_dbg_print_trace(int mod)
{
	u32 value;
	char buf[128];
	int ret;

	ret = snprintf(buf, sizeof(buf),
		"qof_mod_%d",
		mod);
	if (ret < 0 || mod < 0 || mod >= ISP66_PWR_NUM) {
		pr_err("snprintf failed\n");
		return;
	}
	value = readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_POWER_STATE].addr));
	if ((value & BIT(1)) == BIT(1))
		value = 1;
	else
		value = 0;
	switch(mod) {
	case ISP66_PWR_DIP:
		ftrace_imgsys_qof_DIP("%s=%u",
			buf,
			(u32) (value & (0xff)));
		memset(buf, 0, sizeof(buf));
		value = readl(QOF_GET_REMAP_ADDR(qof_reg_table[mod][QOF_REG_IMG_PWR_HWCCF_DIP_CINE_MTCMOS].addr));
		value = (value & BIT(6)) ? 1 : 0;
		ret = snprintf(buf, sizeof(buf),
			"qof_mod_5");
		if (ret < 0) {
			pr_err("snprintf failed\n");
			return;
		}
		ftrace_imgsys_qof_DIP_CINE("%s=%u",
			buf,
			(u32) (value & (0xff)));
		break;
	case ISP66_PWR_TRAW:
		ftrace_imgsys_qof_TRAW("%s=%u",
			buf,
			(u32) (value & (0xff)));
		break;
	case ISP66_PWR_WPE_1_EIS_TNR:
		ftrace_imgsys_qof_EIS("%s=%u",
			buf,
			(u32) (value & (0xff)));
		break;
	case ISP66_PWR_WPE_2_LITE:
		ftrace_imgsys_qof_LITE("%s=%u",
			buf,
			(u32) (value & (0xff)));
		break;
	case ISP66_PWR_MAE:
		ftrace_imgsys_qof_TNR("%s=%u",
			buf,
			(u32) (value & (0xff)));
		break;
	}
}

static int imgsys_qof_dbg_thread(void *data)
{
	// loop to trace qof

	while (!kthread_should_stop()) {
		imgsys_qof_dbg_print_trace(ISP66_PWR_DIP);
		imgsys_qof_dbg_print_trace(ISP66_PWR_TRAW);
		imgsys_qof_dbg_print_trace(ISP66_PWR_WPE_1_EIS_TNR);
		imgsys_qof_dbg_print_trace(ISP66_PWR_WPE_2_LITE);
		imgsys_qof_dbg_print_trace(ISP66_PWR_MAE);
		usleep_range(g_ftrace_time, g_ftrace_time + 5);
	}
	return 0;
}

static void imgsys_qof_set_dbg_thread(bool enable)
{
	static struct task_struct *kthr;
	static bool dbg_en;

	if (imgsys_ftrace_qof_thread_en && enable && !dbg_en) {
		QOF_LOGI("thread START\n");
		kthr = kthread_run(imgsys_qof_dbg_thread,
				NULL, "imgsys-qof-dbg");
		if (IS_ERR(kthr))
			pr_info("[%s] create kthread imgsys-qof-dbg failed\n", __func__);
		else
			dbg_en = true;
	} else if (dbg_en) {
		kthread_stop(kthr);
		dbg_en = false;
	}
}

static int parse_values(const char *val, unsigned int *level, unsigned int *ver,
		unsigned int *time, unsigned int *pwr_by_event)
{
	char *token;
	char *buffer;
	char *orig_buffer;
	int ret = 0;
	unsigned int *values[4] = {level, ver, time, pwr_by_event};
	int i = 0;

	buffer = kstrdup(val, GFP_KERNEL);
	if (!buffer)
		return -ENOMEM;

	orig_buffer = buffer;

	for (i = 0; i < 4; i++) {
		token = strsep(&buffer, " ");
		if (token) {
			ret = kstrtou32(token, 0, values[i]);
			if (ret)
				goto out;
		} else {
			ret = -EINVAL;
			goto out;
		}
	}

out:
	kfree(orig_buffer);
	return ret;
}

static int mtk_imgsys_qof_ctrl(const char *val, const struct kernel_param *kp)
{
	int ret;

	ret = parse_values(val, &g_qof_debug_level, &g_qof_ver, &g_ftrace_time, &imgsys_cmdq_qof_pwr_by_event_en);
	QOF_LOGI("g_qof_debug_level[%u], force ver:g_qof_ver[%u], g_ftrace_time[%u], pwr_by_event[%d]\n",
		g_qof_debug_level,
		g_qof_ver,
		g_ftrace_time,
		imgsys_cmdq_qof_pwr_by_event_en);
	if (ret != 0) {
		QOF_LOGE("parse_values ret is wrong %d\n", ret);
		return 0;
	}
	if (g_qof_debug_level == QOF_DEBUG_MODE_IMMEDIATE_DUMP)
		mtk_imgsys_cmdq_qof_dump(0, false);
	else if (g_qof_debug_level == QOF_DEBUG_MODE_IMMEDIATE_CG_DUMP)
		mtk_imgsys_cmdq_qof_dump(0, true);

	return 0;
}

static const struct kernel_param_ops qof_ctrl_ops = {
	.set = mtk_imgsys_qof_ctrl,
};

module_param_cb(imgsys_qof_ctrl, &qof_ctrl_ops, NULL, 0644);
MODULE_PARM_DESC(imgsys_qof_ctrl, "imgsys_qof_ctrl");
