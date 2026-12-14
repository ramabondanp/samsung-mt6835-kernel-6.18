/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#ifndef __MTK_DISP_AUL_H__
#define __MTK_DISP_AUL_H__

#include <linux/platform_device.h>

#include "mtk_drm_gem.h"

#define AUL_MAX_CLIENTS 3

enum AUL_CLIENT_STATUS {
	AUL_CLIENT_INVALID,
	AUL_CLIENT_CONNECT,
	AUL_CLIENT_DISCONNECT,
};

struct mtk_task_queue;
struct mtk_task_item;
struct mtk_cmdq_cb_data;
struct mtk_drm_crtc;

/* TQ */
struct mtk_disp_aul_idata {
	struct mtk_disp_aul_client *client;
	struct mtk_drm_gem_obj *gem[2];
	struct cmdq_pkt_buffer cmdq_buf;
	unsigned int pres_fence_idx;
	uint32_t channels;
	void *client_priv;
};

struct mtk_disp_aul_client {
	struct drm_device *drm_dev;
	struct mtk_ddp_comp *client_comp;
	uint32_t client_id;
	uint32_t size; // for gem alloc
	uint32_t size_cmdq; // for cmdq alloc
	uint32_t size_priv; // for priv_data alloc (per-frame snapshot)
	uint32_t (*need_trig)(struct mtk_ddp_comp *client);
	void (*top_after_aul_done)(struct cmdq_pkt *handle, struct mtk_disp_aul_idata *idata);
	void (*done_cb)(struct mtk_disp_aul_idata *idata);
	enum AUL_CLIENT_STATUS status;
	struct mtk_task_queue *tq;
};

struct mtk_drm_gem_obj *
disp_aul_create_buffer(struct drm_device *dev, size_t size);
void disp_aul_free_buffer(struct drm_gem_object *gem);
void *disp_aul_create_item_data(void *data);
void disp_aul_destroy_item_data(void *data);
int disp_aul_client_connect(struct platform_device *aul_pdev,
	struct mtk_disp_aul_client *client);
int disp_aul_client_disconnect(struct platform_device *aul_pdev, struct mtk_disp_aul_client *client);
int disp_aul_client_create_connect(struct platform_device *aul_pdev,
	struct mtk_disp_aul_client *client);
struct mtk_task_item *disp_aul_get_src(struct mtk_disp_aul_client *client);
void disp_aul_put_src(struct mtk_task_item *item);
int disp_aul_enqueue(struct mtk_disp_aul_client *client, struct mtk_task_item *item);
struct mtk_task_item *disp_aul_dequeue(struct mtk_disp_aul_client *client);

void disp_aul_timing_chg(struct cmdq_pkt *handle, struct mtk_drm_crtc *mtk_crtc);
void disp_aul_atomic_top(struct cmdq_pkt *handle, struct mtk_drm_crtc *mtk_crtc, struct mtk_retrig *retrig);
void disp_aul_dump(struct mtk_ddp_comp *comp);
void disp_aul_debug(struct drm_crtc *crtc, const char *opt);
#endif

