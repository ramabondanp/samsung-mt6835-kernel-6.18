// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2019 MediaTek Inc.
 *
 * Author: ChenHung Yang <chenhung.yang@mediatek.com>
 */

#include <linux/of.h>
#include <linux/ktime.h>

#include "mtk-aov-tee.h"
#include "mtk-aov-data.h"
#include "tee_client_api.h"

#define AOV_TEE_UUID {0x0f5eed3c,0x3b5a,0x47af,{0xac,0xca,0x69,0xa8,0x4b,0xf0,0xef,0xaa}}
#define AOV_FR_CMD  1
static struct TEEC_Context aov_tee_context;
static struct TEEC_Session aov_tee_session;
static uint32_t tee_support = 999;

/* Emulate a user and the user_id is 10. */
static const uint32_t aov_fr_user_id = 10;
static DEFINE_MUTEX(session_mutex);

static uint32_t aov_fr_init(void)
{
	uint32_t ret = 0;
	struct TEEC_Operation op;

	memset(&op, 0, sizeof(struct TEEC_Operation));
	op.paramTypes = TEEC_PARAM_TYPES(TEEC_VALUE_INOUT,
					TEEC_NONE, TEEC_NONE, TEEC_NONE);
	ret = TEEC_InvokeCommand(&aov_tee_session, AOV_FR_CMD_INITIALIZE, &op, NULL);
	if (ret != TEEC_SUCCESS) {
		pr_err("%s TEEC_InvokeCommand failed: %#x\n", __func__, ret);
		return ret;
	}
	ret = op.params[0].value.a;
	return ret;
}

static uint32_t aov_fr_release(void)
{
	uint32_t ret = 0;
	struct TEEC_Operation op;

	memset(&op, 0, sizeof(struct TEEC_Operation));
	op.paramTypes = TEEC_PARAM_TYPES(TEEC_VALUE_INOUT,
					TEEC_NONE, TEEC_NONE, TEEC_NONE);
	ret = TEEC_InvokeCommand(&aov_tee_session, AOV_FR_CMD_RELEASE, &op, NULL);
	if (ret != TEEC_SUCCESS) {
		pr_err("%s TEEC_InvokeCommand failed: %#x\n", __func__, ret);
		return ret;
	}
	ret = op.params[0].value.a;
	return ret;
}

static uint32_t aov_fr_set_active_user(uint32_t user_id)
{
	uint32_t ret = 0;
	struct TEEC_Operation op;

	memset(&op, 0, sizeof(struct TEEC_Operation));
	op.paramTypes = TEEC_PARAM_TYPES(TEEC_VALUE_INOUT,
					TEEC_NONE, TEEC_NONE, TEEC_NONE);
	op.params[0].value.a = user_id;
	ret = TEEC_InvokeCommand(&aov_tee_session, AOV_FR_CMD_SET_ACTIVE_USER, &op, NULL);
	if (ret != TEEC_SUCCESS) {
		pr_err("%s TEEC_InvokeCommand failed: %#x\n", __func__, ret);
		return ret;
	}
	ret = op.params[0].value.a;
	return ret;
}

static uint32_t aov_fr_clear_active_user(void)
{
	uint32_t ret = 0;
	struct TEEC_Operation op;

	memset(&op, 0, sizeof(struct TEEC_Operation));
	op.paramTypes = TEEC_PARAM_TYPES(TEEC_VALUE_INOUT,
					TEEC_NONE, TEEC_NONE, TEEC_NONE);
	ret = TEEC_InvokeCommand(&aov_tee_session, AOV_FR_CMD_CLEAR_ACTIVE_USER, &op, NULL);
	if (ret != TEEC_SUCCESS) {
		pr_err("%s TEEC_InvokeCommand failed: %#x\n", __func__, ret);
		return ret;
	}
	ret = op.params[0].value.a;
	return ret;
}

static uint32_t aov_fr_authenticate(uint32_t user_id,
	struct aov_fr_offset *fr_offset, int *recognized)
{
	uint32_t ret = 0;
	struct TEEC_Operation op;

	memset(&op, 0, sizeof(struct TEEC_Operation));
	op.paramTypes = TEEC_PARAM_TYPES(TEEC_VALUE_INOUT,
					TEEC_VALUE_INPUT, TEEC_NONE, TEEC_NONE);
	op.params[0].value.a = user_id;
	op.params[1].value.a = fr_offset->result_offset >> 32;
	op.params[1].value.b = fr_offset->result_offset & 0xffffffff;
	ret = TEEC_InvokeCommand(&aov_tee_session, AOV_FR_CMD_AUTHENTICATE, &op, NULL);
	if (ret != TEEC_SUCCESS) {
		pr_err("%s TEEC_InvokeCommand failed: %#x\n", __func__, ret);
		return ret;
	}
	*recognized = op.params[0].value.b;
	ret = op.params[0].value.a;

	return ret;
}

int aov_mtee_init(struct mtk_aov *device)
{
	uint32_t ret = 0;
	struct device_node *mobicore_node = NULL;

	pr_info("%s ++\n", __func__);

	mobicore_node = of_find_compatible_node(NULL, NULL, "trustonic,mobicore");
	if (!mobicore_node) {
		pr_info("%s find trustonic,mobicore fail! check dts!\n", __func__);
		return 0;
	}
	tee_support = 0;
	ret = of_property_read_u32(mobicore_node, "trustonic,real-drv", &tee_support);
	if (ret || !tee_support) {
		pr_info("%s MobiCore dummy driver, ret=%u, real_drv=%d", __func__, ret, tee_support);
		return 0;
	}

	mutex_lock(&session_mutex);

	if (tee_support) {
		struct TEEC_UUID destination = AOV_TEE_UUID;

		ret = TEEC_InitializeContext(NULL, &aov_tee_context);
		if (ret != TEEC_SUCCESS) {
			pr_err("%s TEEC_InitializeContext failed: %#x\n", __func__, ret);
			goto aov_mtee_init_out;
		}
		ret = TEEC_OpenSession(&aov_tee_context, &aov_tee_session,
				       &destination, TEEC_LOGIN_PUBLIC, NULL, NULL, NULL);
		if (ret != TEEC_SUCCESS) {
			pr_err("%s TEEC_OpenSession failed: %#x\n", __func__, ret);
			TEEC_FinalizeContext(&aov_tee_context);
			goto aov_mtee_init_out;
		}

		ret = aov_fr_init();
		if (ret != 0) {
			pr_info("%s failed to aov_fr_init, ret %u\n", __func__, ret);
			goto aov_mtee_init_out;
		}

		ret = aov_fr_set_active_user(aov_fr_user_id);
		if (ret != 0) {
			pr_info("%s failed to aov_fr_set_active_user, ret %u\n", __func__, ret);
			goto aov_mtee_init_out;
		}
	}

	ret = 0;

aov_mtee_init_out:
	mutex_unlock(&session_mutex);

	return ret;
}

int aov_mtee_notify(struct mtk_aov *device, void *buffer)
{
	uint32_t ret = 0;
	struct aov_fr_offset fr_offset;
	struct fr_info_t *fr_info = (struct fr_info_t *)buffer;
	ktime_t start, end;
	int recognized = 0;

	if (!fr_info) {
		pr_info("%s NULL input\n", __func__);
		return -EINVAL;
	}

	if (fr_info->count == 0) {
		pr_info("%s fr_info_t records are not available\n", __func__);
		return -EINVAL;
	}

	pr_debug("%s fr_info_t count %d\n", __func__, fr_info->count);
	pr_debug("%s fr_info_t 0x%x, 0x%x, 0x%x, 0x%x, 0x%x\n", __func__,
		 fr_info->offset[0], fr_info->offset[1], fr_info->offset[2],
		 fr_info->offset[3], fr_info->offset[4]);

	fr_offset.token = aov_fr_user_id;
	fr_offset.result_offset = (uint64_t)fr_info->offset[0];

	mutex_lock(&session_mutex);

	start = ktime_get();
	if (tee_support)
		ret = aov_fr_authenticate(aov_fr_user_id, &fr_offset, &recognized);
	end = ktime_get();

	mutex_unlock(&session_mutex);

	if (ret != 0) {
		pr_info("%s failed to aov_fr_authenticate, ret %u\n", __func__, ret);
		return ret;
	}
	pr_info("%s Authenticate Time: %lld(ns), recognized(%d)\n", __func__,
		ktime_to_ns(ktime_sub(end, start)), recognized);

	return recognized;
}

int aov_mtee_uninit(struct mtk_aov *aov_dev)
{
	uint32_t ret = 0;

	mutex_lock(&session_mutex);

	if (tee_support) {
		ret = aov_fr_clear_active_user();
		if (ret != 0) {
			pr_info("%s failed to aov_fr_clear_active_user, ret %u\n", __func__, ret);
			goto aov_mtee_uninit_out;
		}

		ret = aov_fr_release();
		if (ret != 0) {
			pr_info("%s failed to aov_fr_release, ret %u\n", __func__, ret);
			goto aov_mtee_uninit_out;
		}

		TEEC_CloseSession(&aov_tee_session);
		TEEC_FinalizeContext(&aov_tee_context);
	}
	ret = 0;
	tee_support = 0;

aov_mtee_uninit_out:
	mutex_unlock(&session_mutex);

	return ret;
}
