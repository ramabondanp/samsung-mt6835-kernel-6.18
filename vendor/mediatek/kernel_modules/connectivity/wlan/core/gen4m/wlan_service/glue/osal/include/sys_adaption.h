/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#ifndef __SYS_ADAPTION_H__
#define __SYS_ADAPTION_H__

#include <linux/spinlock.h>
#include <linux/completion.h>
#include <linux/skbuff.h>
#include <linux/utsname.h>
#include <linux/delay.h>

/*****************************************************************************
 *	Type definition
 *****************************************************************************/
#define s_int8 signed char
#define s_int16 signed short
#define s_int32 signed int
#define s_int64 signed long long
#define u_int8 unsigned char
#define u_int16 unsigned short
#define u_int32 unsigned int
#define u_int64 unsigned long long
#define s_char signed char
#define boolean unsigned char

#ifndef NULL
#define NULL	0
#endif

/*gen4m wlan oid call back function*/
typedef uint32_t (*wlan_oid_handler_t) (void *winfos,
	uint32_t oid_type,
	void *param,
	uint32_t param_len,
	uint32_t *rsp_len,
	void *rsp_data);

/*****************************************************************************
 *	Macro
 *****************************************************************************/
/* Service IP return status */
/* The first byte means module and the second byte means error status */
/* Success */
#define SERV_STATUS_SUCCESS				0x0000

/* Agent module: failure */
#define SERV_STATUS_AGENT_FAIL				0x0100
/* Agent module: invalid null pointer */
#define SERV_STATUS_AGENT_INVALID_NULL_POINTER		0x0101
/* Agent module: invalid band idx */
#define SERV_STATUS_AGENT_INVALID_BANDIDX		0x0102
/* Agent module: invalid length */
#define SERV_STATUS_AGENT_INVALID_LEN			0x0103
/* Agent module: invalid parameter */
#define SERV_STATUS_AGENT_INVALID_PARAM			0x0104
/* Agent module: not supported */
#define SERV_STATUS_AGENT_NOT_SUPPORTED			0x0105

/* Service test module: failure */
#define SERV_STATUS_SERV_TEST_FAIL			0x0200
/* Service test module: invalid null pointer */
#define SERV_STATUS_SERV_TEST_INVALID_NULL_POINTER	0x0201
/* Service test module: invalid band idx */
#define SERV_STATUS_SERV_TEST_INVALID_BANDIDX		0x0202
/* Service test module: invalid length */
#define SERV_STATUS_SERV_TEST_INVALID_LEN		0x0203
/* Service test module: invalid parameter */
#define SERV_STATUS_SERV_TEST_INVALID_PARAM		0x0204
/* Service test module: not supported */
#define SERV_STATUS_SERV_TEST_NOT_SUPPORTED		0x0205

/* Test engine module: failure */
#define SERV_STATUS_ENGINE_FAIL				0x0300
/* Test engine module: invalid null pointer */
#define SERV_STATUS_ENGINE_INVALID_NULL_POINTER		0x0301
/* Test engine module: invalid band idx */
#define SERV_STATUS_ENGINE_INVALID_BANDIDX		0x0302
/* Test engine module: invalid length */
#define SERV_STATUS_ENGINE_INVALID_LEN			0x0303
/* Test engine module: invalid parameter */
#define SERV_STATUS_ENGINE_INVALID_PARAM		0x0304
/* Test engine module: not supported */
#define SERV_STATUS_ENGINE_NOT_SUPPORTED		0x0305

/* Hal test mac module: failure */
#define SERV_STATUS_HAL_MAC_FAIL			0x0400
/* Hal test mac module: invalid padapter */
#define SERV_STATUS_HAL_MAC_INVALID_PAD			0x0401
/* Hal test mac module: invalid null pointer */
#define SERV_STATUS_HAL_MAC_INVALID_NULL_POINTER	0x0402
/* Hal test mac module: invalid band idx */
#define SERV_STATUS_HAL_MAC_INVALID_BANDIDX		0x0403
/* Hal test mac module: un-registered chip ops */
#define SERV_STATUS_HAL_MAC_INVALID_CHIPOPS		0x0404

/* Hal operation module: failure */
#define SERV_STATUS_HAL_OP_FAIL				0x0500
/* Hal operation module: failure to send fw command */
#define SERV_STATUS_HAL_OP_FAIL_SEND_FWCMD		0x0501
/* Hal operation module: failure to set mac behavior */
#define SERV_STATUS_HAL_OP_FAIL_SET_MAC			0x0502
/* Hal operation module: invalid padapter */
#define SERV_STATUS_HAL_OP_INVALID_PAD			0x0503
/* Hal operation module: invalid null pointer */
#define SERV_STATUS_HAL_OP_INVALID_NULL_POINTER		0x0504
/* Hal operation module: invalid band idx */
#define SERV_STATUS_HAL_OP_INVALID_BANDIDX		0x0505

/* Osal net adaption module: failure */
#define SERV_STATUS_OSAL_NET_FAIL			0x0600
/* Osal net adaption module: failure to send fw command */
#define SERV_STATUS_OSAL_NET_FAIL_SEND_FWCMD		0x0601
/* Osal net adaption module: failure to init wdev */
#define SERV_STATUS_OSAL_NET_FAIL_INIT_WDEV		0x0602
/* Osal net adaption module: failure to release wdev */
#define SERV_STATUS_OSAL_NET_FAIL_RELEASE_WDEV		0x0603
/* Osal net adaption module: failure to update wdev */
#define SERV_STATUS_OSAL_NET_FAIL_UPDATE_WDEV		0x0604
/* Osal net adaption module: failure to set channel */
#define SERV_STATUS_OSAL_NET_FAIL_SET_CHANNEL		0x0605
/* Osal net adaption module: invalid padapter */
#define SERV_STATUS_OSAL_NET_INVALID_PAD		0x0606
/* Osal net adaption module: invalid null pointer */
#define SERV_STATUS_OSAL_NET_INVALID_NULL_POINTER	0x0607
/* Osal net adaption module: invalid band idx */
#define SERV_STATUS_OSAL_NET_INVALID_BANDIDX		0x0608
/* Osal net adaption module: invalid length */
#define SERV_STATUS_OSAL_NET_INVALID_LEN		0x0609
/* Osal net adaption module: invalid parameter */
#define SERV_STATUS_OSAL_NET_INVALID_PARAM		0x060A

/* Osal sys adaption module: failure */
#define SERV_STATUS_OSAL_SYS_FAIL			0x0700
/* Osal sys adaption module: invalid padapter */
#define SERV_STATUS_OSAL_SYS_INVALID_PAD		0x0701
/* Osal sys adaption module: invalid null pointer */
#define SERV_STATUS_OSAL_SYS_INVALID_NULL_POINTER	0x0702
/* Osal sys adaption module: invalid band idx */
#define SERV_STATUS_OSAL_SYS_INVALID_BANDIDX		0x0703

#ifndef TRUE
#define TRUE	1
#endif
#ifndef FALSE
#define FALSE	0
#endif

/* Use bitmap to allow coexist of OP_MODE_TXFRAME and OP_MODE_RXFRAME */
#define fTEST_IDLE		(1 << 0)
#define fTEST_TX_ENABLE		(1 << 1)
#define fTEST_RX_ENABLE		(1 << 2)
#define fTEST_TXCONT_ENABLE	(1 << 3)
#define fTEST_TXCARR_ENABLE	(1 << 4)
#define fTEST_TXCARRSUPP_ENABLE	(1 << 5)
#define fTEST_MPS		(1 << 6)
#define fTEST_FFT_ENABLE	(1 << 7)
#define fTEST_EXIT		(1 << 8)
#define fTEST_IN_RFTEST		(1 << 9)
#define fTEST_IN_BF		(1 << 10)
#define fTEST_IN_ICAPOVERLAP	(1 << 11)

/* OPMODE */
#define fTEST_OPER_NORMAL_MODE		0
#define fTEST_OPER_RFTEST_MODE		1
#define fTEST_OPER_ICAP_MODE		2
#define fTEST_OPER_ICAP_OVERLAP		3
#define fTEST_OPER_WIFI_SPECTRUM	4

/* Service debug level */
#define SERV_DBG_LVL_OFF	0
#define SERV_DBG_LVL_ERROR	1
#define SERV_DBG_LVL_WARN	2
#define SERV_DBG_LVL_TRACE	3
#define SERV_DBG_LVL_MAX	SERV_DBG_LVL_TRACE

/* Debug category */
#define SERV_DBG_CAT_MISC	0	/* misc */
#define SERV_DBG_CAT_TEST	1	/* service test */
#define SERV_DBG_CAT_ENGN	2	/* service engine */
#define SERV_DBG_CAT_ADAPT	3	/* service adaption */
#define SERV_DBG_CAT_ALL	SERV_DBG_CAT_MISC
#define SERV_DBG_CAT_EN_ALL_MASK	0xFFFFFFFFu

/* Debugging and printing related definitions and prototypes */
#define SERV_PRINT		printk
#define SERV_PRINT_MAC(addr)	\
	(addr[0], addr[1], addr[2], addr[3], addr[4], addr[5])

#define SERV_LOG(category, level, fmt)					\
	do {								\
		if ((0x1 << category) & (SERV_DBG_CAT_EN_ALL_MASK))	\
			if (level <= SERV_DBG_LVL_WARN)			\
				SERV_PRINT fmt;				\
	} while (0)

/* NTOHS/NTONS/NTOHL/NTONS */
#define SERV_OS_NTOHS(_val)	(ntohs((_val)))
#define SERV_OS_HTONS(_val)	(htons((_val)))
#define SERV_OS_NTOHL(_val)	(ntohl((_val)))
#define SERV_OS_HTONL(_val)	(htonl((_val)))

/* Array size */
#define SERV_ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))

/*****************************************************************************
 *	Enum value definition
 *****************************************************************************/

/*****************************************************************************
 *	Data struct definition
 *****************************************************************************/


/*****************************************************************************
 *	Function declaration
 *****************************************************************************/

s_int32 sys_ad_alloc_mem(u_char **mem, u_long size);
void sys_ad_free_mem(void *mem);
void sys_ad_zero_mem(void *ptr, u_long length);
void sys_ad_set_mem(void *ptr, u_long length, u_char value);
void sys_ad_move_mem(void *dest, void *src, u_long length);
s_int32 sys_ad_cmp_mem(void *dest, void *src, u_long length);
void sys_ad_mem_dump32(void *ptr, u_long length);

#endif /* __SYS_ADAPTION_H__ */
