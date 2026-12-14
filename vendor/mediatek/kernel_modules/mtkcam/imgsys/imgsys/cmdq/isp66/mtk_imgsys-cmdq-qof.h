/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2023 MediaTek Inc.
 *
 * Author: Yuan-Jung Kuo <yuan-jung.kuo@mediatek.com>
 *          Nick.wen <nick.wen@mediatek.com>
 *
 */

#include "mtk_imgsys-dev.h"
#include "mtk_imgsys-cmdq.h"

/**
 * @brief Record every mtcmos status
 *		such as number of users who are
 *		using this mtcmos power.
 */
struct qof_reg_data {
	unsigned int ofset;
	unsigned int val;
};


struct qof_events {
	u16 sw_event_lock;
	u16 hw_event_restore;
};

/**
 * @brief Record every mtcmos status
 *		such as number of users who are
 *		using this mtcmos power.
 */
struct imgsys_cg_data {
	u32 clr_ofs;
	u32 sta_ofs;
};

struct imgsys_mtcmos_data {
	u32 pwr_id;
	void (*qof_restore_done)(struct cmdq_pkt *pkt, u32 pwr_id);
};

extern unsigned int imgsys_cmdq_qof_pwr_by_event_en;
static u32 cnt = 1;
void mtk_imgsys_cmdq_qof_init(struct mtk_imgsys_dev *imgsys_dev, struct cmdq_client *imgsys_clt);
void mtk_imgsys_cmdq_qof_release(struct mtk_imgsys_dev *imgsys_dev, struct cmdq_client *imgsys_clt);
void mtk_imgsys_cmdq_get_non_qof_module(u32 *non_qof_modules);
void mtk_imgsys_cmdq_qof_stream_on(struct mtk_imgsys_dev *imgsys_dev);
void mtk_imgsys_cmdq_qof_stream_off(struct mtk_imgsys_dev *imgsys_dev);
int mtk_qof_WPE_EIS_retry_vote_on(void);
int mtk_qof_WPE_EIS_retry_vote_off(void);
int mtk_qof_mae_off_for_cvfs_vote_on(void);
int mtk_qof_mae_on_for_cvfs_vote_off(void);

void mtk_imgsys_cmdq_qof_add(struct cmdq_pkt *pkt, bool *qof_need_sub, u32 hw_comb,
		struct img_swfrm_info *user_info, unsigned int mode, bool *need_cine, bool sec, bool vote_by_event);

void mtk_imgsys_cmdq_qof_sub(struct cmdq_pkt *pkt, bool *qof_need_sub, u32 hw_comb,
		struct img_swfrm_info *user_info, unsigned int mode, bool *need_cine, bool vote_by_event);

void mtk_imgsys_cmdq_qof_dump(uint32_t hwcomb, bool need_dump_cg);
int smi_isp_dip_get_if_in_use(void *data);
int smi_isp_dip_put(void *data);
int smi_isp_traw_get_if_in_use(void *data);
int smi_isp_traw_put(void *data);
int smi_isp_wpe1_eis_tnr_get_if_in_use(void *data);
int smi_isp_wpe1_eis_tnr_put(void *data);
int smi_isp_wpe2_lite_get_if_in_use(void *data);
int smi_isp_wpe2_lite_put(void *data);
int smi_isp_mae_get_if_in_use(void *data);
int smi_isp_mae_put(void *data);
u32 transfer_comb(u32 event);

void mtk_imgsys_handle_qof_sub_by_event(struct cmdq_pkt *pkt, u32 event_id,
		bool *qof_need_sub, struct img_swfrm_info *user_info,
		unsigned int mode, bool *need_cine);

void mtk_imgsys_handle_qof_add_by_event(struct cmdq_pkt *pkt, u32 event_id,
		bool *qof_need_sub, struct img_swfrm_info *user_info,
		unsigned int mode, bool *need_cine, bool sec);
