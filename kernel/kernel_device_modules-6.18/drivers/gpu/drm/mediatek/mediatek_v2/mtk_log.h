/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#ifndef __MTKFB_LOG_H
#define __MTKFB_LOG_H

/* Do not expose mtk_log.h in public headers, since it introduces dependencies on mme headers.
 * For example, if mtk_drm_crtc.h includes mtk_log.h, any module (e.g., XXX.ko) that includes
 * mtk_drm_crtc.h will be forced to add mme headers to its Makefile, even if it does not use mtk_log.
 */
#ifndef __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#error "mtk_log.h should only be included from .c file"
#endif

#include <linux/kernel.h>
#include <linux/sched/clock.h>

#if IS_ENABLED(CONFIG_MTK_AEE_FEATURE)
#include <aee.h>
#endif

#if IS_ENABLED(CONFIG_MTK_MME_SUPPORT)
#define MME_NOT_ALLOW_RUNTIME_EXTEND_LOG 1
#include "mmevent_function.h"
#endif

extern unsigned long long mutex_time_start;
extern unsigned long long mutex_time_end;
extern long long mutex_time_period;
extern const char *mutex_locker;
extern unsigned int g_trace_log;

#ifndef DRM_TRACE_ID
#define DRM_TRACE_ID "2147418112" //0x7FFF0000
#endif
extern void mtk_drm_print_trace(char *fmt, ...);
extern int mtk_vidle_power_keep(void);
extern void mtk_vidle_power_release(void);

#define mtk_drm_trace_tag_begin(fmt, args...) do { \
	if (g_trace_log) { \
		mtk_drm_print_trace( \
			"B|"DRM_TRACE_ID"|"fmt"\n", ##args); \
	} \
} while (0)

#define mtk_drm_trace_tag_end(fmt, args...) do { \
	if (g_trace_log) { \
		mtk_drm_print_trace( \
			"E|"DRM_TRACE_ID"|"fmt"\n", ##args); \
	} \
} while (0)

enum DPREC_LOGGER_PR_TYPE {
	DPREC_LOGGER_ERROR,
	DPREC_LOGGER_FENCE,
	DPREC_LOGGER_DEBUG,
	DPREC_LOGGER_DUMP,
	// STATUS log buffer is for snapshot dbg log,
	// do not print to this log buffer
	DPREC_LOGGER_STATUS,
	DPREC_LOGGER_EXT_C3D,
	DPREC_LOGGER_EXT_AAL,
	DPREC_LOGGER_EXT_DBGTP,
	DPREC_LOGGER_PR_NUM
};

#if IS_ENABLED(CONFIG_MTK_MME_SUPPORT)
#define MME_TYPE_ERROR     MME_BUFFER_INDEX_0
#define MME_TYPE_FENCE     MME_BUFFER_INDEX_1
#define MME_TYPE_DEBUG     MME_BUFFER_INDEX_2
#define MME_TYPE_DUMP      MME_BUFFER_INDEX_3
#define MME_TYPE_STATUS    MME_BUFFER_INDEX_4
#define MME_TYPE_EXT_C3D   MME_BUFFER_INDEX_5
#define MME_TYPE_EXT_AAL   MME_BUFFER_INDEX_6
#define MME_TYPE_EXT_DBGTP MME_BUFFER_INDEX_7
#else
#define MME_TYPE_ERROR     0
#define MME_TYPE_FENCE     0
#define MME_TYPE_DEBUG     0
#define MME_TYPE_DUMP      0
#define MME_TYPE_STATUS    0
#define MME_TYPE_EXT_C3D   0
#define MME_TYPE_EXT_AAL   0
#define MME_TYPE_EXT_DBGTP 0
#define MME_EXTEND_ERROR   0
#define MME_EXTEND_WARN    0
#define MME_EXTEND_INFO    0
#define MME_EXTEND_DEBUG   0
#define MME_LOG            0
#define MME_ERROR          0
#define MME_WARN           0
#define MME_INFO           0
#define MME_DEBUG          0
#endif

enum DPREC_LOGGER_MODE : uint32_t {
	DPREC_LOGGER_MTKFB = 0,
	DPREC_LOGGER_BOTH = 1,
	DPREC_LOGGER_MME = 2,
};

int mtk_dprec_logger_pr(unsigned int type, char *fmt, ...);

// LOG_FUNC_1 ======================================================================================
#define LOG_FUNC_1(pr_func, prefix, fmt, arg...) \
	pr_func(prefix "[%s line:%d]" pr_fmt(fmt), __func__, __LINE__, ##arg)

#define DDPFUNC(fmt, arg...) \
	LOG_FUNC_1(pr_info, "[DISP]", fmt, ##arg)

// LOG_FUNC_2 ======================================================================================
#if IS_ENABLED(CONFIG_MTK_MME_SUPPORT)
#if defined(DISP_PHASE_OUT_MTKFB) && defined(THIS_FILE_PHASE_OUT_MTKFB)
#define LOG_FUNC_2(pr_func, mme_func, prefix, mtkfb_type, mme_type, fmt, arg...) \
	do { \
		switch (g_logger_mode) { \
		case DPREC_LOGGER_MTKFB: \
			mtk_dprec_logger_pr(mtkfb_type, fmt, ##arg); \
			break; \
		case DPREC_LOGGER_BOTH: \
		case DPREC_LOGGER_MME: \
			mme_func(MME_MODULE_DISP, mme_type, fmt, ##arg); \
			break; \
		}; \
		pr_func(prefix pr_fmt(fmt), ##arg); \
	} while (0)
#else
#define LOG_FUNC_2(pr_func, mme_func, prefix, mtkfb_type, mme_type, fmt, arg...) \
	do { \
		switch (g_logger_mode) { \
		case DPREC_LOGGER_MTKFB: \
			mtk_dprec_logger_pr(mtkfb_type, fmt, ##arg); \
			break; \
		case DPREC_LOGGER_BOTH: \
			mtk_dprec_logger_pr(mtkfb_type, fmt, ##arg); \
			mme_func(MME_MODULE_DISP, mme_type, fmt, ##arg); \
			break; \
		case DPREC_LOGGER_MME: \
			mme_func(MME_MODULE_DISP, mme_type, fmt, ##arg); \
			break; \
		}; \
		pr_func(prefix pr_fmt(fmt), ##arg); \
	} while (0)
#endif
#else
#define LOG_FUNC_2(pr_func, mme_func, prefix, mtkfb_type, mme_type, fmt, arg...) \
	do { \
		mtk_dprec_logger_pr(mtkfb_type, fmt, ##arg); \
		pr_func(prefix pr_fmt(fmt), ##arg); \
	} while (0)
#endif

#define DDPPR_ERR(fmt, arg...) \
	LOG_FUNC_2(pr_err, MME_INFO, "[DISP][E]", DPREC_LOGGER_ERROR, MME_TYPE_ERROR, \
			fmt, ##arg)

#define PQPR_ERR(fmt, arg...) \
	LOG_FUNC_2(pr_err, MME_INFO, "[DISP][E][PQ]", DPREC_LOGGER_ERROR, MME_TYPE_ERROR, \
			fmt, ##arg)

#define PCPR_ERR(fmt, arg...) \
	LOG_FUNC_2(pr_err, MME_INFO, "[DISP][E][PC]", DPREC_LOGGER_ERROR, MME_TYPE_ERROR, \
			fmt, ##arg)

#define DDPMSG(fmt, arg...) \
	LOG_FUNC_2(pr_info, MME_INFO, "[DISP]", DPREC_LOGGER_DEBUG, MME_TYPE_DEBUG, \
			fmt, ##arg)

#define DDP_EXTEND_MSG(fmt, arg...) \
	LOG_FUNC_2(pr_info, MME_EXTEND_INFO, "[DISP]", DPREC_LOGGER_DEBUG, MME_TYPE_DEBUG, \
			fmt, ##arg)

// LOG_FUNC_3 =======================================================================================
#if IS_ENABLED(CONFIG_MTK_MME_SUPPORT)
#if defined(DISP_PHASE_OUT_MTKFB) && defined(THIS_FILE_PHASE_OUT_MTKFB)
#define LOG_FUNC_3(pr_func, mme_func, prefix, mtkfb_type, mme_type, pr_opt, fmt, arg...) \
	do { \
		switch (g_logger_mode) { \
		case DPREC_LOGGER_MTKFB: \
			mtk_dprec_logger_pr(mtkfb_type, fmt, ##arg); \
			break; \
		case DPREC_LOGGER_BOTH: \
		case DPREC_LOGGER_MME: \
			mme_func(MME_MODULE_DISP, mme_type, fmt, ##arg); \
			break; \
		}; \
		if (pr_opt) \
			pr_func(prefix pr_fmt(fmt), ##arg); \
	} while (0)
#else
#define LOG_FUNC_3(pr_func, mme_func, prefix, mtkfb_type, mme_type, pr_opt, fmt, arg...) \
	do { \
		switch (g_logger_mode) { \
		case DPREC_LOGGER_MTKFB: \
			mtk_dprec_logger_pr(mtkfb_type, fmt, ##arg); \
			break; \
		case DPREC_LOGGER_BOTH: \
			mtk_dprec_logger_pr(mtkfb_type, fmt, ##arg); \
			mme_func(MME_MODULE_DISP, mme_type, fmt, ##arg); \
			break; \
		case DPREC_LOGGER_MME: \
			mme_func(MME_MODULE_DISP, mme_type, fmt, ##arg); \
			break; \
		}; \
		if (pr_opt) \
			pr_func(prefix pr_fmt(fmt), ##arg); \
	} while (0)
#endif
#else
#define LOG_FUNC_3(pr_func, mme_func, prefix, mtkfb_type, mme_type, pr_opt, fmt, arg...) \
	do { \
		mtk_dprec_logger_pr(mtkfb_type, fmt, ##arg); \
		if (pr_opt) \
			pr_func(prefix pr_fmt(fmt), ##arg); \
	} while (0)
#endif

#define DDPFENCE(fmt, arg...) \
	LOG_FUNC_3(pr_info, MME_INFO, "[DISP]", DPREC_LOGGER_FENCE, MME_TYPE_FENCE, \
			g_fence_log, fmt, ##arg)

#define DDPINFO(fmt, arg...) \
	LOG_FUNC_3(pr_info, MME_INFO, "[DISP]", DPREC_LOGGER_DEBUG, MME_TYPE_DEBUG, \
			g_mobile_log, fmt, ##arg)

#define DDP_DUMP_PROP(fmt, arg...) \
	LOG_FUNC_3(pr_info, MME_INFO, "[DISP]", DPREC_LOGGER_DEBUG, MME_TYPE_DEBUG, \
			g_dump_prop_log, fmt, ##arg)

#define DDPDUMP(fmt, arg...) \
	LOG_FUNC_3(pr_info, MME_EXTEND_INFO, "[DISP]", DPREC_LOGGER_DUMP, MME_TYPE_DUMP, \
			g_mobile_log, fmt, ##arg)

#define DDPBIF(fmt, arg...) \
	LOG_FUNC_3(pr_info, MME_INFO, "[DISP][BIF]", DPREC_LOGGER_DEBUG, MME_TYPE_DEBUG, \
			g_bif_log || g_mobile_log, fmt, ##arg)

#define DDPEXT_C3D(fmt, arg...) \
	LOG_FUNC_3(pr_info, MME_INFO, "[DISP][C3D]", DPREC_LOGGER_EXT_C3D, MME_TYPE_EXT_C3D, \
			g_dummy_pr_log, fmt, ##arg)

#define DDPEXT_AAL(fmt, arg...) \
	LOG_FUNC_3(pr_info, MME_INFO, "[DISP][AAL]", DPREC_LOGGER_EXT_AAL, MME_TYPE_EXT_AAL, \
			g_dummy_pr_log, fmt, ##arg)

#define DDPEXT_DBGTP(fmt, arg...) \
	LOG_FUNC_3(pr_info, MME_INFO, "[DISP][DBGTP]", DPREC_LOGGER_EXT_DBGTP, MME_TYPE_EXT_DBGTP, \
			g_dbgtp_log, fmt, ##arg)

// LOG_FUNC_4 =======================================================================================
#if IS_ENABLED(CONFIG_MTK_MME_SUPPORT)
#if defined(DISP_PHASE_OUT_MTKFB) && defined(THIS_FILE_PHASE_OUT_MTKFB)
#define LOG_FUNC_4(pr_func, mme_func, prefix, mtkfb_type, mme_type, pr_opt, dbg_opt, fmt, arg...) \
	do { \
		if (dbg_opt) { \
			switch (g_logger_mode) { \
			case DPREC_LOGGER_MTKFB: \
				mtk_dprec_logger_pr(mtkfb_type, fmt, ##arg); \
				break; \
			case DPREC_LOGGER_BOTH: \
			case DPREC_LOGGER_MME: \
				mme_func(MME_MODULE_DISP, mme_type, fmt, ##arg); \
				break; \
			}; \
			if (pr_opt) \
				pr_func(prefix pr_fmt(fmt), ##arg); \
		} \
	} while (0)
#else
#define LOG_FUNC_4(pr_func, mme_func, prefix, mtkfb_type, mme_type, pr_opt, dbg_opt, fmt, arg...) \
	do { \
		if (dbg_opt) { \
			switch (g_logger_mode) { \
			case DPREC_LOGGER_MTKFB: \
				mtk_dprec_logger_pr(mtkfb_type, fmt, ##arg); \
				break; \
			case DPREC_LOGGER_BOTH: \
				mtk_dprec_logger_pr(mtkfb_type, fmt, ##arg); \
				mme_func(MME_MODULE_DISP, mme_type, fmt, ##arg); \
				break; \
			case DPREC_LOGGER_MME: \
				mme_func(MME_MODULE_DISP, mme_type, fmt, ##arg); \
				break; \
			}; \
			if (pr_opt) \
				pr_func(prefix pr_fmt(fmt), ##arg); \
		} \
	} while (0)
#endif
#else
#define LOG_FUNC_4(pr_func, mme_func, prefix, mtkfb_type, mme_type, pr_opt, dbg_opt, fmt, arg...) \
	do { \
		if (dbg_opt) { \
			mtk_dprec_logger_pr(mtkfb_type, fmt, ##arg); \
			if (pr_opt) \
				pr_func(prefix pr_fmt(fmt), ##arg); \
		} \
	} while (0)
#endif

#define DDPDBG(fmt, arg...) \
	LOG_FUNC_4(pr_info, MME_INFO, "[DISP]", DPREC_LOGGER_DEBUG, MME_TYPE_DEBUG, \
			g_mobile_log, g_detail_log, fmt, ##arg)

#define DDP_PROFILE(fmt, arg...) \
	LOG_FUNC_4(pr_info, MME_INFO, "[DISP]", DPREC_LOGGER_DEBUG, MME_TYPE_DEBUG, \
			g_mobile_log, g_profile_log, fmt, ##arg)

#define DDPIRQ(fmt, arg...) \
	LOG_FUNC_4(pr_info, MME_INFO, "[DISP]", DPREC_LOGGER_DEBUG, MME_TYPE_DEBUG, \
			g_dummy_pr_log, g_irq_log, fmt, ##arg)

#define DDPDBG_BWM(fmt, arg...) \
	LOG_FUNC_4(pr_info, MME_INFO, "[DISP][BWM]", DPREC_LOGGER_DEBUG, MME_TYPE_DEBUG, \
			g_mobile_log, g_ovl_bwm_debug, fmt, ##arg)

#define DDPQOS(fmt, arg...) \
	LOG_FUNC_4(pr_info, MME_INFO, "[DISP][QOS]", DPREC_LOGGER_DEBUG, MME_TYPE_DEBUG, \
			g_mobile_log, g_qos_log || g_detail_log, fmt, ##arg)

// LOG_FUNC_5 ======================================================================================
#define LOG_FUNC_5(pr_func, prefix, pr_opt, fmt, arg...) \
	do { \
		if (pr_opt) \
			pr_func(prefix "[%s line:%d]" pr_fmt(fmt), __func__, __LINE__, ##arg); \
	} while (0)

#define DDPDSI_CMD(fmt, arg...) \
	LOG_FUNC_5(pr_info, "[DISP][CMD]", g_dsi_cmd_v2_log, fmt, ##arg)

#define DDPDSI_R_CMD(fmt, arg...) \
	LOG_FUNC_5(pr_info, "[DISP][CMD_R]", g_dsi_cmd_v2_r_log, fmt, ##arg)

// ======================================================================================

#define DDP_COMMIT_LOCK(lock, name, line)                                       \
	do {                                                                   \
		DDPINFO("CM_LOCK:%s[%d] +\n", name, line);		   \
		DRM_MMP_EVENT_START(mutex_lock, (unsigned long)lock,	   \
				line);	   \
		mtk_drm_trace_tag_begin("CM_LOCK_%s", name);	\
		mutex_lock(lock);		   \
		mutex_time_start = sched_clock();		   \
		mutex_locker = name;		   \
	} while (0)

#define DDP_COMMIT_UNLOCK(lock, name, line)                                     \
	do {                                                                   \
		mutex_locker = NULL;		   \
		mutex_time_end = sched_clock();		   \
		mutex_time_period = mutex_time_end - mutex_time_start;   \
		if (mutex_time_period > 1000000000) {		   \
			DDPPR_ERR("CM_ULOCK:%s[%d] timeout:<%lld ns>!\n",   \
				name, line, mutex_time_period);		   \
			DRM_MMP_MARK(mutex_lock,		   \
				(unsigned long)mutex_time_period, 0);   \
			dump_stack();		   \
		}		   \
		mutex_unlock(lock);		   \
		DRM_MMP_EVENT_END(mutex_lock, (unsigned long)lock,	   \
			line);	   \
		mtk_drm_trace_tag_end("CM_ULOCK%s", name);	\
		DDPINFO("CM_ULOCK:%s[%d] -\n", name, line);		   \
	} while (0)

#define DDP_MUTEX_LOCK(lock, name, line)                                       \
	do {                                                                   \
		DDPINFO("M_LOCK:%s[%d] +\n", name, line);		   \
		DRM_MMP_EVENT_START(mutex_lock, (unsigned long)lock,	   \
				line);	   \
		mtk_drm_trace_tag_begin("M_LOCK_%s", name);	\
		mutex_lock(lock);		   \
		mtk_vidle_user_power_keep(DISP_VIDLE_USER_CRTC);		\
		mutex_time_start = sched_clock();		   \
		mutex_locker = name;		   \
	} while (0)

#define DDP_MUTEX_UNLOCK(lock, name, line)                                     \
	do {                                                                   \
		mutex_locker = NULL;		   \
		mutex_time_end = sched_clock();		   \
		mutex_time_period = mutex_time_end - mutex_time_start;   \
		if (mutex_time_period > 1000000000) {		   \
			DDPPR_ERR("M_ULOCK:%s[%d] timeout:<%lld ns>!\n",   \
				name, line, mutex_time_period);		   \
			DRM_MMP_MARK(mutex_lock,		   \
				(unsigned long)mutex_time_period, 0);   \
			dump_stack();		   \
		}		   \
		mtk_vidle_user_power_release(DISP_VIDLE_USER_CRTC);			\
		mutex_unlock(lock);		   \
		DRM_MMP_EVENT_END(mutex_lock, (unsigned long)lock,	   \
			line);	   \
		mtk_drm_trace_tag_end("M_LOCK_%s", name);	\
		DDPINFO("M_ULOCK:%s[%d] -\n", name, line);		   \
	} while (0)

#define DDP_MUTEX_LOCK_CONDITION(lock, name, line, con)                                \
	do {                                                                           \
		DDPINFO("M_LOCK:%s[%d] +\n", name, line);                              \
		DRM_MMP_EVENT_START(mutex_lock, (unsigned long)lock, line);            \
		mtk_drm_trace_tag_begin("M_LOCK_%s", name);                            \
		mutex_lock(lock);                                                      \
		if (con)                                                               \
			mtk_vidle_user_power_keep(DISP_VIDLE_USER_CRTC);               \
		mutex_time_start = sched_clock();                                      \
		mutex_locker = name;                                                   \
	} while (0)

#define DDP_MUTEX_UNLOCK_CONDITION(lock, name, line, con)                              \
	do {                                                                           \
		if (con)                                                               \
			mtk_vidle_user_power_release(DISP_VIDLE_USER_CRTC);            \
		mutex_locker = NULL;                                                   \
		mutex_time_end = sched_clock();                                        \
		mutex_time_period = mutex_time_end - mutex_time_start;                 \
		if (unlikely(mutex_time_period > 1000000000)) {                        \
			mutex_unlock(lock);                                            \
			DDPPR_ERR("M_ULOCK:%s[%d] timeout:<%lld ns>!\n",               \
				  name, line, mutex_time_period);                      \
			DRM_MMP_MARK(mutex_lock, (unsigned long)mutex_time_period, 0); \
			dump_stack();                                                  \
		} else                                                                 \
			mutex_unlock(lock);                                            \
		DRM_MMP_EVENT_END(mutex_lock, (unsigned long)lock, line);              \
		mtk_drm_trace_tag_end("M_LOCK_%s", name);                              \
		DDPINFO("M_ULOCK:%s[%d] -\n", name, line);                             \
	} while (0)

#define DDP_MUTEX_LOCK_NESTED(lock, i, name, line)                             \
	do {                                                                   \
		DDPINFO("M_LOCK_NST[%d]:%s[%d] +\n", i, name, line);   \
		mtk_drm_trace_tag_begin("M_LOCK_NST_%s", name);	\
		mutex_lock_nested(lock, i);		   \
		if (i == 0) \
			mtk_vidle_user_power_keep(DISP_VIDLE_USER_NST_LOCK); \
	} while (0)

#define DDP_MUTEX_UNLOCK_NESTED(lock, i, name, line)                           \
	do {                                                                   \
		if (i == 0) \
			mtk_vidle_user_power_release(DISP_VIDLE_USER_NST_LOCK); \
		mutex_unlock(lock);		   \
		mtk_drm_trace_tag_end("M_LOCK_NST_%s", name);	\
		DDPINFO("M_ULOCK_NST[%d]:%s[%d] -\n", i, name, line);	\
	} while (0)

#define DDP_PQ_MUTEX_LOCK(lock, name, line)                                       \
	do {                                                                   \
		DDPINFO("PQ_LOCK:%s[%d] +\n", name, line);		   \
		mtk_drm_trace_tag_begin("PQ_M_LOCK_%s", name);	\
		mutex_lock(lock);		   \
	} while (0)

#define DDP_PQ_MUTEX_UNLOCK(lock, name, line)                                     \
	do {                                                                   \
		mutex_unlock(lock);		   \
		mtk_drm_trace_tag_end("PQ_M_LOCK_%s", name);	\
		DDPINFO("PQ_ULOCK:%s[%d] -\n", name, line);		   \
	} while (0)

#if IS_ENABLED(CONFIG_MTK_AEE_FEATURE)
/* customized aee api will only dump a small number of files */
#define DDPAEE_FATAL(string, args...)						\
	do {									\
		char str[200];							\
		int r;	\
		r = snprintf(str, 199, "DDP:" string, ##args);			\
		if (r < 0) {	\
			pr_err("snprintf error\n");				\
		}	\
		aee_kernel_fatal_api("drivers/gpu/drm/mediatek/mediatek_drm", __LINE__,	\
					DB_OPT_DEFAULT | DB_OPT_FTRACE |	\
					DB_OPT_MMPROFILE_BUFFER,		\
					str, string, ##args);			\
		DDPPR_ERR("[DDP Fatal Error]" string, ##args);			\
	} while (0)

#define DDPAEE_EXCEPTION(string, args...)					\
	do {									\
		char str[200];							\
		int r;	\
		r = snprintf(str, 199, "DDP:" string, ##args);			\
		if (r < 0) {	\
			pr_err("snprintf error\n");				\
		}	\
		aee_kernel_exception_api(__FILE__, __LINE__,			\
					DB_OPT_DEFAULT | DB_OPT_FTRACE |	\
					DB_OPT_MMPROFILE_BUFFER,		\
					str, string, ##args);			\
		DDPPR_ERR("[DDP Error]" string, ##args);			\
	} while (0)

#define DDPAEE	DDPAEE_EXCEPTION

/* TRACE_TOP is keyword for aee dump CSTRACE_BIN or not */
#define DDPAEE_TRACE_TOP(string, args...)					\
	do {									\
		char str[200];							\
		int r;	\
		r = snprintf(str, 199, "[TRACE_TOP]DDP:" string, ##args);	\
		if (r < 0) {	\
			pr_err("snprintf error\n");				\
		}	\
		aee_kernel_exception_api(__FILE__, __LINE__,			\
					DB_OPT_DEFAULT | DB_OPT_FTRACE |	\
					DB_OPT_MMPROFILE_BUFFER,		\
					str, string, ##args);			\
		DDPPR_ERR("[DDP Trace Error]" string, ##args);			\
	} while (0)
#else /* !CONFIG_MTK_AEE_FEATURE */
/* customized aee api will only dump a small number of files */
#define DDPAEE_FATAL(string, args...)                                          \
	do {									\
		char str[200];							\
		int r;	\
		r = snprintf(str, 199, "DDP:" string, ##args);			\
		if (r < 0) {	\
			pr_err("snprintf error\n"); \
		}	\
		pr_err("[DDP Fatal Error]" string, ##args);			\
	} while (0)

#define DDPAEE_EXCEPTION(string, args...)					\
	do {									\
		char str[200];							\
		int r;	\
		r = snprintf(str, 199, "DDP:" string, ##args);			\
		if (r < 0) {	\
			pr_err("snprintf error\n"); \
		}	\
		pr_err("[DDP Error]" string, ##args);				\
	} while (0)

#define DDPAEE	DDPAEE_EXCEPTION

/* TRACE_TOP is keyword for aee dump CSTRACE_BIN or not */
#define DDPAEE_TRACE_TOP(string, args...)					\
	do {									\
		char str[200];							\
		int r;	\
		r = snprintf(str, 199, "[TRACE_TOP]DDP:" string, ##args);	\
		if (r < 0) {	\
			pr_err("snprintf error\n"); \
		}	\
		pr_err("[DDP Trace Error]" string, ##args);			\
	} while (0)
#endif /* CONFIG_MTK_AEE_FEATURE */

extern bool g_dsi_cmd_v2_r_log;
extern bool g_dsi_cmd_v2_log;
extern bool g_mobile_log;
extern bool g_fence_log;
extern bool g_detail_log;
extern bool g_ovl_bwm_debug;
extern bool g_dbgtp_log;
extern bool g_bif_log;
extern bool g_profile_log;
extern bool g_qos_log;
extern bool g_irq_log;
extern bool g_dummy_pr_log;
extern bool g_dump_prop_log;
extern enum DPREC_LOGGER_MODE g_logger_mode;

//TODO: not extern at here
extern bool g_msync_debug;
extern unsigned long long g_pf_time;
extern bool g_gpuc_direct_push;
extern bool g_vidle_apsrc_debug;
extern bool g_dsi_chksum_start;
extern bool g_dsi_chksum_stop;
extern bool g_dsi_chksum_rst_cnt_done;
extern bool g_dsi_self_pat_en;
extern bool g_dsi_self_pat_dis;
extern bool g_dsc_chksum_start;
extern bool g_dsc_chksum_stop;
extern bool g_dsc_mute_enable;
extern bool g_dsc_mute_disable;
extern bool g_dsi1_chksum_start;
extern bool g_dsi1_chksum_stop;
extern bool g_mdp_rdma_chksum_start;
extern bool g_mdp_rdma_chksum_stop;
extern uint32_t g_ovl_bgclr;
extern bool g_y2r_en;
extern unsigned int g_esd_period;
#endif
