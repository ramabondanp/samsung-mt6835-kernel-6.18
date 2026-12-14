// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#include <linux/kernel.h>
#include "connfem.h"

/*******************************************************************************
 *				M A C R O S
 ******************************************************************************/
#define MOD_TXPWR_PATH "connfem/cfm_txpwr.cfg"
#define MOD_CAL_PATH   "connfem/cfm_cal.cfg"

#define CFM_GET_FEM_ID(vid, pid) (((unsigned short)(vid) << 8) | (unsigned short)(pid))

/*******************************************************************************
 *				D A T A   T Y P E S
 ******************************************************************************/
struct cfm_tag_header {
	unsigned short type;	/* 0: Module, other: define by module */
	unsigned short len;	 /* Data length (w/o header) */
} __attribute__((packed));

enum cfm_txpwr_type {
	TXPWR_TYPE_MOD = 0,
	TXPWR_TYPE_COMMON,
	TXPWR_TYPE_FEM,
	TXPWR_TYPE_END = 0xFFFF
};

/*******************************************************************************
 *			F U N C T I O N   D E C L A R A T I O N S
 ******************************************************************************/
static int connfem_parse_txpwr(
			const struct connfem_sku *sku,
			const struct firmware *data,
			connfem_mod_cb cb);
static int connfem_parse_cal(
			const struct connfem_sku *sku,
			const struct firmware *data,
			connfem_mod_cb cb);

/*******************************************************************************
 *				P U B L I C   D A T A
 ******************************************************************************/
const struct connfem_mod_ops mod_list[MOD_NUM] = {
	{ MOD_TXPWR_PATH, connfem_parse_txpwr },
	{ MOD_CAL_PATH, connfem_parse_cal },
};

/*******************************************************************************
 *			   P R I V A T E   D A T A
 ******************************************************************************/

/*******************************************************************************
 *				P R I V A T E   F U N C T I O N S
 ******************************************************************************/
static int connfem_parse_txpwr(
	const struct connfem_sku *sku,
	const struct firmware *fw,
	connfem_mod_cb cb)
{
	const struct connfem_sku_fem_info *pInfo;
	const struct cfm_tag_header *tag;
	const unsigned char *ptr, *end;
	enum cfm_txpwr_type state = TXPWR_TYPE_MOD;
	unsigned short fem_id = 0, fcnt = 0;
	bool is_matched = true, is_skipped = false;
	int ret = 0;

	if (!fw || !cb || !sku) {
		pr_info("%s, input parameter is NULL\n", __func__);
		return -EINVAL;
	}

	ptr = fw->data;
	end = ptr + fw->size;

	/* Parse tags based on state machine */
	while (ptr + sizeof(struct cfm_tag_header) <= end) {
		is_skipped = false;
		is_matched = true;

		tag = (const struct cfm_tag_header *)ptr;
		ptr += sizeof(struct cfm_tag_header);

		if ((ptr + tag->len) > end) {
			pr_info("%s, payload OOB: len(%d)\n", __func__, tag->len);
			return -EINVAL;
		}

		/* State Machine Transition */
		switch (state) {
		case TXPWR_TYPE_MOD:
			if (tag->type != TXPWR_TYPE_MOD) {
				is_matched = false;
				break;
			}

			state = TXPWR_TYPE_COMMON;
			break;

		case TXPWR_TYPE_COMMON:
			if (tag->type != TXPWR_TYPE_COMMON) {
				is_matched = false;
				break;
			}

			state = TXPWR_TYPE_FEM;
			break;

		case TXPWR_TYPE_FEM:
			pInfo = &sku->fem[fcnt].info;
			fem_id = CFM_GET_FEM_ID(pInfo->vid, pInfo->pid);

			if (tag->type == fem_id) {
				fcnt++;
			}
			else {
				is_skipped = true;
				break;
			}

			if (fcnt >= sku->fem_count) {
				state = TXPWR_TYPE_END;
				break;
			}
			break;

		case TXPWR_TYPE_END:
			if (tag->type == TXPWR_TYPE_END) {
				pr_info("%s, end tag(%x) with FEM(%d)\n",
					__func__, TXPWR_TYPE_END, fcnt);
				break;
			}

			is_skipped = true;
			break;

		default:
			pr_info("%s, unsupport state %d\n", __func__, state);
			return -EINVAL;
		}

		pr_info("%s, tag(0x%04x)len(%d)st(%d)match(%d)skip(%d)\n",
			__func__, tag->type, tag->len, state, is_matched, is_skipped);

		if (!is_matched) {
			pr_info("%s, type mismatch: expected 0x%04x, got 0x%04x\n",
				__func__, state, tag->type);
			return -EINVAL;
		}

		if (!is_skipped) {
			ret = cb((unsigned char *)ptr, tag->len);
			if (ret != 0) {
				pr_info("%s, write type 0x%x err\n", __func__, tag->type);
				return ret;
			}
		}

		/* Move to next header */
		ptr += tag->len;
	}

	return 0;
}

static int connfem_parse_cal(
	const struct connfem_sku *sku,
	const struct firmware *fw,
	connfem_mod_cb cb)
{
	if (!fw || !cb) {
		pr_info("%s, input parameter is NULL\n", __func__);
		return -EINVAL;
	}

	return 0;
}
