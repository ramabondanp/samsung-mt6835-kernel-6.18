/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#ifndef __MTK_DISP_ADL_H__
#define __MTK_DISP_ADL_H__

#include <linux/platform_device.h>

#include "mtk_drm_gem.h"

#define ADL_MAX_CLIENTS 5

struct mtk_task_queue;
struct mtk_task_item;
struct mtk_cmdq_cb_data;
struct mtk_drm_crtc;

/* TQ */
enum ADL_CLIENT_STATUS {
	CLIENT_INVALID,
	CLIENT_CONNECT,
	CLIENT_DISCONNECT,
};

struct mtk_disp_adl_idata {
	struct mtk_disp_adl_client *client;
	struct mtk_drm_gem_obj *gem;
};

struct mtk_disp_adl_client {
	unsigned int pq_adl;
	struct drm_device *drm_dev;
	struct mtk_ddp_comp *client_comp;
	uint32_t client_id;
	uint32_t size;
	enum ADL_CLIENT_STATUS status;
	void (*before_top)(struct cmdq_pkt *handle, struct mtk_ddp_comp *client_comp);
	void (*after_btm)(struct cmdq_pkt *handle, struct mtk_ddp_comp *client_comp);
	struct mtk_task_item *cur_item;
	struct mtk_task_queue *tq;
};

struct mtk_drm_gem_obj *
disp_adl_create_buffer(struct drm_device *dev, size_t size);
void disp_adl_free_buffer(struct drm_gem_object *gem);
void *disp_adl_create_item_data(void *data);
void disp_adl_destroy_item_data(void *data);
int disp_adl_client_connect(struct platform_device *adl_pdev,
	struct mtk_disp_adl_client *client);
int disp_adl_client_disconnect(struct platform_device *adl_pdev, struct mtk_disp_adl_client *client);
int disp_adl_client_create_connect(struct platform_device *adl_pdev,
	struct mtk_disp_adl_client *client);
struct mtk_task_item *disp_adl_get_src(struct mtk_disp_adl_client *client);
void disp_adl_put_src(struct mtk_disp_adl_client *client, struct mtk_task_item *item);
int disp_adl_enqueue(struct mtk_disp_adl_client *client, struct mtk_task_item *item);
struct mtk_task_item *disp_adl_dequeue(struct mtk_disp_adl_client *client);

void disp_adl_timing_chg(struct cmdq_pkt *handle, struct mtk_drm_crtc *mtk_crtc);
void disp_adl_atomic_top(struct cmdq_pkt *handle, struct mtk_drm_crtc *mtk_crtc, struct mtk_retrig *retrig);
void disp_adl_atomic_btm(struct cmdq_pkt *handle, struct mtk_drm_crtc *mtk_crtc, struct mtk_retrig *retrig);
void disp_adl_atomic_cb(struct mtk_cmdq_cb_data *cb_data);
void disp_adl_clients_config(struct mtk_drm_crtc *mtk_crtc);
void disp_adl_dump(struct mtk_ddp_comp *comp);
void disp_adl_debug(struct drm_crtc *crtc, const char *opt);
u16 disp_adl_crc_calculate(void *start_addr, size_t len_bytes);
#endif

