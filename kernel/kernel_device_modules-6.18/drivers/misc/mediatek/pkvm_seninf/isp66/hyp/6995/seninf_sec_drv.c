// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <pkvm_sys.h>
#include <pkvm_trustzone.h>
#include <seninf_ta.h>

#include "pkvm_seninf_hyp.h"
#include "seninf_tee_reg.h"
#include "seninf_util.h"
#include "seninf_sec_drv.h"

#undef PFX
#define PFX "[seninf_sec_drv]"

#define LOG_MORE 1

SENINF_RETURN seninf_drv_sync_to_pa(void *args)
{
	SENINF_RETURN ret = SENINF_RETURN_SUCCESS;

	return ret;
}

SENINF_RETURN seninf_ta_drv_sync_to_va(void *args)
{
#undef FUNC
#define FUNC "[seninf_ta_drv_sync_to_va]"

	SENINF_SEC_LOG("++");

	TZ_RESULT ret_err = TZ_RESULT_SUCCESS;
#ifdef HW_PORT_NOT_RDY
#else
	uint32_t *preg_va = (uint32_t *)args;

	for (int i = 0;
		i < sizeof(struct Seninf_tee_reg) / sizeof(uint32_t); i++ , preg_va++) {
		ret_err = SECIO_READ(
			gseninf_drv_reg_base[i], gseninf_drv_reg_addr[i], preg_va);
		if (ret_err != TZ_RESULT_SUCCESS) {
		#if LOG_MORE
			SENINF_SEC_LOG("SECIO_READ failed,ret_err/i/io_type/offset:",
				ret_err, i, gseninf_drv_reg_base[i], gseninf_drv_reg_addr[i]);
		#endif
			break;
		}
	}
#endif
	SENINF_SEC_LOG("-- ret_err:", ret_err);

	return ret_err == TZ_RESULT_SUCCESS ?
		SENINF_RETURN_SUCCESS :SENINF_RETURN_ERROR;
}

SENINF_RETURN seninf_ta_drv_checkpipe(SENINF_RETURN auth_reuslt)
{
#undef FUNC
#define FUNC "[seninf_ta_drv_checkpipe]"

	SENINF_SEC_LOG("++");

	TZ_RESULT ret_err = TZ_RESULT_SUCCESS;
#ifdef HW_PORT_NOT_RDY
#else
	int value = 0;
	int i = 0;

	if (auth_reuslt != SENINF_RETURN_SUCCESS) {
		SENINF_SEC_LOG("check pipe fail,lock seninf mux!auth_reuslt:", auth_reuslt);

		for (i = 0; i < sizeof(struct Seninf_tee_reg)/sizeof(uint32_t); i++) {
			value = 0;
			ret_err |= SECIO_READ(gseninf_drv_reg_base[i], gseninf_drv_reg_addr[i], &value);
			if (ret_err != TZ_RESULT_SUCCESS) {
			#if LOG_MORE
				SENINF_SEC_LOG("SECIO_READ failed,ret_err/i/io_type/offset:",
					ret_err, i, gseninf_drv_reg_base[i], gseninf_drv_reg_addr[i]);
			#endif
				return SENINF_RETURN_ERROR;
			} else {
			#if LOG_MORE
				SENINF_SEC_LOG("read done start disable,ret_err/i/value:",
					ret_err, i, value);
			#endif
			}
			ret_err |= SECIO_WRITE(gseninf_drv_reg_base[i], gseninf_drv_reg_addr[i], 0);
			if (ret_err != TZ_RESULT_SUCCESS) {
			#if LOG_MORE
				SENINF_SEC_LOG("SECIO_WRITE failed,ret_err/i/io_type/offset:",
					ret_err, i, gseninf_drv_reg_base[i], gseninf_drv_reg_addr[i]);
			#endif
				return SENINF_RETURN_ERROR;
			} else {
			#if LOG_MORE
				SENINF_SEC_LOG("disable done,ret_err/i/value:",
					ret_err, i, value);
			#endif
			}
		}
	} else {
		SENINF_SEC_LOG("check pipe pass,auth_reuslt:", auth_reuslt);

		for (i = 0; i < sizeof(struct Seninf_tee_reg)/sizeof(uint32_t); i++) {
			value = 0;
			ret_err |= SECIO_READ(gseninf_drv_reg_base[i], gseninf_drv_reg_addr[i], &value);
			if (ret_err != TZ_RESULT_SUCCESS) {
			#if LOG_MORE
				SENINF_SEC_LOG("SECIO_READ failed,ret_err/i/io_type/offset:",
					ret_err, i, gseninf_drv_reg_base[i], gseninf_drv_reg_addr[i]);
			#endif
				return SENINF_RETURN_ERROR;
			} else {
			#if LOG_MORE
				SENINF_SEC_LOG("read done,ret_err/i/value:",
					ret_err, i, value);
			#endif
			}
		}
	}
#endif
	SENINF_SEC_LOG("--");

	return ret_err;
}

SENINF_RETURN seninf_ta_drv_free(void *args)
{
#undef FUNC
#define FUNC "[seninf_ta_drv_free]"

	SENINF_SEC_LOG("++");

	TZ_RESULT ret_err = TZ_RESULT_SUCCESS;
#ifdef HW_PORT_NOT_RDY
#else
	uint32_t value = 0;
	int i = 0;

	for (i = 0; i < sizeof(struct Seninf_tee_reg)/sizeof(uint32_t); i++) {
		value = 0;
		ret_err |= SECIO_READ(gseninf_drv_reg_base[i], gseninf_drv_reg_addr[i], &value);
		if (ret_err != TZ_RESULT_SUCCESS) {
		#if LOG_MORE
			SENINF_SEC_LOG("SECIO_READ failed,ret_err/i/io_type/offset:",
				ret_err, i, gseninf_drv_reg_base[i], gseninf_drv_reg_addr[i]);
		#endif
			return SENINF_RETURN_ERROR;
		}
	#if LOG_MORE
		SENINF_SEC_LOG("read done,ret_err/i/value:", ret_err, i, value);
	#endif
	}
#endif
	SENINF_SEC_LOG("--");

	return ret_err;
}
