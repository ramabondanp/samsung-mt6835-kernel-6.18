// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*******************************************************************************
 *                         C O M P I L E R   F L A G S
 *******************************************************************************
 */

/*******************************************************************************
 *                    E X T E R N A L   R E F E R E N C E S
 *******************************************************************************
 */
#include "precomp.h"
#include "gl_csi.h"

#if CFG_SUPPORT_CSI
/*******************************************************************************
 *                              C O N S T A N T S
 *******************************************************************************
 */
#if CFG_SUPPORT_CSI_VNI
#define CSI_INF_NAME "csi%d"
#endif /* CFG_SUPPORT_CSI_VNI */

/*******************************************************************************
 *                            P U B L I C   D A T A
 *******************************************************************************
 */

/*******************************************************************************
 *                   F U N C T I O N   D E C L A R A T I O N S
 *******************************************************************************
 */
#if CFG_SUPPORT_CSI_VNI
/* Net Device Hooks */
static int csiOpen(struct net_device *prDev);

static int csiStop(struct net_device *prDev);

static struct net_device_stats *csiGetStats(struct net_device *prDev);

static int csiInit(struct net_device *prDev);

static void csiUninit(struct net_device *prDev);

const struct net_device_ops csi_netdev_ops = {
	.ndo_open = csiOpen,
	.ndo_stop = csiStop,
	.ndo_get_stats = csiGetStats,
	.ndo_init = csiInit,
	.ndo_uninit = csiUninit,
};
#endif /* CFG_SUPPORT_CSI_VNI */

/*******************************************************************************
 *                           P R I V A T E   D A T A
 *******************************************************************************
 */
static struct CSI_INFO_T rCSIInfo;
static uint8_t aucCSIBuf[CSI_MAX_BUFFER_SIZE];

#if CFG_SUPPORT_CSI_VNI
static uint8_t *csiifname = CSI_INF_NAME;
#endif /* CFG_SUPPORT_CSI_VNI */

/*******************************************************************************
 *                              F U N C T I O N S
 *******************************************************************************
 */
struct CSI_INFO_T *glCsiGetCSIInfo(struct GLUE_INFO *prGlueInfo)
{
	return &rCSIInfo;
}

uint8_t *glCsiGetCSIBuf(struct GLUE_INFO *prGlueInfo)
{
	return aucCSIBuf;
}

struct CSI_DATA_T *glCsiGetCSIData(struct GLUE_INFO *prGlueInfo)
{
	return rCSIInfo.prCSIData;
}

void glCsiSupportInit(struct GLUE_INFO *prGlueInfo)
{
	KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

void glCsiSupportDeinit(struct GLUE_INFO *prGlueInfo)
{
	KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

void glCsiSetEnable(struct GLUE_INFO *prGlueInfo,
	struct CSI_INFO_T *prCSIInfo, u_int8_t fgEnable)
{
	KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

int32_t glCsiAddSta(struct GLUE_INFO *prGlueInfo,
	struct CMD_CSI_CONTROL_T *prCSICtrl)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

int32_t glCsiDelSta(struct GLUE_INFO *prGlueInfo,
	struct CMD_CSI_CONTROL_T *prCSICtrl)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

void glCsiFreeStaList(struct GLUE_INFO *prGlueInfo)
{
	KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

void nicEventCSIData(struct ADAPTER *prAdapter,
			struct WIFI_EVENT *prEvent)
{
	KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

u_int8_t
wlanPushCSISegmentData(struct ADAPTER *prAdapter,
	struct CSI_DATA_T *prCSIData)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

u_int8_t
wlanPushCSIData(struct ADAPTER *prAdapter, struct CSI_DATA_T *prCSIData)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

u_int8_t
wlanPopCSIData(struct ADAPTER *prAdapter, struct CSI_DATA_T *prCSIData)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

ssize_t wlanCSIDataPrepare(
	uint8_t *buf,
	struct CSI_INFO_T *prCSIInfo,
	struct CSI_DATA_T *prCSIData)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

/*
*CSI TONE MASK
*this function mask(clear) the null tone && pilot tones
*for example, bw20 has  64 tones in total.however there
*are some null tone && pilot tones we do not need for the
*feature of channel state information(CSI).
*so we need to clear these tone.
*/
void wlanApplyCSIToneMask(
	uint8_t ucRxMode,
	uint8_t ucCBW,
	uint8_t ucDBW,
	uint8_t ucPrimaryChIdx,
	int16_t *ai2IData,
	int16_t *ai2QData)
{
	KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

void
wlanShiftCSI(
	uint8_t ucRxMode,
	uint8_t ucCBW,
	uint8_t ucDBW,
	uint8_t ucPrimaryChIdx,
	int16_t *ai2IData,
	int16_t *ai2QData,
	int16_t *ai2ShiftIData,
	int16_t *ai2ShiftQData)
{
	KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

#if CFG_SUPPORT_CSI_VNI
void
wlanVniOutputCSIData(
	struct ADAPTER *prAdapter,
	struct CSI_DATA_T *prCSIData)
{
	KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

static int
csiOpen(struct net_device *prDev)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

static int
csiStop(struct net_device *prDev)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

struct net_device_stats *csiGetStats(struct net_device *prDev)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}				/* end of csiGetStats() */

static int
csiInit(struct net_device *prDev)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

static void
csiUninit(struct net_device *prDev)
{
}

u_int8_t csiFreeInfo(struct GLUE_INFO *prGlueInfo)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

u_int8_t csiNetUnregister(struct GLUE_INFO *prGlueInfo)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

u_int8_t csiNetRegister(struct GLUE_INFO *prGlueInfo)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

u_int8_t csiAllocInfo(struct GLUE_INFO *prGlueInfo)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

int glSetupCSI(struct GLUE_INFO *prGlueInfo, struct wireless_dev *prCsiWdev,
	   struct net_device *prCsiDev)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

u_int8_t glCsiCreateWirelessDevice(struct GLUE_INFO *prGlueInfo)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

/*----------------------------------------------------------------------------*/
/*!
 * \brief Unregister Net Device for CSI
 *
 * \param[in] prGlueInfo      Pointer to glue info
 *
 * \return   TRUE
 *           FALSE
 */
/*----------------------------------------------------------------------------*/
u_int8_t glUnregisterCSI(struct GLUE_INFO *prGlueInfo)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
} /* end of glUnregisterCSI() */

u_int8_t glRegisterCSI(struct GLUE_INFO *prGlueInfo, const char *prDevName)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
} /* end of glRegisterCSI() */

u_int8_t csiLaunch(struct GLUE_INFO *prGlueInfo)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

/*---------------------------------------------------------------------------*/
/*!
 * \brief
 *       run csi exit procedure, glue unregister csi and set csi registered flag
 *
 * \retval 1     Success
 */
/*---------------------------------------------------------------------------*/
u_int8_t csiRemove(struct GLUE_INFO *prGlueInfo)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}
#endif /* CFG_SUPPORT_CSI_VNI */

#if CFG_SUPPORT_CSI_MONITOR_MODE
/*----------------------------------------------------------------------------*/
/*!
 * \brief Add/Remove TA-RA pair in CSI Monitor Mode Table
 *
 * \param[in] prGlueInfo      Pointer to glue info
 * \param[in] prCSICtrl       Pointer to CSI CTRL
 *
 * \return   TRUE
 *           FALSE
 */
/*----------------------------------------------------------------------------*/
u_int8_t glCsiMoniterTableAddRemove(struct GLUE_INFO *prGlueInfo,
	struct CMD_CSI_CONTROL_T *prCSICtrl)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}

void glCsiFreeMonitorInfo(struct GLUE_INFO *prGlueInfo)
{
	return KAL_NEED_IMPLEMENT(__FILE__, __func__, __LINE__);
}
#endif /* CFG_SUPPORT_CSI_MONITOR_MODE */
#endif /* CFG_SUPPORT_CSI */
