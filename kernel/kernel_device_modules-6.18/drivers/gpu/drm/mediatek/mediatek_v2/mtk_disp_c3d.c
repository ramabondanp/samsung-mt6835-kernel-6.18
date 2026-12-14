// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#include <linux/of_platform.h>
#include <linux/vmalloc.h>
#define THIS_FILE_PHASE_OUT_MTKFB
#define __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#include "mtk_log.h"
#undef __INCLUDE_MTK_LOG_H_FROM_C_FILE__

#include "mtk_disp_c3d.h"

#include "mtk_disp_pq_helper.h"
#include "mtk_debug.h"

#include "mtk_task_queue.h"
#include "mtk_disp_adl.h"

/* field definition */
/* ----------------------------------------------- */
#define C3D_EN                             (0x000)
#define C3D_CFG                            (0x004)
#define C3D_INTEN                          (0x00C)
#define C3D_INTSTA                         (0x010)
#define C3D_SIZE                           (0x024)
#define C3D_SHADOW_CTL                     (0x030)
#define C3D_C1D_000_001                    (0x034)
#define C3D_C1D_002_003                    (0x038)
#define C3D_C1D_004_005                    (0x03C)
#define C3D_C1D_006_007                    (0x040)
#define C3D_C1D_008_009                    (0x044)
#define C3D_C1D_010_011                    (0x048)
#define C3D_C1D_012_013                    (0x04C)
#define C3D_C1D_014_015                    (0x050)
#define C3D_C1D_016_017                    (0x054)
#define C3D_C1D_018_019                    (0x058)
#define C3D_C1D_020_021                    (0x05C)
#define C3D_C1D_022_023                    (0x060)
#define C3D_C1D_024_025                    (0x064)
#define C3D_C1D_026_027                    (0x068)
#define C3D_C1D_028_029                    (0x06C)
#define C3D_C1D_030_031                    (0x070)
#define C3D_SRAM_CFG                       (0x074)
#define C3D_SRAM_STATUS                    (0x078)
#define C3D_SRAM_RW_IF_0                   (0x07C)
#define C3D_SRAM_RW_IF_1                   (0x080)
#define C3D_SRAM_RW_IF_2                   (0x084)
#define C3D_SRAM_RW_IF_3                   (0x088)
#define C3D_SRAM_PINGPONG                  (0x08C)
#define C3D_R2Y_09                         (0x0C0)
#define C3D_Y2R_09                         (0x0E8)
#define C3D_RIDX_00_01                     (0x0F0)
#define C3D_RIDX_02_03                     (0x0F4)
#define C3D_RIDX_04_05                     (0x0F8)
#define C3D_RIDX_06_07                     (0x0FC)
#define C3D_RIDX_08_09                     (0x100)
#define C3D_RIDX_10_11                     (0x104)
#define C3D_RIDX_12_13                     (0x108)
#define C3D_RIDX_14_15                     (0x10C)
#define C3D_RIDX_16                        (0x110)
#define C3D_GIDX_00_01                     (0x114)
#define C3D_GIDX_02_03                     (0x118)
#define C3D_GIDX_04_05                     (0x11C)
#define C3D_GIDX_06_07                     (0x120)
#define C3D_GIDX_08_09                     (0x124)
#define C3D_GIDX_10_11                     (0x128)
#define C3D_GIDX_12_13                     (0x12C)
#define C3D_GIDX_14_15                     (0x130)
#define C3D_GIDX_16                        (0x134)
#define C3D_BIDX_00_01                     (0x138)
#define C3D_BIDX_02_03                     (0x13C)
#define C3D_BIDX_04_05                     (0x140)
#define C3D_BIDX_06_07                     (0x144)
#define C3D_BIDX_08_09                     (0x148)
#define C3D_BIDX_10_11                     (0x14C)
#define C3D_BIDX_12_13                     (0x150)
#define C3D_BIDX_14_15                     (0x154)
#define C3D_BIDX_16                        (0x158)
#define C3D_SRAM_RW_IF_4                   (0x15C)
#define C3D_SRAM_RW_IF_5                   (0x160)
#define C3D_SRAM_CFG2                      (0x164)
#define C3D_ADL_00                         (0x180)
	#define C3D_ADL_EN			BIT(0)
	#define C3D_ADL_ACT_BLK_HK_BYP		BIT(1)
/* ----------------------------------------------- */

#define C3D_RELAY_MODE		BIT(0)
#define C3D_ENGINE_EN		BIT(1)
#define HF_FC3D_CK_FORCE_ON	BIT(10)

#define C3D_U32_PTR(x) ((unsigned int *)(unsigned long)(x))

#define C3D_REG_3(v0, off0, v1, off1, v2, off2) \
	(((v2) << (off2)) |  ((v1) << (off1)) | ((v0) << (off0)))
#define C3D_REG_2(v0, off0, v1, off1) \
	(((v1) << (off1)) | ((v0) << (off0)))

static bool debug_flow_log;
#define C3DFLOW_LOG(fmt, arg...) do { \
	DDPEXT_C3D("[FLOW]%s:" fmt, __func__, ##arg); \
	if (debug_flow_log) \
		pr_notice("[FLOW]%s:" fmt, __func__, ##arg); \
	} while (0)

static bool debug_api_log;
#define C3DAPI_LOG(fmt, arg...) do { \
	DDPEXT_C3D("[API]%s:" fmt, __func__, ##arg); \
	if (debug_api_log) \
		pr_notice("[API]%s:" fmt, __func__, ##arg); \
	} while (0)

inline struct mtk_disp_c3d *comp_to_c3d(struct mtk_ddp_comp *comp)
{
	return container_of(comp, struct mtk_disp_c3d, ddp_comp);
}

static int disp_c3d_create_gce_pkt(struct mtk_ddp_comp *comp, struct cmdq_pkt **pkt)
{
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;

	if (!mtk_crtc) {
		PQPR_ERR("%s:%d, invalid crtc\n",
				__func__, __LINE__);
		return -1;
	}

	if (*pkt != NULL)
		return 0;

	if (mtk_crtc->gce_obj.client[CLIENT_PQ])
		mtk_crtc_pkt_create(pkt, &mtk_crtc->base, mtk_crtc->gce_obj.client[CLIENT_PQ]);
	else
		mtk_crtc_pkt_create(pkt, &mtk_crtc->base, mtk_crtc->gce_obj.client[CLIENT_CFG]);

	if (*pkt == NULL)
		PQPR_ERR("%s:%d NULL cmdq handle\n", __func__, __LINE__);

	return 0;
}

static int disp_c3d_acquire_clock(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);

	C3DAPI_LOG("ref: %d+\n", atomic_read(&c3d_data->c3d_clock_ref));

	mutex_lock(&c3d_data->primary_data->clk_lock);
	if (atomic_read(&c3d_data->c3d_clock_ref) == 0) {
		C3DFLOW_LOG("top clock is off\n");
		mutex_unlock(&c3d_data->primary_data->clk_lock);
		return -1;
	}
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_c3d *c3d1_data = comp_to_c3d(c3d_data->companion);

		if (atomic_read(&c3d1_data->c3d_clock_ref) == 0) {
			C3DFLOW_LOG("top clock is off\n");
			mutex_unlock(&c3d_data->primary_data->clk_lock);
			return -1;
		}
		atomic_inc(&c3d1_data->c3d_clock_ref);
	}
	atomic_inc(&c3d_data->c3d_clock_ref);
	mutex_unlock(&c3d_data->primary_data->clk_lock);
	C3DAPI_LOG("ref: %d-\n", atomic_read(&c3d_data->c3d_clock_ref));
	return 0;
}

static int disp_c3d_release_clock(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);

	C3DAPI_LOG("ref: %d+\n", atomic_read(&c3d_data->c3d_clock_ref));

	mutex_lock(&c3d_data->primary_data->clk_lock);
	if (atomic_read(&c3d_data->c3d_clock_ref) == 0) {
		C3DFLOW_LOG("top clock is off\n");
		mutex_unlock(&c3d_data->primary_data->clk_lock);
		return -1;
	}
	if (comp->mtk_crtc->is_dual_pipe) {
		struct mtk_disp_c3d *c3d1_data = comp_to_c3d(c3d_data->companion);

		if (atomic_read(&c3d1_data->c3d_clock_ref) == 0) {
			C3DFLOW_LOG("top clock is off\n");
			mutex_unlock(&c3d_data->primary_data->clk_lock);
			return -1;
		}
		atomic_dec(&c3d1_data->c3d_clock_ref);
	}
	atomic_dec(&c3d_data->c3d_clock_ref);
	mutex_unlock(&c3d_data->primary_data->clk_lock);
	C3DAPI_LOG("ref: %d-\n", atomic_read(&c3d_data->c3d_clock_ref));
	return 0;
}

static inline bool disp_c3d_reg_poll(struct mtk_ddp_comp *comp,
	unsigned long addr, unsigned int value, unsigned int mask)
{
	bool return_value = false;
	unsigned int reg_value = 0;
	unsigned int polling_time = 0;

	do {
		reg_value = readl(comp->regs + addr);

		if ((reg_value & mask) == value) {
			return_value = true;
			break;
		}

		udelay(10);
		polling_time += 10;
	} while (polling_time < 1000);

	return return_value;
}

static void disp_c3d_adl_before_top(struct cmdq_pkt *handle, struct mtk_ddp_comp *client_comp)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(client_comp);
	struct mtk_drm_private *priv = client_comp->mtk_crtc->base.dev->dev_private;

	if (priv->data->mmsys_id == MMSYS_MT6995) {
		cmdq_pkt_write(handle, NULL, client_comp->regs_pa + C3D_CFG,
					HF_FC3D_CK_FORCE_ON, HF_FC3D_CK_FORCE_ON);
		if (client_comp->mtk_crtc->is_dual_pipe && c3d_data->companion)
			cmdq_pkt_write(handle, NULL,
					c3d_data->companion->regs_pa + C3D_CFG,
					HF_FC3D_CK_FORCE_ON, HF_FC3D_CK_FORCE_ON);
	}
}

static void disp_c3d_adl_after_btm(struct cmdq_pkt *handle, struct mtk_ddp_comp *client_comp)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(client_comp);
	struct mtk_drm_private *priv = client_comp->mtk_crtc->base.dev->dev_private;

	if (priv->data->mmsys_id == MMSYS_MT6995) {
		cmdq_pkt_write(handle, NULL, client_comp->regs_pa + C3D_CFG,
					0, HF_FC3D_CK_FORCE_ON);
		if (client_comp->mtk_crtc->is_dual_pipe && c3d_data->companion)
			cmdq_pkt_write(handle, NULL,
					c3d_data->companion->regs_pa + C3D_CFG,
					0, HF_FC3D_CK_FORCE_ON);
	}
}

static void disp_c3d_get_property(struct mtk_ddp_comp *comp, struct device_node *node)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	int ret;
	int bin_num = c3d_data->data->def_bin_num;
	int lut_bit = 10;
	unsigned int auto_flip = 0, pq_adl = 0, adl_id = 0;
	struct device_node *adl_dev_node;
	struct platform_device *adl_pdev;

	DDPMSG("%s, def_bin_num:%d\n", __func__, bin_num);

	ret = of_property_read_u32(node, "bin-num", &bin_num);
	if (ret)
		PQPR_ERR("%s, read dts failed use driver data :%d\n", __func__,  bin_num);

	ret = of_property_read_u32(node, "lut-bit", &lut_bit);
	if (ret)
		PQPR_ERR("%s, read dts failed, use default bit: %d\n", __func__, lut_bit);

	if ((bin_num != 17) && (bin_num != 9))
		PQPR_ERR("%s, read dts bin_num wrong :%d\n", __func__, bin_num);

	ret = of_property_read_u32(node, "auto-flip", &auto_flip);
	if (ret)
		PQPR_ERR("%s: use default auto_flip setting: %d\n", __func__, auto_flip);

	/* adl */
	adl_dev_node = of_parse_phandle(
		node, "adl-dev", 0);
	if (adl_dev_node) {
		pr_notice("found adl-dev node for %s\n", mtk_dump_comp_str(comp));
		adl_pdev = of_find_device_by_node(adl_dev_node);
		if (adl_pdev)
			pr_notice("found adl-dev device for %s %p\n", mtk_dump_comp_str(comp), adl_pdev);
		of_node_put(adl_dev_node);

		ret = of_property_read_u32(node, "pq-adl", &pq_adl);
		if (ret)
			PQPR_ERR("%s: use default pq_adl setting: %d\n", __func__, pq_adl);
		ret = of_property_read_u32(node, "adl-id", &adl_id);
		if (ret)
			PQPR_ERR("%s: use default adl_id setting: %d\n", __func__, adl_id);
		c3d_data->primary_data->adl_client.pq_adl = pq_adl;
		c3d_data->adl_pdev = adl_pdev;
		c3d_data->primary_data->adl_client.client_comp = comp;
		c3d_data->primary_data->adl_client.client_id = adl_id;
		c3d_data->primary_data->adl_client.size = bin_num * bin_num * bin_num * (lut_bit == 10 ? 4 : 8);
		c3d_data->primary_data->adl_client.before_top = disp_c3d_adl_before_top;
		c3d_data->primary_data->adl_client.after_btm = disp_c3d_adl_after_btm;
		DDPMSG("%s pq_adl %u, client_id %u, size %u\n", __func__,
			pq_adl, adl_id, c3d_data->primary_data->adl_client.size);
	}

	c3d_data->bin_num = bin_num;
	c3d_data->sram_start_addr = c3d_data->data->def_sram_start_addr;
	c3d_data->sram_end_addr = c3d_data->sram_start_addr + (bin_num * bin_num * bin_num - 1) * 4;
	c3d_data->c3dlut_size = bin_num * bin_num * bin_num * 3;
	c3d_data->lut_bit = lut_bit;
	c3d_data->auto_flip = auto_flip;

	DDPMSG("%s(%s), binnum: %d, datasize: %d, lut_bit: %d, auto_flip: %d\n", __func__,
		mtk_dump_comp_str(comp), bin_num, c3d_data->c3dlut_size, c3d_data->lut_bit, c3d_data->auto_flip);
}

static inline bool disp_c3d_write_sram_direct(struct mtk_ddp_comp *comp,
	unsigned int addr, unsigned int value)
{
	bool return_value = false;

	do {
		writel(addr, comp->regs + C3D_SRAM_RW_IF_0);
		writel(value, comp->regs + C3D_SRAM_RW_IF_1);

		return_value = true;
	} while (0);

	return return_value;
}

static inline bool disp_c3d_read_sram_direct(struct mtk_ddp_comp *comp,
	unsigned int addr, unsigned int *value)
{
	bool return_value = false;

	do {
		writel(addr, comp->regs + C3D_SRAM_RW_IF_2);

		if (disp_c3d_reg_poll(comp, C3D_SRAM_STATUS,
				(0x1 << 17), (0x1 << 17)) != true)
			break;

		*value = readl(comp->regs + C3D_SRAM_RW_IF_3);

		return_value = true;
	} while (0);

	return return_value;
}

static bool disp_c3d_check_sram(struct mtk_ddp_comp *comp,
	 bool check_sram)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	struct mtk_disp_c3d_primary *primary_data = c3d_data->primary_data;
	unsigned int read_value = 0;
	int sram_apb = 0, sram_int = 0;
	char comp_name[64] = {0};

	mtk_ddp_comp_get_name(comp, comp_name, sizeof(comp_name));
	if (check_sram) {
		read_value = readl(comp->regs + C3D_SRAM_CFG);
		sram_apb = (read_value >> 5) & 0x1;
		sram_int = (read_value >> 6) & 0x1;
		C3DFLOW_LOG("[SRAM] hist_apb(%d) hist_int(%d) 0x%08x in (SOF) comp:%s\n",
			sram_apb, sram_int, read_value, comp_name);
		// after suspend/resume, set FORCE_SRAM_APB = FORCE_SRAM_INT;
		// so need to config C3D_SRAM_CFG on ping-pong mode correctly.
		if (sram_apb == sram_int) {
			mtk_ddp_write_mask_cpu(comp, (sram_int << 6) | (!sram_int << 5) | (1 << 4),
						C3D_SRAM_CFG, 0x7 << 4);
			C3DFLOW_LOG("%s: C3D_SRAM_CFG(0x%08x)\n", __func__, readl(comp->regs + C3D_SRAM_CFG));
		}
		if (sram_int != atomic_read(&c3d_data->c3d_force_sram_apb)) {
			pr_notice("c3d: SRAM config %d != %d config", sram_int,
				atomic_read(&c3d_data->c3d_force_sram_apb));

			if ((comp->mtk_crtc->is_dual_pipe) && (!c3d_data->is_right_pipe)) {
				pr_notice("%s: set update_sram_ignore=true", __func__);
				primary_data->update_sram_ignore = true;

				return false;
			}
		}


		if ((comp->mtk_crtc->is_dual_pipe) && c3d_data->is_right_pipe
				&& primary_data->set_lut_flag && primary_data->update_sram_ignore) {
			primary_data->update_sram_ignore = false;
			primary_data->skip_update_sram = true;

			pr_notice("%s: set update_sram_ignore=false", __func__);

			return false;
		}
	}
	return true;
}

static void disp_c3d_write_3dlut_sram(struct mtk_ddp_comp *comp,
	 enum C3D_CMDQ_TYPE cmd_type)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	struct mtk_disp_c3d_primary *primary_data = c3d_data->primary_data;
	struct cmdq_pkt *handle = NULL;
	unsigned int *cfg;
	struct cmdq_reuse *reuse;
	unsigned int sram_offset = 0;
	unsigned int write_value = 0, write_value_r_g = 0, write_value_b = 0;

	cfg = primary_data->c3d_sram_cfg;

	if ((c3d_data->bin_num != 17) && (c3d_data->bin_num != 9))
		DDPMSG("%s: %d bin Not support!", __func__, c3d_data->bin_num);

	reuse = c3d_data->reuse_c3d[cmd_type];
	handle = primary_data->sram_pkt[cmd_type];

	if (handle == NULL) {
		PQPR_ERR("%s: handle is NULL\n", __func__);
		return;
	}

	(handle)->no_pool = true;

	// Write 3D LUT to SRAM
	if (!c3d_data->pkt_reused[cmd_type]) {
		cmdq_pkt_write_value_addr_reuse(handle, comp->regs_pa + C3D_SRAM_RW_IF_0,
			c3d_data->sram_start_addr, ~0, &reuse[0]);
		reuse[0].val = c3d_data->sram_start_addr;
		for (sram_offset = c3d_data->sram_start_addr / 4;
			sram_offset <= c3d_data->sram_end_addr / 4;
				sram_offset++) {
			if (c3d_data->lut_bit == 10) {
				write_value = cfg[sram_offset];

				// use cmdq reuse to save time
				if (c3d_data->data->disable_sram_auto_inc)
					cmdq_pkt_write_value_addr_reuse(handle, comp->regs_pa + C3D_SRAM_RW_IF_0,
						sram_offset * 4, ~0, &reuse[sram_offset * 2]);
				cmdq_pkt_write_value_addr_reuse(handle, comp->regs_pa + C3D_SRAM_RW_IF_1,
					write_value, ~0, &reuse[sram_offset * 2 + 1]);
				//reuse[sram_offset + 1].val = write_value;
			}

			if (c3d_data->lut_bit == 12) {
				write_value_b = cfg[2 * sram_offset + 1];
				write_value_r_g = cfg[2 * sram_offset];

				// Must write B before RG. Reuse buffer align mem addr B > RG
				cmdq_pkt_write_value_addr_reuse(handle, comp->regs_pa + C3D_SRAM_RW_IF_4,
					write_value_b, ~0, &reuse[sram_offset * 2 + 2]);
				cmdq_pkt_write_value_addr_reuse(handle, comp->regs_pa + C3D_SRAM_RW_IF_1,
					write_value_r_g, ~0, &reuse[sram_offset * 2 + 1]);
			}
		}
		c3d_data->pkt_reused[cmd_type] = true;
	} else {
		for (sram_offset = c3d_data->sram_start_addr / 4;
			sram_offset <= c3d_data->sram_end_addr / 4;
				sram_offset++) {
			if (c3d_data->lut_bit == 10) {
				if (c3d_data->data->disable_sram_auto_inc) {
					reuse[sram_offset * 2].val = sram_offset * 4;
					cmdq_pkt_reuse_value(handle, &reuse[sram_offset * 2]);
				}
				reuse[sram_offset * 2 + 1].val = cfg[sram_offset];
				cmdq_pkt_reuse_value(handle, &reuse[sram_offset * 2 + 1]);
			}

			if (c3d_data->lut_bit == 12) {
				reuse[sram_offset * 2 + 2].val = cfg[2 * sram_offset + 1];
				reuse[sram_offset * 2 + 1].val = cfg[2 * sram_offset];
				cmdq_pkt_reuse_value(handle, &reuse[sram_offset * 2 + 2]);
				cmdq_pkt_reuse_value(handle, &reuse[sram_offset * 2 + 1]);
			}
		}
	}
	if (cmd_type == C3D_USERSPACE)
		c3d_data->c3dlut_updated = true;
	if (cmd_type == C3D_RESUME)
		c3d_data->c3dlut_updated = false;
}

static void disp_c3d_write_3dlut_sram_v2(struct mtk_ddp_comp *comp,
	 enum C3D_CMDQ_TYPE cmd_type)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	struct mtk_disp_c3d_primary *primary_data = c3d_data->primary_data;
	struct cmdq_pkt *handle = NULL;
	unsigned int *cfg;
	struct cmdq_reuse *reuse;
	unsigned int sram_offset = 0;
	unsigned int write_value = 0, write_value_r_g = 0, write_value_b = 0;

	cfg = primary_data->c3d_sram_cfg;

	if ((c3d_data->bin_num != 17) && (c3d_data->bin_num != 9))
		DDPMSG("%s: %d bin Not support!", __func__, c3d_data->bin_num);

	reuse = c3d_data->reuse_c3d[cmd_type];
	handle = primary_data->sram_pkt[cmd_type];

	if (handle == NULL) {
		PQPR_ERR("%s: handle is NULL\n", __func__);
		return;
	}

	C3DFLOW_LOG("c3dBinNum: %d, cmd_type: %d, reuse: %d, lut_bit: %d\n",
		c3d_data->bin_num, (uint32_t)cmd_type,
		c3d_data->pkt_reused[cmd_type], c3d_data->lut_bit);

	(handle)->no_pool = true;

	// Write 3D LUT to SRAM
	if (!c3d_data->pkt_reused[cmd_type]) {
		if (cmd_type == C3D_USERSPACE)
			mtk_vidle_user_power_keep_by_gce(DISP_VIDLE_USER_PQ_CMDQ, handle, 0);
		cmdq_pkt_write_value_addr_reuse(handle, comp->regs_pa + C3D_SRAM_CFG2,
			0, ~0, &reuse[0]);
		reuse[0].val = 0;
		cmdq_pkt_write_value_addr_reuse(handle, comp->regs_pa + C3D_SRAM_RW_IF_0,
			c3d_data->sram_start_addr, ~0, &reuse[1]);
		reuse[1].val = c3d_data->sram_start_addr;
		for (sram_offset = c3d_data->sram_start_addr / 4;
			sram_offset <= c3d_data->sram_end_addr / 4;
				sram_offset++) {
			if (c3d_data->lut_bit == 10) {
				write_value = cfg[sram_offset];

				// use cmdq reuse to save time
				cmdq_pkt_write_value_addr_reuse(handle, comp->regs_pa + C3D_SRAM_RW_IF_1,
					write_value, ~0, &reuse[sram_offset + 2]);
			}

			if (c3d_data->lut_bit == 12) {
				write_value_b = cfg[2 * sram_offset + 1];
				write_value_r_g = cfg[2 * sram_offset];

				// Must write B before RG. Reuse buffer align mem addr B > RG
				cmdq_pkt_write_value_addr_reuse(handle, comp->regs_pa + C3D_SRAM_RW_IF_4,
					write_value_b, ~0, &reuse[sram_offset * 2 + 2]);
				cmdq_pkt_write_value_addr_reuse(handle, comp->regs_pa + C3D_SRAM_RW_IF_1,
					write_value_r_g, ~0, &reuse[sram_offset * 2 + 1]);
			}
		}

		if (c3d_data->lut_bit == 10) {
			cmdq_pkt_write_value_addr_reuse(handle, comp->regs_pa + C3D_SRAM_CFG2,
				1, ~0, &reuse[sram_offset + 3]);
			reuse[sram_offset + 3].val = 1;
		}
		if (c3d_data->lut_bit == 12) {
			cmdq_pkt_write_value_addr_reuse(handle, comp->regs_pa + C3D_SRAM_CFG2,
				1, ~0, &reuse[sram_offset * 2 + 4]);
			reuse[sram_offset * 2 + 4].val = 1;
		}
		c3d_data->pkt_reused[cmd_type] = true;

		if (cmd_type == C3D_USERSPACE)
			mtk_vidle_user_power_release_by_gce(DISP_VIDLE_USER_PQ_CMDQ, handle);
	} else {
		for (sram_offset = c3d_data->sram_start_addr / 4;
			sram_offset <= c3d_data->sram_end_addr / 4;
				sram_offset++) {
			if (c3d_data->lut_bit == 10) {
				reuse[sram_offset + 2].val = cfg[sram_offset];
				cmdq_pkt_reuse_value(handle, &reuse[sram_offset + 2]);
			}

			if (c3d_data->lut_bit == 12) {
				reuse[sram_offset * 2 + 2].val = cfg[2 * sram_offset + 1];
				reuse[sram_offset * 2 + 1].val = cfg[2 * sram_offset];
				cmdq_pkt_reuse_value(handle, &reuse[sram_offset * 2 + 2]);
				cmdq_pkt_reuse_value(handle, &reuse[sram_offset * 2 + 1]);
			}
		}
	}

	if (cmd_type == C3D_USERSPACE)
		c3d_data->c3dlut_updated = true;
	if (cmd_type == C3D_RESUME)
		c3d_data->c3dlut_updated = false;
}

static void disp_c3d_async_flush_done_cb(struct cmdq_cb_data data)
{
	struct mtk_cmdq_cb_data *cb_data = data.data;

	if (cb_data != NULL) {
		struct mtk_ddp_comp *comp = cb_data->comp;
		struct cmdq_pkt *cmdq_handle = cb_data->cmdq_handle;
		struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);

		atomic_dec(&c3d_data->c3d_clock_ref);
		if (comp->mtk_crtc->is_dual_pipe) {
			struct mtk_disp_c3d *c3d1_data = comp_to_c3d(c3d_data->companion);

			atomic_dec(&c3d1_data->c3d_clock_ref);
		}

		CRTC_MMP_MARK(0, c3d_frame_config,
			atomic_read(&c3d_data->c3d_clock_ref), (unsigned long)cmdq_handle);
		C3DFLOW_LOG("clk_ref: %d\n", atomic_read(&c3d_data->c3d_clock_ref));
	}
}

static bool disp_c3d_flush_3dlut_sram(struct mtk_ddp_comp *comp, enum C3D_CMDQ_TYPE cmd_type)
{
	struct mtk_drm_crtc *mtk_crtc = NULL;
	struct mtk_disp_c3d *c3d_data = NULL;
	struct mtk_disp_c3d_primary *primary_data = NULL;
	struct cmdq_pkt *cmdq_handle = NULL;
	struct drm_crtc *crtc = NULL;
	struct mtk_cmdq_cb_data *cb_data = NULL;

	C3DFLOW_LOG("(comp: %s, cmd_type: %d)\n", mtk_dump_comp_str(comp), cmd_type);

	mtk_crtc = comp->mtk_crtc;
	if (IS_ERR_OR_NULL(mtk_crtc)) {
		DDPMSG("%s: mtk_crtc is NULL\n", __func__);
		return false;
	}

	crtc = &mtk_crtc->base;
	if (IS_ERR_OR_NULL(crtc)) {
		DDPMSG("%s: crtc is NULL\n", __func__);
		return false;
	}

	c3d_data = comp_to_c3d(comp);
	primary_data = c3d_data->primary_data;
	cmdq_handle = primary_data->sram_pkt[cmd_type];
	cb_data = primary_data->cb_data;

	if (!cmdq_handle) {
		DDPMSG("%s: cmdq handle is null.\n", __func__);
		return false;
	}

	if (!cb_data) {
		DDPMSG("%s: cb_data is null.\n", __func__);
		return false;
	}

	switch (cmd_type) {
	case C3D_USERSPACE:
		if (c3d_data->auto_flip == 1) {
			CRTC_MMP_MARK(0, c3d_frame_config, (0xFF << 16) | comp->id, (unsigned long)cmdq_handle);
			cmdq_pkt_refinalize(cmdq_handle);
			atomic_inc(&c3d_data->c3d_clock_ref);
			if (comp->mtk_crtc->is_dual_pipe) {
				struct mtk_disp_c3d *c3d1_data = comp_to_c3d(c3d_data->companion);

				atomic_inc(&c3d1_data->c3d_clock_ref);
			}

			CRTC_MMP_MARK(0, c3d_frame_config, (0xFE << 16) | comp->id, (unsigned long)cmdq_handle);
			if (cmdq_pkt_flush_async(cmdq_handle,
					disp_c3d_async_flush_done_cb, (void *)cb_data) < 0) {
				PQPR_ERR("failed to flush %s\n", __func__);
				atomic_dec(&c3d_data->c3d_clock_ref);
				if (comp->mtk_crtc->is_dual_pipe) {
					struct mtk_disp_c3d *c3d1_data = comp_to_c3d(c3d_data->companion);

					atomic_dec(&c3d1_data->c3d_clock_ref);
				}
			} else
				atomic_set(&primary_data->pkt_async_flush, 1);
		} else {
			cmdq_pkt_refinalize(cmdq_handle);
			cmdq_pkt_flush(cmdq_handle);
		}
		CRTC_MMP_MARK(0, c3d_frame_config, comp->id, (unsigned long)cmdq_handle);
		break;

	case C3D_RESUME:
		bool async = mtk_drm_idlemgr_get_async_status(crtc);

		if (async == false)
			mtk_drm_clear_async_cb_list(crtc);

		cmdq_pkt_refinalize(cmdq_handle);
		if (async == false)
			cmdq_pkt_flush(cmdq_handle);
		else {
			int ret = 0;

			ret = mtk_drm_idle_async_flush_cust(crtc, comp->id,
						cmdq_handle, false, NULL);
			if (ret < 0) {
				cmdq_pkt_flush(cmdq_handle);
				DDPMSG("%s, failed of async flush, %d\n", __func__, ret);
			}
		}
		CRTC_MMP_MARK(0, c3d_frame_config, comp->id, (unsigned long)cmdq_handle);
		break;
	default:
		break;
	}

	return true;
}

void disp_c3d_flip_3dlut_sram(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
	const char *caller);
void disp_c3d_flip_3dlut_sram(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
	const char *caller)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	u32 sram_apb = 0, sram_int = 0, sram_cfg;
	unsigned int read_value = 0;

	read_value = readl(comp->regs + C3D_SRAM_CFG);
	sram_apb = (read_value >> 5) & 0x1;
	sram_int = (read_value >> 6) & 0x1;

	if (sram_apb == sram_int) {
		pr_notice("%s: sram_apb = sram_int = %d, skip flip!\n", __func__, sram_int);
		return;
	}

	if (atomic_cmpxchg(&c3d_data->c3d_force_sram_apb, 0, 1) == 0) {
		sram_apb = 0;
		sram_int = 1;
	} else if (atomic_cmpxchg(&c3d_data->c3d_force_sram_apb, 1, 0) == 1) {
		sram_apb = 1;
		sram_int = 0;
	} else {
		DDPINFO("[SRAM] Error when get hist_apb in %s", caller);
	}
	sram_cfg = (sram_int << 6) | (sram_apb << 5) | (1 << 4);
	C3DFLOW_LOG("[SRAM] hist_apb(%d) hist_int(%d) 0x%08x in %s",
		sram_apb, sram_int, sram_cfg, caller);
	cmdq_pkt_write(handle, comp->cmdq_base,
		comp->regs_pa + C3D_SRAM_CFG, sram_cfg, (0x7 << 4));
}

static int disp_c3d_set_3dlut(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, const unsigned int *lut3d_ptr)
{
	int i, j;
	int copysize = 0;
	struct mtk_disp_c3d *c3d = NULL;
	struct mtk_disp_c3d_primary *primary_data = NULL;
	struct mtk_ddp_comp *comp_c3d1 = NULL;
	struct mtk_drm_crtc *mtk_crtc = NULL;
	int pm_ret = 0, clock_ret = -1;
	bool ret;

	if (IS_ERR_OR_NULL(comp)) {
		PQPR_ERR("%s: comp is NULL\n", __func__);
		return -1;
	}

	c3d = comp_to_c3d(comp);
	primary_data = c3d->primary_data;
	comp_c3d1 = c3d->companion;
	mtk_crtc = comp->mtk_crtc;

	if (IS_ERR_OR_NULL(mtk_crtc)) {
		PQPR_ERR("%s: mtk_crtc is NULL\n", __func__);
		return -1;
	}

	if ((c3d->bin_num != 9) && (c3d->bin_num != 17)) {
		PQPR_ERR("%s, c3d bin num: %d not support\n", __func__, c3d->bin_num);
		return -1;
	}

	copysize = c3d->c3dlut_size * sizeof(unsigned int);
	C3DFLOW_LOG("c3dBinNum: %d, copysize:%d\n", c3d->bin_num, copysize);

	if (copy_from_user(&primary_data->c3d_reg,
		lut3d_ptr, copysize) == 0) {
		mutex_lock(&primary_data->data_lock);
		if (c3d->lut_bit == 10) {
			for (i = 0; i < c3d->c3dlut_size; i += 3) {
				primary_data->c3d_sram_cfg[i / 3] =
					primary_data->c3d_reg.lut3d_reg[i] |
					(primary_data->c3d_reg.lut3d_reg[i+1] << 10) |
					(primary_data->c3d_reg.lut3d_reg[i+2] << 20);
			}
		}

		if (c3d->lut_bit == 12) {
			for (i = 0, j = 0; i < c3d->c3dlut_size; i += 3, j += 2) {
				primary_data->c3d_sram_cfg[j] =
					primary_data->c3d_reg.lut3d_reg[i] |
					(primary_data->c3d_reg.lut3d_reg[i+1] << 16);
				primary_data->c3d_sram_cfg[j+1] =
					primary_data->c3d_reg.lut3d_reg[i+2];
			}
		}
	} else {
		PQPR_ERR("%s, c3d copyfrom use fail %d\n", __func__, c3d->bin_num);
		return -1;
	}

	disp_c3d_write_3dlut_sram(comp, C3D_USERSPACE);
	if (mtk_crtc->is_dual_pipe && comp_c3d1)
		disp_c3d_write_3dlut_sram(comp_c3d1, C3D_USERSPACE);

	mutex_unlock(&primary_data->data_lock);

	DDP_MUTEX_LOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);
	if (!(mtk_crtc->enabled)) {
		DDPMSG("%s:%d, slepted\n", __func__, __LINE__);
		DDP_MUTEX_UNLOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);
		return 0;
	}
	mtk_drm_idlemgr_kick(__func__, &mtk_crtc->base, 0);
	DDP_MUTEX_UNLOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);

	// 2. lock for protect crtc & power
	clock_ret = disp_c3d_acquire_clock(comp);
	if (clock_ret == 0) {
		pm_ret = mtk_vidle_pq_power_get(__func__);
		if (pm_ret) {
			PQPR_ERR("%s pq_power_get failed %d, skip\n", __func__, pm_ret);
			disp_c3d_release_clock(comp);
			return -1;
		}

		ret = disp_c3d_check_sram(comp, true);
		if (mtk_crtc->is_dual_pipe && comp_c3d1)
			ret &= disp_c3d_check_sram(comp_c3d1, true);
		if(!ret) {
			if (!pm_ret)
				mtk_vidle_pq_power_put(__func__);
			disp_c3d_release_clock(comp);
			return -1;
		}

		disp_c3d_flush_3dlut_sram(comp, C3D_USERSPACE);
		primary_data->set_lut_flag = false;
		if (primary_data->skip_update_sram) {
			PQPR_ERR("%s, skip_update_sram %d return\n", __func__,
					primary_data->skip_update_sram);
			if (!pm_ret)
				mtk_vidle_pq_power_put(__func__);
			disp_c3d_release_clock(comp);
			return -EFAULT;
		}

		disp_c3d_flip_3dlut_sram(comp, handle, __func__);
		if (mtk_crtc->is_dual_pipe && comp_c3d1)
			disp_c3d_flip_3dlut_sram(comp_c3d1, handle, __func__);

		if (!pm_ret)
			mtk_vidle_pq_power_put(__func__);
		disp_c3d_release_clock(comp);
	}
	return 1;
}

static int disp_c3d_set_3dlut_v2(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, const unsigned int *lut3d_ptr)
{
	int i, j;
	int copysize = 0;
	struct mtk_disp_c3d *c3d = NULL;
	struct mtk_disp_c3d_primary *primary_data = NULL;
	struct mtk_ddp_comp *comp_c3d1 = NULL;
	struct mtk_drm_crtc *mtk_crtc = NULL;
	struct cmdq_pkt *pq_handle = NULL;
	int pm_ret = 0, clk_ret = -1;

	if (IS_ERR_OR_NULL(comp)) {
		PQPR_ERR("%s: comp is NULL\n", __func__);
		return -1;
	}

	c3d = comp_to_c3d(comp);
	primary_data = c3d->primary_data;
	comp_c3d1 = c3d->companion;
	mtk_crtc = comp->mtk_crtc;

	if (IS_ERR_OR_NULL(mtk_crtc)) {
		PQPR_ERR("%s: mtk_crtc is NULL\n", __func__);
		return -1;
	}

	if ((c3d->bin_num != 9) && (c3d->bin_num != 17)) {
		PQPR_ERR("%s, c3d bin num: %d not support\n", __func__, c3d->bin_num);
		return -1;
	}
	copysize = c3d->c3dlut_size * sizeof(unsigned int);
	C3DFLOW_LOG("c3dBinNum: %d, copysize:%d, lut_bit: %d\n",
		c3d->bin_num, copysize, c3d->lut_bit);

	CRTC_MMP_EVENT_START(0, c3d_frame_config, 0, 0);
	if (copy_from_user(&primary_data->c3d_reg,
		lut3d_ptr, copysize) == 0) {
		mutex_lock(&primary_data->data_lock);
		if (c3d->lut_bit == 10) {
			for (i = 0; i < c3d->c3dlut_size; i += 3) {
				primary_data->c3d_sram_cfg[i / 3] =
					primary_data->c3d_reg.lut3d_reg[i] |
					(primary_data->c3d_reg.lut3d_reg[i+1] << 10) |
					(primary_data->c3d_reg.lut3d_reg[i+2] << 20);
			}
		}

		if (c3d->lut_bit == 12) {
			for (i = 0, j = 0; i < c3d->c3dlut_size; i += 3, j += 2) {
				primary_data->c3d_sram_cfg[j] =
					primary_data->c3d_reg.lut3d_reg[i] |
					(primary_data->c3d_reg.lut3d_reg[i+1] << 16);
				primary_data->c3d_sram_cfg[j+1] =
					primary_data->c3d_reg.lut3d_reg[i+2];
			}
		}
	} else {
		PQPR_ERR("%s, c3d copyfrom use fail %d\n", __func__, c3d->bin_num);
		CRTC_MMP_EVENT_END(0, c3d_frame_config, 0xE, 2);
		return -1;
	}
	if (c3d->primary_data->adl_client.pq_adl) {
		struct mtk_task_item *item = NULL;
		struct mtk_disp_adl_idata *item_data = NULL;

		item = disp_adl_get_src(&primary_data->adl_client);
		item_data = (struct mtk_disp_adl_idata *)mtk_tq_get_data(item);
		if (!item_data) {
			mutex_unlock(&primary_data->data_lock);
			PQPR_ERR("%s, item_data get failed!!\n", __func__);
			CRTC_MMP_EVENT_END(0, c3d_frame_config, 0xE, 6);
			return -1;
		}
		memcpy(item_data->gem->kvaddr, primary_data->c3d_sram_cfg, primary_data->adl_client.size);
		mutex_unlock(&primary_data->data_lock);
		disp_adl_enqueue(&primary_data->adl_client, item);
		if (handle == NULL)
			primary_data->dirty_flag |= SET_LUT;
		CRTC_MMP_EVENT_END(0, c3d_frame_config, 0, 2);
		return 1;
	}

	// wait prev frame config pkt async flush done
	pq_handle = primary_data->sram_pkt[C3D_USERSPACE];
	if ((pq_handle != NULL) && (atomic_read(&primary_data->pkt_async_flush) == 1)) {
		cmdq_pkt_wait_complete(pq_handle);
		atomic_set(&primary_data->pkt_async_flush, 0);
	}

	disp_c3d_write_3dlut_sram_v2(comp, C3D_USERSPACE);
	if (mtk_crtc->is_dual_pipe && comp_c3d1)
		disp_c3d_write_3dlut_sram_v2(comp_c3d1, C3D_USERSPACE);
	mutex_unlock(&primary_data->data_lock);

	if (handle == NULL)
		primary_data->dirty_flag |= SET_LUT;

	if (handle != NULL) {
	DDP_MUTEX_LOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);
	if (!(mtk_crtc->enabled)) {
		DDPMSG("%s:%d, slepted\n", __func__, __LINE__);
		DDP_MUTEX_UNLOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);
		CRTC_MMP_EVENT_END(0, c3d_frame_config, 0xE, 3);
		return 0;
	}
	mtk_drm_idlemgr_kick(__func__, &mtk_crtc->base, 0);

	// 2. lock for protect crtc & power
	clk_ret = disp_c3d_acquire_clock(comp);
	DDP_MUTEX_UNLOCK_CONDITION(&mtk_crtc->lock, __func__, __LINE__, false);
	if (clk_ret == 0) {
		pm_ret = mtk_vidle_pq_power_get(__func__);
		if (pm_ret) {
			PQPR_ERR("%s pq_power_get failed %d, skip\n", __func__, pm_ret);
			disp_c3d_release_clock(comp);
			CRTC_MMP_EVENT_END(0, c3d_frame_config, 0xE, 5);
			return -1;
		}

		disp_c3d_flush_3dlut_sram(comp, C3D_USERSPACE);
		if (!pm_ret)
			mtk_vidle_pq_power_put(__func__);
		disp_c3d_release_clock(comp);
	}
	}
	CRTC_MMP_EVENT_END(0, c3d_frame_config, 0, 1);

	return 1;
}

static int disp_c3d_write_prog_index(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *handle, int lock)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	struct mtk_disp_c3d_primary *primary_data = c3d_data->primary_data;
	unsigned int *c3d_index;
	int ret = 0;
	char comp_name[64] = {0};
	int i = 0, offset = 0, bin_num = 0;

	mtk_ddp_comp_get_name(comp, comp_name, sizeof(comp_name));

	if (lock)
		mutex_lock(&primary_data->data_lock);

	c3d_index = &primary_data->c3d_prog_index[0];
	bin_num = c3d_data->bin_num;

	C3DFLOW_LOG("%s bin_num:%d", __func__, bin_num);
	cmdq_pkt_write(handle, comp->cmdq_base,
		comp->regs_pa + C3D_CFG, 0x1 << 8, 0x1 << 8);
	for (i = 0, offset = 0; i < bin_num; i += 2, offset += 4) {
		if (i < bin_num - 1) {
			cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_RIDX_00_01 + offset,
					C3D_REG_2(c3d_index[i], 0, c3d_index[i + 1], 16), ~0);
			cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_GIDX_00_01 + offset,
					C3D_REG_2(c3d_index[i + 17], 0, c3d_index[i + 1 + 17], 16), ~0);
			cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_BIDX_00_01 + offset,
					C3D_REG_2(c3d_index[i + 17 * 2], 0, c3d_index[i + 1 + 17 * 2], 16), ~0);
		} else {
			cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_RIDX_00_01 + offset,
					c3d_index[i], ~0);
			cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_GIDX_00_01 + offset,
					c3d_index[i + 17], ~0);
			cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_BIDX_00_01 + offset,
					c3d_index[i + 17 * 2], ~0);
		}
	}

	if (lock)
		mutex_unlock(&primary_data->data_lock);

	return ret;
}

static int disp_c3d_write_1dlut(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *handle, int lock)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	struct mtk_disp_c3d_primary *primary_data = c3d_data->primary_data;
	unsigned int *lut1d;
	int ret = 0;
	char comp_name[64] = {0};

	mtk_ddp_comp_get_name(comp, comp_name, sizeof(comp_name));

	if (lock)
		mutex_lock(&primary_data->data_lock);
	lut1d = &primary_data->c3d_lut1d[0];

	C3DFLOW_LOG("%x, %x, %x, %x, %x", lut1d[0],
			lut1d[2], lut1d[3], lut1d[5], lut1d[6]);
	c3d_data->has_set_1dlut = true;

	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_C1D_000_001,
			C3D_REG_2(lut1d[1], 0, lut1d[0], 16), ~0);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_C1D_002_003,
			C3D_REG_2(lut1d[3], 0, lut1d[2], 16), ~0);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_C1D_004_005,
			C3D_REG_2(lut1d[5], 0, lut1d[4], 16), ~0);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_C1D_006_007,
			C3D_REG_2(lut1d[7], 0, lut1d[6], 16), ~0);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_C1D_008_009,
			C3D_REG_2(lut1d[9], 0, lut1d[8], 16), ~0);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_C1D_010_011,
			C3D_REG_2(lut1d[11], 0, lut1d[10], 16), ~0);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_C1D_012_013,
			C3D_REG_2(lut1d[13], 0, lut1d[12], 16), ~0);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_C1D_014_015,
			C3D_REG_2(lut1d[15], 0, lut1d[14], 16), ~0);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_C1D_016_017,
			C3D_REG_2(lut1d[17], 0, lut1d[16], 16), ~0);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_C1D_018_019,
			C3D_REG_2(lut1d[19], 0, lut1d[18], 16), ~0);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_C1D_020_021,
			C3D_REG_2(lut1d[21], 0, lut1d[20], 16), ~0);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_C1D_022_023,
			C3D_REG_2(lut1d[23], 0, lut1d[22], 16), ~0);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_C1D_024_025,
			C3D_REG_2(lut1d[25], 0, lut1d[24], 16), ~0);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_C1D_026_027,
			C3D_REG_2(lut1d[27], 0, lut1d[26], 16), ~0);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_C1D_028_029,
			C3D_REG_2(lut1d[29], 0, lut1d[28], 16), ~0);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_C1D_030_031,
			C3D_REG_2(lut1d[31], 0, lut1d[30], 16), ~0);

	if (lock)
		mutex_unlock(&primary_data->data_lock);

	return ret;
}

static int disp_c3d_set_1dlut(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
		const unsigned int *lut1d_ptr)
{
	int ret;
	struct mtk_disp_c3d *c3d = comp_to_c3d(comp);
	struct mtk_disp_c3d_primary *primary_data = c3d->primary_data;
	struct mtk_ddp_comp *comp_c3d1 = c3d->companion;

	if (lut1d_ptr == NULL) {
		ret = -EFAULT;
		PQPR_ERR("%s: lut1d_ptr is NULL\n", __func__);
		return ret;
	}
	C3DFLOW_LOG("%x, %x, %x, %x, %x", lut1d_ptr[0],
			lut1d_ptr[2], lut1d_ptr[3], lut1d_ptr[5], lut1d_ptr[6]);

	mutex_lock(&primary_data->data_lock);
	if (!c3d->has_set_1dlut )
		memcpy(&primary_data->c3d_lut1d[0], lut1d_ptr,
				sizeof(primary_data->c3d_lut1d));

	cmdq_pkt_write(handle, comp->cmdq_base,
		comp->regs_pa + C3D_CFG, 0x1 << 1, 0x1 << 1);
	ret = disp_c3d_write_1dlut(comp, handle, 0);
	if (comp->mtk_crtc->is_dual_pipe && comp_c3d1) {
		cmdq_pkt_write(handle, comp_c3d1->cmdq_base,
			comp_c3d1->regs_pa + C3D_CFG, 0x1 << 1, 0x1 << 1);
		ret = disp_c3d_write_1dlut(comp_c3d1, handle, 0);
	}
	mutex_unlock(&primary_data->data_lock);

	return ret;
}

static void disp_c3d_bypass(struct mtk_ddp_comp *comp, int bypass,
	int caller, struct cmdq_pkt *handle)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	struct mtk_disp_c3d_primary *primary_data = c3d_data->primary_data;
	struct mtk_ddp_comp *companion = c3d_data->companion;

	DDPINFO("%s: comp: %s, bypass: %d, caller: %d, relay_state: 0x%x\n",
		__func__, mtk_dump_comp_str(comp), bypass, caller, primary_data->relay_state);

	mutex_lock(&primary_data->data_lock);
	if (bypass == 1) {
		if (primary_data->relay_state == 0) {
			cmdq_pkt_write(handle, NULL,
				comp->regs_pa + C3D_CFG, C3D_RELAY_MODE, C3D_RELAY_MODE);
			if (c3d_data->data->support_adl)
				cmdq_pkt_write(handle, NULL,
					comp->regs_pa + C3D_ADL_00, C3D_ADL_ACT_BLK_HK_BYP, C3D_ADL_ACT_BLK_HK_BYP);
			if (comp->mtk_crtc->is_dual_pipe && companion) {
				cmdq_pkt_write(handle, NULL,
					companion->regs_pa + C3D_CFG, C3D_RELAY_MODE, C3D_RELAY_MODE);
				if (c3d_data->data->support_adl)
					cmdq_pkt_write(handle, NULL, companion->regs_pa + C3D_ADL_00,
						C3D_ADL_ACT_BLK_HK_BYP, C3D_ADL_ACT_BLK_HK_BYP);
			}
		}
		primary_data->relay_state |= (1 << caller);
	} else {
		if (primary_data->relay_state != 0) {
			primary_data->relay_state &= ~(1 << caller);
			if (primary_data->relay_state == 0) {
				cmdq_pkt_write(handle, NULL,
					comp->regs_pa + C3D_CFG, 0x0, C3D_RELAY_MODE);
				if (c3d_data->data->support_adl)
					cmdq_pkt_write(handle, NULL,
						comp->regs_pa + C3D_ADL_00, 0, C3D_ADL_ACT_BLK_HK_BYP);
				if (comp->mtk_crtc->is_dual_pipe && companion) {
					cmdq_pkt_write(handle, NULL,
						companion->regs_pa + C3D_CFG, 0x0, C3D_RELAY_MODE);
					if (c3d_data->data->support_adl)
						cmdq_pkt_write(handle, NULL, companion->regs_pa + C3D_ADL_00,
							0, C3D_ADL_ACT_BLK_HK_BYP);
				}
			}
		}
	}
	mutex_unlock(&primary_data->data_lock);
}

static int disp_c3d_user_cmd(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
	unsigned int cmd, void *data)
{
	C3DFLOW_LOG("cmd: %d\n", cmd);
	switch (cmd) {
	default:
		PQPR_ERR("error cmd: %d\n", cmd);
		return -EINVAL;
	}
	return 0;
}

static void disp_c3d_config_overhead(struct mtk_ddp_comp *comp,
	struct mtk_ddp_config *cfg)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);

	DDPINFO("line: %d\n", __LINE__);

	if (cfg->tile_overhead.is_support) {
		/*set component overhead*/
		if (!c3d_data->is_right_pipe) {
			c3d_data->tile_overhead.comp_overhead = 0;
			/*add component overhead on total overhead*/
			cfg->tile_overhead.left_overhead +=
				c3d_data->tile_overhead.comp_overhead;
			cfg->tile_overhead.left_in_width +=
				c3d_data->tile_overhead.comp_overhead;
			/*copy from total overhead info*/
			c3d_data->tile_overhead.in_width =
				cfg->tile_overhead.left_in_width;
			c3d_data->tile_overhead.overhead =
				cfg->tile_overhead.left_overhead;
		} else if (c3d_data->is_right_pipe) {
			c3d_data->tile_overhead.comp_overhead = 0;
			/*add component overhead on total overhead*/
			cfg->tile_overhead.right_overhead +=
				c3d_data->tile_overhead.comp_overhead;
			cfg->tile_overhead.right_in_width +=
				c3d_data->tile_overhead.comp_overhead;
			/*copy from total overhead info*/
			c3d_data->tile_overhead.in_width =
				cfg->tile_overhead.right_in_width;
			c3d_data->tile_overhead.overhead =
				cfg->tile_overhead.right_overhead;
		}
	}

}

static void disp_c3d_config_overhead_v(struct mtk_ddp_comp *comp,
	struct total_tile_overhead_v  *tile_overhead_v)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);

	DDPDBG("line: %d\n", __LINE__);

	/*set component overhead*/
	c3d_data->tile_overhead_v.comp_overhead_v = 0;
	/*add component overhead on total overhead*/
	tile_overhead_v->top_overhead_v +=
		c3d_data->tile_overhead_v.comp_overhead_v;
	tile_overhead_v->bot_overhead_v +=
		c3d_data->tile_overhead_v.comp_overhead_v;
	/*copy from total overhead info*/
	c3d_data->tile_overhead_v.top_overhead_v = tile_overhead_v->top_overhead_v;
	c3d_data->tile_overhead_v.bot_overhead_v = tile_overhead_v->bot_overhead_v;
}

static void disp_c3d_config(struct mtk_ddp_comp *comp,
	struct mtk_ddp_config *cfg, struct cmdq_pkt *handle)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	struct mtk_disp_c3d_primary *primary_data = c3d_data->primary_data;
	struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;
	unsigned int width;
	unsigned int top_overhead_v, bot_overhead_v;
	int sram_int;

	C3DFLOW_LOG("%s(auto-flip: %d, binNum: %d)\n", mtk_dump_comp_str(comp),
		c3d_data->auto_flip, c3d_data->bin_num);

	CRTC_MMP_EVENT_START(0, c3d_frame_config, C3D_RESUME, 0);
	if (comp->mtk_crtc->is_dual_pipe && cfg->tile_overhead.is_support)
		width = c3d_data->tile_overhead.in_width;
	else {
		if (comp->mtk_crtc->is_dual_pipe)
			width = cfg->w / 2;
		else
			width = cfg->w;
	}

	if (c3d_data->set_partial_update != MTK_PARTIAL_UPDATE_SISO)
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + C3D_SIZE, (width << 16) | cfg->h, ~0);
	else {
		top_overhead_v = (!comp->mtk_crtc->tile_overhead_v.top_overhead_v)
					? 0 : c3d_data->tile_overhead_v.top_overhead_v;
		bot_overhead_v = (!comp->mtk_crtc->tile_overhead_v.bot_overhead_v)
					? 0 : c3d_data->tile_overhead_v.bot_overhead_v;
		cmdq_pkt_write(handle, comp->cmdq_base,
		   comp->regs_pa + C3D_SIZE,
		   (width << 16) | (c3d_data->roi_height + top_overhead_v + bot_overhead_v), ~0);
	}

	if (c3d_data->bin_num == 9)
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + C3D_CFG, 0x0 << 4, (0x1 << 4));

	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_R2Y_09, 0, 0x1);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_Y2R_09, 0, 0x1);

	/* Bypass shadow register*/
	if (c3d_data->data->need_bypass_shadow)
		cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_SHADOW_CTL, 0x1, 0x1);
	else
		cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_SHADOW_CTL, 0x0, 0x1);

	mutex_lock(&primary_data->data_lock);

	if (atomic_read(&primary_data->c3d_sram_hw_init) == 1) {
		if (!c3d_data->primary_data->adl_client.pq_adl) {
			if (c3d_data->auto_flip == 0) {
				sram_int = !!atomic_read(&c3d_data->c3d_force_sram_apb);
				mtk_ddp_write_mask_cpu(comp, (sram_int << 6) | (sram_int << 5) | (1 << 4),
					C3D_SRAM_CFG, 0x7 << 4);
				if (c3d_data->c3dlut_updated)
					disp_c3d_write_3dlut_sram(comp, C3D_RESUME);
			}

			if ((c3d_data->auto_flip == 1) && c3d_data->c3dlut_updated)
				disp_c3d_write_3dlut_sram_v2(comp, C3D_RESUME);

			if (c3d_data->is_right_pipe || !comp->mtk_crtc->is_dual_pipe) {
				disp_c3d_flush_3dlut_sram(comp, C3D_RESUME);
				if (primary_data->dirty_flag) {
					primary_data->dirty_flag = 0;
					disp_pq_set_test_flag(TEST_FLAG_C3D);
				}
			}
		}

		disp_c3d_write_1dlut(comp, handle, 0);
		if (primary_data->c3d_reg_valid & SET_INDEX)
			disp_c3d_write_prog_index(comp, handle, 0);
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + C3D_CFG, 0x2, C3D_ENGINE_EN | C3D_RELAY_MODE);
		if (c3d_data->data->support_adl)
			cmdq_pkt_write(handle, NULL,
				comp->regs_pa + C3D_ADL_00, 0, C3D_ADL_ACT_BLK_HK_BYP);
	}

	if (primary_data->relay_state != 0) {
		cmdq_pkt_write(handle, comp->cmdq_base,
			comp->regs_pa + C3D_CFG, 0x3, C3D_ENGINE_EN | C3D_RELAY_MODE);
		if (c3d_data->data->support_adl)
			cmdq_pkt_write(handle, NULL,
				comp->regs_pa + C3D_ADL_00, C3D_ADL_ACT_BLK_HK_BYP, C3D_ADL_ACT_BLK_HK_BYP);
	}
	if (c3d_data->primary_data->adl_client.pq_adl)
		cmdq_pkt_write(handle, NULL, comp->regs_pa + C3D_ADL_00, C3D_ADL_EN, C3D_ADL_EN);

	mutex_unlock(&primary_data->data_lock);
	CRTC_MMP_EVENT_END(0, c3d_frame_config, C3D_RESUME, 1);
}

static void disp_c3d_start(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	C3DFLOW_LOG("line: %d\n", __LINE__);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_EN, 0x1, ~0);
}

static void disp_c3d_stop(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	C3DFLOW_LOG("line: %d\n", __LINE__);
	cmdq_pkt_write(handle, comp->cmdq_base, comp->regs_pa + C3D_EN, 0x0, ~0);
}

static void disp_c3d_prepare(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	struct cmdq_client *client = NULL;

	mtk_ddp_comp_clk_prepare(comp);
	atomic_set(&c3d_data->c3d_clock_ref, 1);
	if (mtk_crtc->gce_obj.client[CLIENT_PQ]) {
		client = mtk_crtc->gce_obj.client[CLIENT_PQ];
		cmdq_mbox_enable(client->chan);
	}
}

static void disp_c3d_unprepare(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	struct mtk_disp_c3d_primary *primary_data = c3d_data->primary_data;
	struct cmdq_client *client = NULL;

	c3d_data->has_set_1dlut = false;

	C3DFLOW_LOG("comp +: %s\n", mtk_dump_comp_str(comp));

	mutex_lock(&primary_data->clk_lock);
	atomic_dec(&c3d_data->c3d_clock_ref);
	while (atomic_read(&c3d_data->c3d_clock_ref) > 0) {
		mutex_unlock(&primary_data->clk_lock);
		usleep_range(500, 600);
		mutex_lock(&primary_data->clk_lock);
	}

	if (mtk_crtc->gce_obj.client[CLIENT_PQ]) {
		client = mtk_crtc->gce_obj.client[CLIENT_PQ];
		cmdq_mbox_disable(client->chan);
	}
	mtk_ddp_comp_clk_unprepare(comp);
	mutex_unlock(&primary_data->clk_lock);
	C3DFLOW_LOG("comp -: %s\n", mtk_dump_comp_str(comp));
}

static void disp_c3d_init_cmdq_flush_cb_data(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	struct mtk_disp_c3d_primary *primary_data = c3d_data->primary_data;

	primary_data->cb_data = kzalloc(sizeof(struct mtk_cmdq_cb_data), GFP_KERNEL);
	if (!primary_data->cb_data) {
		PQPR_ERR("%s: cb data creation failed\n", __func__);
		return;
	}

	primary_data->cb_data->comp = comp;
	primary_data->cb_data->cmdq_handle = primary_data->sram_pkt[C3D_USERSPACE];
}

static void disp_c3d_init_primary_data(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	struct mtk_disp_c3d *companion_data = comp_to_c3d(c3d_data->companion);
	struct mtk_disp_c3d_primary *primary_data = c3d_data->primary_data;
	unsigned int c3d_lut1d_init[DISP_C3D_1DLUT_SIZE] = {
		0, 256, 512, 768, 1024, 1280, 1536, 1792,
		2048, 2304, 2560, 2816, 3072, 3328, 3584, 3840,
		4096, 4608, 5120, 5632, 6144, 6656, 7168, 7680,
		8192, 9216, 10240, 11264, 12288, 13312, 14336, 15360
	};

	if (c3d_data->is_right_pipe) {
		kfree(c3d_data->primary_data);
		c3d_data->primary_data = companion_data->primary_data;
		return;
	}
	memcpy(&primary_data->c3d_lut1d, &c3d_lut1d_init,
			sizeof(c3d_lut1d_init));
	mutex_init(&primary_data->clk_lock);
	mutex_init(&primary_data->data_lock);
	// destroy used pkt and create new one
	disp_c3d_create_gce_pkt(comp, &primary_data->sram_pkt[C3D_USERSPACE]);
	disp_c3d_create_gce_pkt(comp, &primary_data->sram_pkt[C3D_RESUME]);
	atomic_set(&primary_data->c3d_sram_hw_init, 0);
	primary_data->relay_state = 0x1 << PQ_FEATURE_DEFAULT;
	disp_c3d_init_cmdq_flush_cb_data(comp);
	atomic_set(&primary_data->pkt_async_flush, 0);
	primary_data->dirty_flag = 0x0;
}

static void disp_c3d_first_cfg(struct mtk_ddp_comp *comp,
	       struct mtk_ddp_config *cfg, struct cmdq_pkt *handle)
{
	int _path_order, ret;
	bool _is_right_pipe;
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	struct pq_common_data *pq_data = mtk_crtc->pq_data;

	disp_c3d_config(comp, cfg, handle);

	ret = mtk_ddp_comp_locate_in_cur_crtc_path(comp->mtk_crtc, comp->id,
					&_is_right_pipe, &_path_order);
	if (!ret && c3d_data->bin_num)
		pq_data->c3d_data_per_crtc.bin_num |= c3d_data->bin_num << (_path_order * 16);
	if (!ret && c3d_data->lut_bit)
		pq_data->c3d_data_per_crtc.lut_bit |= c3d_data->lut_bit << (_path_order * 16);
	if (!c3d_data->is_right_pipe && c3d_data->adl_pdev && c3d_data->primary_data->adl_client.size)
		disp_adl_client_create_connect(c3d_data->adl_pdev, &c3d_data->primary_data->adl_client);
	DDPMSG("%s, c3d_data_per_crtc: bin_num: %d, lut_bit: %d\n",
		__func__, c3d_data->bin_num, c3d_data->lut_bit);
}

static int disp_c3d_act_get_bin_num(struct mtk_ddp_comp *comp, void *data)
{
	int ret = 0;
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	int *c3d_bin_num = (int *)data;
	struct pq_common_data *pq_data = mtk_crtc->pq_data;

	*c3d_bin_num = pq_data->c3d_data_per_crtc.bin_num;
	DDPMSG("%s, bin_num_info: def:%d, dts:%d, caps:%d\n", __func__,
		c3d_data->data->def_bin_num, c3d_data->bin_num, pq_data->c3d_data_per_crtc.bin_num);

	return ret;
}

static int disp_c3d_act_get_lut_bit(struct mtk_ddp_comp *comp, void *data)
{
	int ret = 0;
	struct mtk_drm_crtc *mtk_crtc = comp->mtk_crtc;
	int *c3d_lut_bit = (int *)data;
	struct pq_common_data *pq_data = mtk_crtc->pq_data;

	*c3d_lut_bit = pq_data->c3d_data_per_crtc.lut_bit;
	DDPMSG("%s, accuracy_bit: 0x%x\n", __func__, *c3d_lut_bit);

	return ret;
}

int disp_c3d_cfg_set_lut(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, void *data, unsigned int data_size);
int disp_c3d_cfg_set_lut(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, void *data, unsigned int data_size)
{
	struct mtk_disp_c3d *c3d = comp_to_c3d(comp);
	struct mtk_disp_c3d_primary *primary_data = c3d->primary_data;
	unsigned int data_bin_num = 0;
	const unsigned int *lut3d_ptr = NULL;
	const unsigned int *lut1d_ptr = NULL;
	int ret = 0;
	struct DISP_C3D_REG *c3d_lut = (struct DISP_C3D_REG *)data;

	primary_data->skip_update_sram = false;
	disp_pq_set_test_flag(TEST_FLAG_C3D);

	C3DFLOW_LOG("trs size: %d DISP_C3D_LUT size:%d DISP_C3D_REG size:%d\n",
		data_size, sizeof(struct DISP_C3D_LUT), sizeof(struct DISP_C3D_REG));

	if ((data_size == sizeof(struct DISP_C3D_LUT)) || (data_size == sizeof(struct DISP_C3D_REG))) {
		data_bin_num = c3d_lut->bin_num;
		lut3d_ptr = C3D_U32_PTR(c3d_lut->lut3d);
		lut1d_ptr = (const unsigned int *)&c3d_lut->lut1d[0];
	} else {
		PQPR_ERR("%s: c3d_lut size is incorrect %d, %d, %d\n", __func__,
			data_size, sizeof(struct DISP_C3D_REG), sizeof(struct DISP_C3D_LUT));
		return 0;
	}

	if (c3d->bin_num != data_bin_num) {
		DDPINFO("%s: comp binsize %d and data binsize %d not matched\n",
			__func__, c3d->bin_num, data_bin_num);
		return 0;
	}

	C3DFLOW_LOG("auto_flip: %d\n", c3d->auto_flip);

	disp_c3d_set_1dlut(comp, handle, lut1d_ptr);
	if (c3d->auto_flip == 0)
		ret = disp_c3d_set_3dlut(comp, handle, lut3d_ptr);
	if (c3d->auto_flip == 1)
		ret = disp_c3d_set_3dlut_v2(comp, handle, lut3d_ptr);

	if ((ret > 0) && (atomic_read(&primary_data->c3d_sram_hw_init) == 0)) {
		disp_c3d_bypass(comp, 0, PQ_FEATURE_DEFAULT, handle);
		atomic_set(&primary_data->c3d_sram_hw_init, 1);
	}

	return ret;
}

static int disp_c3d_cfg_set_lut_v2(struct mtk_ddp_comp *comp,
	void *data, unsigned int data_size)
{
	struct mtk_disp_c3d *c3d = comp_to_c3d(comp);
	struct mtk_disp_c3d_primary *primary_data = c3d->primary_data;
	struct DISP_C3D_REG *c3d_lut = (struct DISP_C3D_REG *) data;
	int ret = 0;

	primary_data->skip_update_sram = false;
	//disp_pq_set_test_flag(TEST_FLAG_C3D);

	if(c3d->bin_num != c3d_lut->bin_num) {
		DDPINFO("%s: comp binsize %d and data binsize %d not matched\n",
			__func__, c3d->bin_num, c3d_lut->bin_num);
		return 0;
	}

	if (c3d_lut == NULL) {
		ret = -EFAULT;
		PQPR_ERR("%s: c3d_lut is NULL\n", __func__);
		return ret;
	}

	C3DFLOW_LOG("%s: auto_flip: %d, dirty_flag: 0x%x\n",
			mtk_dump_comp_str(comp), c3d->auto_flip, c3d_lut->dirty_flag);

	// add 1dlut to primary data
	if (!c3d->has_set_1dlut ) {
		mutex_lock(&primary_data->data_lock);
		memcpy(&primary_data->c3d_lut1d[0], (unsigned int *) &(c3d_lut->lut1d[0]),
				sizeof(primary_data->c3d_lut1d));
		mutex_unlock(&primary_data->data_lock);
	}

	if (c3d_lut->dirty_flag & SET_INDEX) {
		mutex_lock(&primary_data->data_lock);
		memcpy(&primary_data->c3d_prog_index[0], (unsigned int *) &(c3d_lut->c3d_prog_index[0]),
				sizeof(primary_data->c3d_prog_index));
		primary_data->dirty_flag |= SET_INDEX;
		mutex_unlock(&primary_data->data_lock);
	}

	if (c3d->auto_flip == 0)
		PQPR_ERR("%s: Non-Auto flip not support!\n", __func__);
	if (c3d->auto_flip == 1 || c3d->primary_data->adl_client.pq_adl)
		ret = disp_c3d_set_3dlut_v2(comp, NULL, C3D_U32_PTR(c3d_lut->lut3d));

	if (ret > 0) {
		//primary_data->dirty_flag |= SET_LUT;
		comp->mtk_crtc->pq_data->need_fill_pq_data |= 1 << MTK_DISP_PQ_C3D;
	}

	return ret;
}

static void disp_c3d_frame_atomic(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	struct mtk_disp_c3d_primary *primary_data = c3d_data->primary_data;
	struct mtk_drm_private *priv = comp->mtk_crtc->base.dev->dev_private;
	struct mtk_ddp_comp *comp_c3d1 = NULL;
	uint32_t value = 0, mask = 0;
	bool ret = false;

	if (comp->mtk_crtc->is_dual_pipe)
		comp_c3d1 = c3d_data->companion;

	if (primary_data->dirty_flag == 0)
		return;

	mtk_drm_trace_begin("%s: 0x%x", mtk_dump_comp_str(comp), primary_data->dirty_flag);
	mutex_lock(&primary_data->data_lock);

	value |= C3D_ENGINE_EN;
	mask |= C3D_ENGINE_EN;

	C3DFLOW_LOG("%s: dirty_flag: 0x%x\n", mtk_dump_comp_str(comp), primary_data->dirty_flag);
	cmdq_pkt_write(handle, NULL, comp->regs_pa + C3D_CFG, value, mask);
	disp_c3d_write_1dlut(comp, handle, 0);
	if (primary_data->dirty_flag & SET_INDEX)
		disp_c3d_write_prog_index(comp, handle, 0);
	if (comp_c3d1) {
		cmdq_pkt_write(handle, NULL, comp_c3d1->regs_pa + C3D_CFG, value, mask);
		disp_c3d_write_1dlut(comp_c3d1, handle, 0);
		if (primary_data->dirty_flag & SET_INDEX)
			disp_c3d_write_prog_index(comp_c3d1, handle, 0);
	}
	if (primary_data->dirty_flag & SET_INDEX) {
		if (!(primary_data->c3d_reg_valid & SET_INDEX))
			primary_data->c3d_reg_valid |= SET_INDEX;
		primary_data->dirty_flag &= ~SET_INDEX;
	}

	// flush c3d sram data if not adl
	if (!c3d_data->primary_data->adl_client.pq_adl)
		ret = disp_c3d_flush_3dlut_sram(comp, C3D_USERSPACE);
	else
		ret = true;

	if (primary_data->dirty_flag & SET_LUT) {
		if (!(primary_data->c3d_reg_valid & SET_LUT))
			primary_data->c3d_reg_valid |= SET_LUT;
		primary_data->dirty_flag &= ~SET_LUT;
	}

	mutex_unlock(&primary_data->data_lock);

	if (ret && atomic_read(&primary_data->c3d_sram_hw_init) == 0) {
		disp_c3d_bypass(comp, 0, PQ_FEATURE_DEFAULT, handle);
		atomic_set(&primary_data->c3d_sram_hw_init, 1);
	}

	disp_pq_set_test_flag(TEST_FLAG_C3D);

	mtk_drm_trace_end();
}

static int disp_c3d_io_cmd(struct mtk_ddp_comp *comp, struct cmdq_pkt *handle,
							enum mtk_ddp_io_cmd cmd, void *params)
{
	struct mtk_disp_c3d *data = comp_to_c3d(comp);
	struct mtk_disp_c3d_primary *primary_data = data->primary_data;

	switch (cmd) {
	case PQ_FILL_COMP_PIPE_INFO:
	{
		bool *is_right_pipe = &data->is_right_pipe;
		int ret, *path_order = &data->path_order;
		struct mtk_ddp_comp **companion = &data->companion;
		struct mtk_disp_c3d *companion_data;

		if (atomic_read(&comp->mtk_crtc->pq_data->pipe_info_filled) == 1)
			break;
		ret = disp_pq_helper_fill_comp_pipe_info(comp, path_order,
							is_right_pipe, companion);
		if (!ret && comp->mtk_crtc->is_dual_pipe && data->companion) {
			companion_data = comp_to_c3d(data->companion);
			companion_data->path_order = data->path_order;
			companion_data->is_right_pipe = !data->is_right_pipe;
			companion_data->companion = comp;
		}
		disp_c3d_init_primary_data(comp);
		if (comp->mtk_crtc->is_dual_pipe && data->companion)
			disp_c3d_init_primary_data(data->companion);
	}
		break;
	case NOTIFY_CONNECTOR_SWITCH:
	{
		DDPMSG("%s, set sram_hw_init 0\n", __func__);
		atomic_set(&primary_data->c3d_sram_hw_init, 0);
		primary_data->relay_state |= (0x1 << PQ_FEATURE_DEFAULT);
	}
		break;
	case GET_PQ_CAPS:
	{
		struct DISP_PQ_CAPS *pq_caps = (struct DISP_PQ_CAPS *)params;
		struct DISP_PQ_HW_CAPS *comp_caps;

		if (data->bin_num == 9)
			comp_caps = &pq_caps->caps[MTK_DISP_PQ_C3D9];
		else
			comp_caps = &pq_caps->caps[MTK_DISP_PQ_C3D17];
		comp_caps->valid = 1;
		comp_caps->prop1 = data->lut_bit;
	}
		break;
	default:
		break;
	}
	return 0;
}

static int disp_c3d_frame_config(struct mtk_ddp_comp *comp,
	struct cmdq_pkt *handle, unsigned int cmd, void *data, unsigned int data_size)
{
	int ret = -1;
	/* will only call left path */
	switch (cmd) {
	case PQ_C3D_SET_LUT:
		if (handle != NULL)
			ret = disp_c3d_cfg_set_lut(comp, handle, data, data_size);
		else
			ret = disp_c3d_cfg_set_lut_v2(comp, data, data_size);
		break;
	default:
		break;
	}
	return ret;
}

static int disp_c3d_ioctl_transact(struct mtk_ddp_comp *comp,
		unsigned int cmd, void *data, unsigned int data_size)
{
	int ret = -1;

	switch (cmd) {
	case PQ_C3D_GET_BIN_NUM:
		ret = disp_c3d_act_get_bin_num(comp, data);
		break;
	case PQ_C3D_GET_LUT_BIT:
		ret = disp_c3d_act_get_lut_bit(comp, data);
		break;
	default:
		break;
	}
	return ret;
}

static int disp_c3d_set_partial_update(struct mtk_ddp_comp *comp,
		struct cmdq_pkt *handle, struct mtk_rect partial_roi, unsigned int enable)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
		unsigned int full_height = mtk_crtc_get_height_by_comp(__func__,
						&comp->mtk_crtc->base, comp, true);
	unsigned int top_overhead_v, bot_overhead_v;

	DDPDBG("%s, %s set partial update, height:%d, enable:%d\n",
			__func__, mtk_dump_comp_str(comp), partial_roi.height, enable);

	c3d_data->set_partial_update = enable;
	c3d_data->roi_height = partial_roi.height;
	top_overhead_v = (!comp->mtk_crtc->tile_overhead_v.top_overhead_v)
				? 0 : c3d_data->tile_overhead_v.top_overhead_v;
	bot_overhead_v = (!comp->mtk_crtc->tile_overhead_v.bot_overhead_v)
				? 0 : c3d_data->tile_overhead_v.bot_overhead_v;

	DDPDBG("%s, %s overhead_v T:%d overhead_v B:%d\n",
			__func__, mtk_dump_comp_str(comp), top_overhead_v, bot_overhead_v);

	if (c3d_data->set_partial_update == MTK_PARTIAL_UPDATE_SISO) {
		cmdq_pkt_write(handle, comp->cmdq_base,
				   comp->regs_pa + C3D_SIZE,
				   c3d_data->roi_height + top_overhead_v + bot_overhead_v, 0xffff);
	} else {
		cmdq_pkt_write(handle, comp->cmdq_base,
				   comp->regs_pa + C3D_SIZE, full_height, 0xffff);
	}

	return 0;
}

static const struct mtk_ddp_comp_funcs mtk_disp_c3d_funcs = {
	.config = disp_c3d_config,
	.first_cfg = disp_c3d_first_cfg,
	.start = disp_c3d_start,
	.stop = disp_c3d_stop,
	.bypass = disp_c3d_bypass,
	.user_cmd = disp_c3d_user_cmd,
	.prepare = disp_c3d_prepare,
	.unprepare = disp_c3d_unprepare,
	.config_overhead = disp_c3d_config_overhead,
	.config_overhead_v = disp_c3d_config_overhead_v,
	.io_cmd = disp_c3d_io_cmd,
	.pq_frame_config = disp_c3d_frame_config,
	.pq_ioctl_transact = disp_c3d_ioctl_transact,
	.partial_update = disp_c3d_set_partial_update,
	.pq_frame_atomic = disp_c3d_frame_atomic,
};

static int disp_c3d_bind(struct device *dev, struct device *master,
			       void *data)
{
	struct mtk_disp_c3d *priv = dev_get_drvdata(dev);
	struct drm_device *drm_dev = data;
	int ret;

	pr_notice("%s+\n", __func__);
	ret = mtk_ddp_comp_register(drm_dev, &priv->ddp_comp);
	if (ret < 0) {
		dev_err(dev, "Failed to register component %s: %d\n",
			dev->of_node->full_name, ret);
		return ret;
	}
	priv->primary_data->adl_client.drm_dev = drm_dev;
	pr_notice("%s-\n", __func__);
	return 0;
}

static void disp_c3d_unbind(struct device *dev, struct device *master,
				  void *data)
{
	struct mtk_disp_c3d *priv = dev_get_drvdata(dev);
	struct drm_device *drm_dev = data;

	pr_notice("%s+\n", __func__);
	mtk_ddp_comp_unregister(drm_dev, &priv->ddp_comp);
	pr_notice("%s-\n", __func__);
}

static const struct component_ops mtk_disp_c3d_component_ops = {
	.bind	= disp_c3d_bind,
	.unbind = disp_c3d_unbind,
};

void disp_c3d_dump(struct mtk_ddp_comp *comp)
{
	void __iomem  *baddr = comp->regs;

	if (!baddr) {
		DDPDUMP("%s, %s is NULL!\n", __func__, mtk_dump_comp_str(comp));
		return;
	}

	DDPDUMP("== %s REGS:0x%pa ==\n", mtk_dump_comp_str(comp), &comp->regs_pa);
	mtk_cust_dump_reg(baddr, 0x0, 0x4, 0x18, 0x8C);
	mtk_cust_dump_reg(baddr, 0x24, 0x30, 0x34, 0x38);
	mtk_cust_dump_reg(baddr, 0x3C, 0x40, 0x44, 0x48);
	mtk_cust_dump_reg(baddr, 0x4C, 0x50, 0x54, 0x58);
	mtk_cust_dump_reg(baddr, 0x5C, 0x60, 0x64, 0x68);
	mtk_cust_dump_reg(baddr, 0x6C, 0x70, 0x74, 0x78);
	mtk_cust_dump_reg(baddr, 0x7C, 0x80, 0x84, 0x88);
}

static void disp_c3d_dump_3dlut_tbl(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	struct mtk_disp_c3d_primary *primary_data = c3d_data->primary_data;
	int i, step;
	unsigned int *lut3d_reg = primary_data->c3d_reg.lut3d_reg;

	DDPMSG("%s Dump 3DLUT Register length:%d", __func__, c3d_data->c3dlut_size);

	for (i=0; i < c3d_data->c3dlut_size; i += 3) {
		if (c3d_data->lut_bit == 12)
			DDPMSG("c3dData[%d] = 0x%08x 0x%08x 0x%08x\n",
				i, lut3d_reg[i], lut3d_reg[i+1], lut3d_reg[i+2]);
		else
			DDPMSG("c3dData[%d] = 0x%08x 0x%08x 0x%08x : 0x%08x\n",
			i, lut3d_reg[i], lut3d_reg[i+1], lut3d_reg[i+2],
				lut3d_reg[i] | lut3d_reg[i+1] << 10 | lut3d_reg[i+2] << 20);
	}

	DDPMSG(" Dump 3DLUT c3dIndex_en:%d", (primary_data->c3d_reg_valid & SET_INDEX));
	for (i=0; i < DISP_C3D17_INDEX_SIZE; i++)
		DDPMSG("c3dIndex[%d] = %d", i, primary_data->c3d_prog_index[i]);
	DDPMSG("%s-\n", __func__);
}

static void disp_c3d_dump_3dlut(struct mtk_ddp_comp *comp, bool adl)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	struct mtk_disp_c3d_primary *primary_data = c3d_data->primary_data;
	uint32_t *lut, sram_size, step, lut_bit, bin_num;

	bin_num = c3d_data->bin_num;
	lut_bit = c3d_data->lut_bit;
	sram_size = bin_num * bin_num * bin_num * (lut_bit == 12 ? 2 : 1);
	if (lut_bit == 12)
		step = 2;
	else if (bin_num == 9)
		step = 3;
	else
		step = 2;
	if (adl) {
		struct mtk_task_item *cur_item;
		struct mtk_disp_adl_idata *item_data = NULL;

		cur_item = c3d_data->primary_data->adl_client.cur_item;
		item_data = (struct mtk_disp_adl_idata *)mtk_tq_get_data(cur_item);
		if (!item_data) {
			DDPMSG("%s no adl item data\n", __func__);
			return;
		}
		lut = item_data->gem->kvaddr;
	} else
		lut = primary_data->c3d_sram_cfg;
	DDPMSG("%s: %s-%d-%d sram_size %u\n", __func__, mtk_dump_comp_str(comp),
		bin_num, lut_bit, sram_size);
	for (int i = 0; i < sram_size; i += step) {
		if (step == 3)
			DDPMSG("[%4u] 0x%08x 0x%08x 0x%08x\n", i, lut[i], lut[i + 1], lut[i + 2]);
		if (step == 2) {
			if (i + 1 < sram_size)
				DDPMSG("[%4u] 0x%08x 0x%08x\n", i, lut[i], lut[i + 1]);
			else
				DDPMSG("[%4u] 0x%08x\n", i, lut[i]);
		}
	}
	DDPMSG("%s-\n", __func__);
}

static void disp_c3d_dump_3dlut_sram(struct mtk_ddp_comp *comp, int dump_size)
{
	uint32_t *lut, sram_size, step, lut_bit, bin_num, size;
	uint32_t start_addr, end_addr, sram_offset, i;
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	uint32_t dump_entries;

	bin_num = c3d_data->bin_num;
	lut_bit = c3d_data->lut_bit;
	start_addr = c3d_data->sram_start_addr;
	end_addr = c3d_data->sram_end_addr;
	sram_size = bin_num * bin_num * bin_num * (lut_bit == 12 ? 2 : 1);

	if (dump_size > 0)
		dump_entries = (dump_size > sram_size) ? sram_size : dump_size;
	else
		dump_entries = (sram_size < 30) ? sram_size : 30;

	size = sram_size * sizeof(uint32_t);
	if (lut_bit == 12)
		step = 2;
	else if (bin_num == 9)
		step = 3;
	else
		step = 2;
	DDPMSG("%s: %s-%d-%d dump_entries %u / sram_size %u, addr (%u - %u)\n", __func__, mtk_dump_comp_str(comp),
		bin_num, lut_bit, dump_entries, sram_size, start_addr, end_addr);
	lut = vmalloc(size);
	if (!lut) {
		DDPMSG("%s no memory\n", __func__);
		return;
	}
	memset(lut, 0, size);

	writel(start_addr, comp->regs + C3D_SRAM_RW_IF_2);
	for (sram_offset = start_addr / 4;
		sram_offset <= end_addr / 4; sram_offset++) {
		if (lut_bit == 12) {
			lut[2 * sram_offset + 1] = readl(comp->regs + C3D_SRAM_RW_IF_5);
			lut[2 * sram_offset] = readl(comp->regs + C3D_SRAM_RW_IF_3);
		} else
			lut[sram_offset] = readl(comp->regs + C3D_SRAM_RW_IF_3);
	}

	for (int i = 0; i < dump_entries; i += step) {
		if (step == 3)
			DDPMSG("SRAM:[%4u] 0x%08x 0x%08x 0x%08x\n", i, lut[i], lut[i + 1], lut[i + 2]);
		if (step == 2) {
			if (i + 1 < dump_entries)
				DDPMSG("SRAM:[%4u] 0x%08x 0x%08x\n", i, lut[i], lut[i + 1]);
			else
				DDPMSG("SRAM:[%4u] 0x%08x\n", i, lut[i]);
		}
	}
	vfree(lut);
	DDPMSG("%s-\n", __func__);
}

void disp_c3d_regdump(struct mtk_ddp_comp *comp)
{
	struct mtk_disp_c3d *c3d_data = comp_to_c3d(comp);
	void __iomem  *baddr = comp->regs;
	int k;

	DDPDUMP("== %s REGS:0x%pa ==\n", mtk_dump_comp_str(comp),
			&comp->regs_pa);
	DDPDUMP("== %s RELAY_STATE: 0x%x ==\n", mtk_dump_comp_str(comp),
			c3d_data->primary_data->relay_state);
	DDPDUMP("[%s REGS Start Dump]\n", mtk_dump_comp_str(comp));
	for (k = 0; k <= 0x188; k += 16) {
		DDPDUMP("0x%04x: 0x%08x 0x%08x 0x%08x 0x%08x\n", k,
			readl(baddr + k), readl(baddr + k + 0x4),
			readl(baddr + k + 0x8), readl(baddr + k + 0xc));
	}
	for (k = 0xf0; k <= 0x158; k += 16) {
		DDPDUMP("0x%04x: 0x%08x 0x%08x 0x%08x 0x%08x\n", k,
			readl(baddr + k), readl(baddr + k + 0x4),
			readl(baddr + k + 0x8), readl(baddr + k + 0xc));
	}
	DDPDUMP("[%s REGS End Dump]\n", mtk_dump_comp_str(comp));
	if (comp->mtk_crtc->is_dual_pipe && c3d_data->companion) {
		baddr = c3d_data->companion->regs;
		DDPDUMP("== %s REGS:0x%pa ==\n", mtk_dump_comp_str(c3d_data->companion),
				&c3d_data->companion->regs_pa);
		DDPDUMP("[%s REGS Start Dump]\n", mtk_dump_comp_str(c3d_data->companion));
		for (k = 0; k <= 0x188; k += 16) {
			DDPDUMP("0x%04x: 0x%08x 0x%08x 0x%08x 0x%08x\n", k,
				readl(baddr + k), readl(baddr + k + 0x4),
				readl(baddr + k + 0x8), readl(baddr + k + 0xc));
		}
		for (k = 0xf0; k <= 0x158; k += 16) {
			DDPDUMP("0x%04x: 0x%08x 0x%08x 0x%08x 0x%08x\n", k,
				readl(baddr + k), readl(baddr + k + 0x4),
				readl(baddr + k + 0x8), readl(baddr + k + 0xc));
		}
		DDPDUMP("[%s REGS End Dump]\n", mtk_dump_comp_str(c3d_data->companion));
	}
}

void disp_c3d_dump_status(struct mtk_ddp_comp *comp, int dump_size)
{
	struct mtk_disp_c3d *c3d_data;
	struct mtk_disp_c3d_primary *primary_data;
	u32 value, sram_cfg_backup = 0;
	bool need_restore_sram_cfg = false;
	int max_lut_size;

	if (!comp || !comp->regs) {
		DDPPR_ERR("%s: invalid comp\n", __func__);
		return;
	}

	c3d_data = comp_to_c3d(comp);
	primary_data = c3d_data->primary_data;

	if (c3d_data->bin_num == 9) {
		max_lut_size = 9 * 9 * 9;  /* 729 */
	} else if (c3d_data->bin_num == 17) {
		max_lut_size = 17 * 17 * 17;  /* 4913 */
	} else {
		DDPPR_ERR("%s: invalid bin_num=%d\n", __func__, c3d_data->bin_num);
		return;
	}

	if (dump_size <= 0) {
		dump_size = (max_lut_size < 100) ? max_lut_size : 100;
	} else if (dump_size > max_lut_size) {
		DDPDUMP("[C3D_DUMP] dump_size(%d) exceeds max(%d), capping to max\n",
			dump_size, max_lut_size);
		dump_size = max_lut_size;
	}

	DDPDUMP("====== C3D %d bin Status Dump ======\n", comp->id);
	DDPDUMP("ADL enabled: %s\n", primary_data->adl_client.pq_adl ? "Yes" : "No");

	disp_c3d_regdump(comp);

	DDPDUMP("--- C3D Component State ---\n");
	DDPDUMP("  is_right_pipe=%d, path_order=%d\n",
		c3d_data->is_right_pipe, c3d_data->path_order);
	DDPDUMP("  c3dlut_updated=%d, has_set_1dlut=%d\n",
		c3d_data->c3dlut_updated, c3d_data->has_set_1dlut);
	DDPDUMP("  c3d_clock_ref=%d, c3d_force_sram_apb=%d\n",
		atomic_read(&c3d_data->c3d_clock_ref),
		atomic_read(&c3d_data->c3d_force_sram_apb));
	DDPDUMP("  set_partial_update=%u, roi_height=%u\n",
		c3d_data->set_partial_update, c3d_data->roi_height);
	DDPDUMP("  bin_num=%d, c3dlut_size=%d, lut_bit=%d\n",
		c3d_data->bin_num, c3d_data->c3dlut_size, c3d_data->lut_bit);
	DDPDUMP("  sram_start_addr=%d, sram_end_addr=%d\n",
		c3d_data->sram_start_addr, c3d_data->sram_end_addr);
	DDPDUMP("  auto_flip=%u\n", c3d_data->auto_flip);

	if (primary_data) {
		DDPDUMP("--- C3D Primary Data (SW State) ---\n");
		DDPDUMP("  relay_state=0x%x\n", primary_data->relay_state);
		DDPDUMP("  set_lut_flag=%d, c3d_reg_valid=0x%x\n",
			primary_data->set_lut_flag, primary_data->c3d_reg_valid);
		DDPDUMP("  update_sram_ignore=%d, skip_update_sram=%d\n",
			primary_data->update_sram_ignore, primary_data->skip_update_sram);
		DDPDUMP("  c3d_sram_hw_init=%d\n",
			atomic_read(&primary_data->c3d_sram_hw_init));
		DDPDUMP("  pkt_async_flush=%d\n",
			atomic_read(&primary_data->pkt_async_flush));
		DDPDUMP("  dirty_flag=0x%x\n", primary_data->dirty_flag);
	}

	if (!primary_data->adl_client.pq_adl) {
		sram_cfg_backup = readl(comp->regs + C3D_SRAM_CFG);
		DDPDUMP("C3D_SRAM_CFG=0x%08x (backup)\n", sram_cfg_backup);

		value = sram_cfg_backup | (0xF << 4);
		writel(value, comp->regs + C3D_SRAM_CFG);
		DDPDUMP("C3D_SRAM_CFG=0x%08x (auto flip disabled)\n", value);
		need_restore_sram_cfg = true;
	} else {
		DDPDUMP("C3D_SRAM_CFG: keep auto flip enabled (ADL mode)\n");
	}

	value = readl(comp->regs + C3D_SRAM_STATUS);
	DDPDUMP("C3D_SRAM_STATUS=0x%08x\n", value);
	value = readl(comp->regs + C3D_SRAM_PINGPONG);
	DDPDUMP("C3D_SRAM_PINGPONG=0x%08x\n", value);

	disp_c3d_dump_3dlut_sram(comp, dump_size);

	if (need_restore_sram_cfg) {
		writel(sram_cfg_backup, comp->regs + C3D_SRAM_CFG);
		DDPDUMP("C3D_SRAM_CFG=0x%08x (restored)\n", sram_cfg_backup);
	}

	DDPDUMP("====== C3D%d Dump End ======\n", comp->id);
}

static int disp_c3d_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct mtk_disp_c3d *priv;
	enum mtk_ddp_comp_id comp_id;
	int ret = -1;

	pr_notice("%s+\n", __func__);

	priv = devm_kzalloc(dev, sizeof(*priv), GFP_KERNEL);
	if (priv == NULL)
		goto error_dev_init;

	priv->primary_data = kzalloc(sizeof(*priv->primary_data), GFP_KERNEL);
	if (priv->primary_data == NULL) {
		ret = -ENOMEM;
		PQPR_ERR("Failed to alloc primary_data %d\n", ret);
		goto error_dev_init;
	}

	comp_id = mtk_ddp_comp_get_id(dev->of_node, MTK_DISP_C3D);
	if ((int)comp_id < 0) {
		PQPR_ERR("Failed to identify by alias: %d\n", comp_id);
		goto error_primary;
	}

	ret = mtk_ddp_comp_init(dev, dev->of_node, &priv->ddp_comp, comp_id,
				&mtk_disp_c3d_funcs);
	if (ret != 0) {
		PQPR_ERR("Failed to initialize component: %d\n", ret);
		goto error_primary;
	}

	priv->data = of_device_get_match_data(dev);
	platform_set_drvdata(pdev, priv);

	mtk_ddp_comp_pm_enable(&priv->ddp_comp);
	disp_c3d_get_property(&priv->ddp_comp, dev->of_node);

	ret = component_add(dev, &mtk_disp_c3d_component_ops);
	if (ret != 0) {
		dev_err(dev, "Failed to add component: %d\n", ret);
		mtk_ddp_comp_pm_disable(&priv->ddp_comp);
	}
	DDPMSG("%s- %d\n", __func__, comp_id);

error_primary:
	if (ret < 0)
		kfree(priv->primary_data);
error_dev_init:
	if (ret < 0)
		devm_kfree(dev, priv);

	return ret;
}

static void disp_c3d_remove(struct platform_device *pdev)
{
	struct mtk_disp_c3d *priv = dev_get_drvdata(&pdev->dev);

	pr_notice("%s+\n", __func__);
	component_del(&pdev->dev, &mtk_disp_c3d_component_ops);
	mtk_ddp_comp_pm_disable(&priv->ddp_comp);
	pr_notice("%s-\n", __func__);
}

static const struct mtk_disp_c3d_data mt6983_c3d_driver_data = {
	.support_shadow = false,
	.need_bypass_shadow = true,
	.def_bin_num = 17,
	.def_sram_start_addr = 0,
	.def_sram_end_addr = 19648,
	.disable_sram_auto_inc = true,
};

static const struct mtk_disp_c3d_data mt6895_c3d_driver_data = {
	.support_shadow = false,
	.need_bypass_shadow = true,
	.def_bin_num = 17,
	.def_sram_start_addr = 0,
	.def_sram_end_addr = 19648,
	.disable_sram_auto_inc = true,
};

static const struct mtk_disp_c3d_data mt6879_c3d_driver_data = {
	.support_shadow = false,
	.need_bypass_shadow = true,
	.def_bin_num = 9,
	.def_sram_start_addr = 0,
	.def_sram_end_addr = 2912,
	.disable_sram_auto_inc = true,
};

static const struct mtk_disp_c3d_data mt6985_c3d_driver_data = {
	.support_shadow = false,
	.need_bypass_shadow = true,
	.def_bin_num = 17,
	.def_sram_start_addr = 0,
	.def_sram_end_addr = 19648,
	.disable_sram_auto_inc = true,
};

static const struct mtk_disp_c3d_data mt6897_c3d_driver_data = {
	.support_shadow = false,
	.need_bypass_shadow = true,
	.def_bin_num = 17,
	.def_sram_start_addr = 0,
	.def_sram_end_addr = 19648,
};

static const struct mtk_disp_c3d_data mt6886_c3d_driver_data = {
	.support_shadow = false,
	.need_bypass_shadow = true,
	.def_bin_num = 17,
	.def_sram_start_addr = 0,
	.def_sram_end_addr = 19648,
	.disable_sram_auto_inc = true,
};

static const struct mtk_disp_c3d_data mt6989_c3d_driver_data = {
	.support_shadow = false,
	.need_bypass_shadow = true,
	.def_bin_num = 17,
	.def_sram_start_addr = 0,
	.def_sram_end_addr = 19648,
};

static const struct mtk_disp_c3d_data mt6878_c3d_driver_data = {
	.support_shadow = false,
	.need_bypass_shadow = true,
	.def_bin_num = 9,
	.def_sram_start_addr = 0,
	.def_sram_end_addr = 2912,
};

static const struct mtk_disp_c3d_data mt6991_c3d_driver_data = {
	.support_shadow = false,
	.need_bypass_shadow = true,
	.def_bin_num = 17,
	.def_sram_start_addr = 0,
	.def_sram_end_addr = 19648,
};

static const struct mtk_disp_c3d_data mt6993_c3d_driver_data = {
	.support_shadow = false,
	.need_bypass_shadow = true,
	.def_bin_num = 17,
	.def_sram_start_addr = 0,
	.def_sram_end_addr = 19648,
};

static const struct mtk_disp_c3d_data mt6995_c3d_driver_data = {
	.support_shadow = false,
	.need_bypass_shadow = true,
	.support_adl = true,
	.def_bin_num = 17,
	.def_sram_start_addr = 0,
	.def_sram_end_addr = 19648,
};

static const struct of_device_id mtk_disp_c3d_driver_dt_match[] = {
	{ .compatible = "mediatek,mt6983-disp-c3d",
	  .data = &mt6983_c3d_driver_data},
	{ .compatible = "mediatek,mt6895-disp-c3d",
	  .data = &mt6895_c3d_driver_data},
	{ .compatible = "mediatek,mt6879-disp-c3d",
	  .data = &mt6879_c3d_driver_data},
	{ .compatible = "mediatek,mt6985-disp-c3d",
	  .data = &mt6985_c3d_driver_data},
	{ .compatible = "mediatek,mt6886-disp-c3d",
	  .data = &mt6886_c3d_driver_data},
	{ .compatible = "mediatek,mt6897-disp-c3d",
	  .data = &mt6897_c3d_driver_data},
	{ .compatible = "mediatek,mt6989-disp-c3d",
	  .data = &mt6989_c3d_driver_data},
	{ .compatible = "mediatek,mt6878-disp-c3d",
	  .data = &mt6878_c3d_driver_data},
	{ .compatible = "mediatek,mt6991-disp-c3d",
	  .data = &mt6991_c3d_driver_data},
	{ .compatible = "mediatek,mt6993-disp-c3d",
	  .data = &mt6993_c3d_driver_data},
	{ .compatible = "mediatek,mt6995-disp-c3d",
	  .data = &mt6995_c3d_driver_data},
	{},
};

MODULE_DEVICE_TABLE(of, mtk_disp_c3d_driver_dt_match);

struct platform_driver mtk_disp_c3d_driver = {
	.probe = disp_c3d_probe,
	.remove = disp_c3d_remove,
	.driver = {
			.name = "mediatek-disp-c3d",
			.owner = THIS_MODULE,
			.of_match_table = mtk_disp_c3d_driver_dt_match,
		},
};

static int g_c3d_debug_comp;
void disp_c3d_debug(struct drm_crtc *crtc, const char *opt)
{
	struct mtk_ddp_comp *comp;
	struct mtk_disp_c3d *c3d_data;
	struct cmdq_reuse *reuse;
	u32 sram_offset;

	if (g_c3d_debug_comp)
		comp = mtk_ddp_comp_last_in_cur_crtc_path(to_mtk_crtc(crtc), MTK_DISP_C3D);
	else
		comp = mtk_ddp_comp_sel_in_cur_crtc_path(to_mtk_crtc(crtc), MTK_DISP_C3D, 0);

	c3d_data = comp_to_c3d(comp);

	pr_notice("[C3D debug]: %s\n", opt);
	if (strncmp(opt, "flow_log:", 9) == 0) {
		debug_flow_log = strncmp(opt + 9, "1", 1) == 0;
		pr_notice("[C3D debug] debug_flow_log = %d\n", debug_flow_log);
	} else if (strncmp(opt, "api_log:", 8) == 0) {
		debug_api_log = strncmp(opt + 8, "1", 1) == 0;
		pr_notice("[C3D debug] debug_api_log = %d\n", debug_api_log);
	} else if (strncmp(opt, "debug_comp:", 11) == 0) {
		g_c3d_debug_comp = strncmp(opt + 11, "1", 1) == 0;
		pr_notice("[C3D debug] debug_comp = %d\n", g_c3d_debug_comp);
	} else if (strncmp(opt, "pq_adl:", 7) == 0) {
		unsigned int pq_adl;

		pq_adl = strncmp(opt + 7, "1", 1) == 0;
		c3d_data->primary_data->adl_client.pq_adl = pq_adl;
		pr_notice("[C3D debug] pq_adl = %d\n", pq_adl);
	} else if (strncmp(opt, "dump_3dlut_tbl", 14) == 0) {
		pr_notice("[C3D dump] %s\n", opt);
		disp_c3d_dump_3dlut_tbl(comp);
	} else if (strncmp(opt, "dump_3dlut_sram", 15) == 0) {
		pr_notice("[C3D dump] %s\n", opt);
		disp_c3d_dump_3dlut_sram(comp, 0);
	} else if (strncmp(opt, "dump_3dlut_adl", 14) == 0) {
		pr_notice("[C3D dump] %s\n", opt);
		disp_c3d_dump_3dlut(comp, true);
	} else if (strncmp(opt, "dump_3dlut_dram", 15) == 0) {
		pr_notice("[C3D dump] %s\n", opt);
		disp_c3d_dump_3dlut(comp, false);
	} else if (strncmp(opt, "debugdump:", 10) == 0) {
		pr_notice("[C3D debug] debug_flow_log = %d\n", debug_flow_log);
		pr_notice("[C3D debug] debug_api_log = %d\n", debug_api_log);
		pr_notice("[C3D debug] debug_comp = %d\n", g_c3d_debug_comp);
	} else if (strncmp(opt, "dump_reuse", 10) == 0) {
		if (!comp) {
			pr_notice("[C3D debug] null pointer!\n");
			return;
		}
		reuse = c3d_data->reuse_c3d[C3D_USERSPACE];
		for (sram_offset = c3d_data->sram_start_addr;
			sram_offset + 4 <= c3d_data->sram_end_addr && sram_offset <= 100;
			sram_offset += 4) {
			DDPMSG("[debug] c3d_sram 0x%x: 0x%x, 0x%x, 0x%x, 0x%x\n",
					sram_offset, reuse[sram_offset + 1].val, reuse[sram_offset + 2].val,
					reuse[sram_offset + 3].val, reuse[sram_offset + 4].val);
		}
	}
}

unsigned int disp_c3d_bypass_info(struct mtk_drm_crtc *mtk_crtc, int num)
{
	struct mtk_ddp_comp *comp;
	struct mtk_disp_c3d *c3d_data_0;
	struct mtk_ddp_comp *comp1;
	struct mtk_disp_c3d *c3d_data_1;
	int c3d_bin_num = 0;

	comp = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_C3D, 0);
	if (!comp) {
		PQPR_ERR("%s, comp is null!\n", __func__);
		return 1;
	}
	c3d_data_0 = comp_to_c3d(comp);
	c3d_bin_num = mtk_crtc->pq_data->c3d_data_per_crtc.bin_num;

	if ((c3d_bin_num & 0xFF) == num )
		return c3d_data_0->primary_data->relay_state != 0 ? 1 : 0;
	else if (((c3d_bin_num >> 16) & 0xFF) == num) {
		comp1 = mtk_ddp_comp_sel_in_cur_crtc_path(mtk_crtc, MTK_DISP_C3D, 1);
		if (!comp1) {
			PQPR_ERR("%s, comp1 is null!\n", __func__);
			return 1;
		}
		c3d_data_1 = comp_to_c3d(comp1);
		return c3d_data_1->primary_data->relay_state != 0 ? 1 : 0;
	}

	return 1;
}
