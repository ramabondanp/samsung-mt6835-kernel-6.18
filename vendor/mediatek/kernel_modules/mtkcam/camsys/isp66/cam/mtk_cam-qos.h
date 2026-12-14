/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#ifndef __MTK_CAM_QOS_H
#define __MTK_CAM_QOS_H

struct mtk_raw_device;
void mtk_cam_qos_ddren_setting(struct mtk_raw_device *raw, int frm_time_us, int is_srt);

#endif /*__MTK_CAM_QOS_H */
