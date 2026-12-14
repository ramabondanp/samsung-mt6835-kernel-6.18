// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#define PFX "CAM_CAL"
#define pr_fmt(fmt) PFX "[%s] " fmt, __func__

#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/i2c.h>
#include <linux/platform_device.h>
#include <linux/delay.h>
#include <linux/cdev.h>
#include <linux/uaccess.h>
#include <linux/slab.h>
#include <linux/fs.h>
#include <linux/of.h>
#include <linux/compat.h>

#include "kd_camera_feature.h"
#include "cam_cal_config.h"
#include "cam_cal_list.h"
#include "eeprom_i2c_common_driver.h"

#define IDX_MAX_CAM_NUMBER 7 // refer to IHalsensor.h
#define MAX_EEPROM_LIST_NUMBER 32

#undef E
#define E(__x__) (__x__)
extern struct STRUCT_CAM_CAL_CONFIG_STRUCT CAM_CAL_CONFIG_LIST;
#undef E
#define E(__x__) (&__x__)

/****************************************************************
 * Global variable
 ****************************************************************/


struct STRUCT_CAM_CAL_CONFIG_STRUCT *cam_cal_config_list[] = {CAM_CAL_CONFIG_LIST};
unsigned short cam_cal_number = sizeof(cam_cal_config_list)/sizeof(struct STRUCT_CAM_CAL_CONFIG_STRUCT *);
static struct STRUCT_CAM_CAL_CONFIG_STRUCT *cam_cal_config;
int version;

unsigned int show_cmd_error_log(enum ENUM_CAMERA_CAM_CAL_TYPE_ENUM cmd)
{
	error_log("Return %s\n", CamCalErrString[cmd]);
	return 0;
}

int get_mtk_format_version(struct EEPROM_DRV_FD_DATA *pdata, unsigned int *pGetSensorCalData)
{
	struct STRUCT_CAM_CAL_DATA_STRUCT *pCamCalData =
				(struct STRUCT_CAM_CAL_DATA_STRUCT *)pGetSensorCalData;
	int ret = 0;

	if (read_data(pdata, pCamCalData->sensorID, pCamCalData->deviceID,
				0xFA3, 1, (unsigned char *) &ret) > 0)
		debug_log("MTK format version = 0x%02x\n", ret);
	else {
		error_log("Read Failed\n");
		ret = -1;
	}

	return ret;
}

unsigned int layout_check(struct EEPROM_DRV_FD_DATA *pdata,
				unsigned int sensorID, unsigned int *_cfg)
{
	struct STRUCT_CAM_CAL_CONFIG_STRUCT *cfg =
				(struct STRUCT_CAM_CAL_CONFIG_STRUCT *)_cfg;
	unsigned int header_offset = 0x00000000;
	unsigned int check_id = 0x00000000;
	unsigned int result = CAM_CAL_ERR_NO_DEVICE;

	if (cfg == NULL) {
		error_log("null STRUCT_CAM_CAL_CONFIG_STRUCT arg\n");
		return result;
	}

	header_offset = cfg->layout->header_addr;

	if (cfg->sensor_id == sensorID)
		must_log("%s sensor_id matched\n", cfg->name);
	else {
		must_log("%s sensor_id not matched\n", cfg->name);
		return result;
	}

	if (read_data_region(pdata, (u8 *)&check_id, header_offset, 4, cfg) != 4) {
		must_log("header_id read failed\n");
		return result;
	}

	if (check_id == cfg->layout->header_id) {
		must_log("header_id matched 0x%08x 0x%08x\n",
			check_id, cfg->layout->header_id);
		result = CAM_CAL_ERR_NO_ERR;
	} else
		must_log("header_id not matched 0x%08x 0x%08x\n",
			check_id, cfg->layout->header_id);

	return result;
}

unsigned int layout_no_ck(struct EEPROM_DRV_FD_DATA *pdata,
				unsigned int sensorID, unsigned int *_cfg)
{
	struct STRUCT_CAM_CAL_CONFIG_STRUCT *cfg =
				(struct STRUCT_CAM_CAL_CONFIG_STRUCT *)_cfg;
	unsigned int header_offset = 0x00000000;
	unsigned int check_id = 0x00000000;
	unsigned int result = CAM_CAL_ERR_NO_DEVICE;

	if (cfg == NULL) {
		error_log("null STRUCT_CAM_CAL_CONFIG_STRUCT arg\n");
		return result;
	}

	header_offset = cfg->layout->header_addr;

	if (cfg->sensor_id == sensorID)
		debug_log("%s sensor_id matched\n", cfg->name);
	else {
		debug_log("%s sensor_id not matched\n", cfg->name);
		return result;
	}

	if (read_data_region(pdata, (u8 *)&check_id, header_offset, 4, cfg) != 4) {
		debug_log("header_id read failed 0x%08x 0x%08x (forced in)\n",
			check_id, cfg->layout->header_id);
		return result;
	}

	debug_log("header_id = 0x%08x\n", check_id);

	if (check_id == cfg->layout->header_id) {
		debug_log("header_id matched 0x%08x 0x%08x (skipped out)\n",
			check_id, cfg->layout->header_id);
	} else {
		debug_log("header_id not matched 0x%08x 0x%08x (forced in)\n",
			check_id, cfg->layout->header_id);
		result = CAM_CAL_ERR_NO_ERR;
	}

	result = CAM_CAL_ERR_NO_ERR;
	return result;
}


unsigned int do_dump_all(struct EEPROM_DRV_FD_DATA *pdata,
		unsigned int start_addr, unsigned int block_size, unsigned int *pGetSensorCalData)
{
	(void) pdata;
	(void) start_addr;
	(void) block_size;
	(void) pGetSensorCalData;

	return CAM_CAL_ERR_NO_ERR;
}

unsigned int do_module_version(struct EEPROM_DRV_FD_DATA *pdata,
	unsigned int start_addr, unsigned int block_size,
	unsigned int *pGetSensorCalData)
{
	(void) pdata;
	(void) start_addr;
	(void) block_size;
	(void) pGetSensorCalData;
	return CAM_CAL_ERR_NO_ERR;
}

unsigned int do_part_number(struct EEPROM_DRV_FD_DATA *pdata,
	unsigned int start_addr, unsigned int block_size,
	unsigned int *pGetSensorCalData)
{
	(void) start_addr;
	(void) block_size;

	struct STRUCT_CAM_CAL_DATA_STRUCT *pCamCalData =
				(struct STRUCT_CAM_CAL_DATA_STRUCT *)pGetSensorCalData;
	unsigned int err = CamCalReturnErr[pCamCalData->Command];
	unsigned int size_limit = sizeof(pCamCalData->PartNumber);

	memset(&pCamCalData->PartNumber[0], 0, size_limit);

	if (pdata->sensor_cal_config.layout.part_number_size > size_limit) {
		error_log("part number size can't larger than %u\n", size_limit);
		return err;
	}

	if (read_data(pdata, pdata->sensor_cal_config.sensor_id, pdata->sensor_cal_config.device_id,
			pdata->sensor_cal_config.layout.part_number_addr,
			pdata->sensor_cal_config.layout.part_number_size,
			(unsigned char *)&pCamCalData->PartNumber[0]) > 0)
		err = CAM_CAL_ERR_NO_ERR;
	else {
		error_log("Read Failed\n");
		show_cmd_error_log(pCamCalData->Command);
	}

	must_log("======================Part Number==================\n");
	must_log("[Part Number] = %x %x %x %x\n",
			pCamCalData->PartNumber[0], pCamCalData->PartNumber[1],
			pCamCalData->PartNumber[2], pCamCalData->PartNumber[3]);
	must_log("[Part Number] = %x %x %x %x\n",
			pCamCalData->PartNumber[4], pCamCalData->PartNumber[5],
			pCamCalData->PartNumber[6], pCamCalData->PartNumber[7]);
	must_log("[Part Number] = %x %x %x %x\n",
			pCamCalData->PartNumber[8], pCamCalData->PartNumber[9],
			pCamCalData->PartNumber[10], pCamCalData->PartNumber[11]);
	must_log("======================Part Number==================\n");

	return err;
}

unsigned int do_2a_gain(struct EEPROM_DRV_FD_DATA *pdata,
	unsigned int start_addr, unsigned int block_size,
	unsigned int *pGetSensorCalData)
{

	(void) start_addr;
	(void) block_size;
	struct STRUCT_CAM_CAL_DATA_STRUCT *pCamCalData =
				(struct STRUCT_CAM_CAL_DATA_STRUCT *)pGetSensorCalData;
	int read_data_size;
	unsigned int err = CamCalReturnErr[pCamCalData->Command];

	unsigned int CalGain = 0, FacGain = 0;
	unsigned int AWBAFConfig = 0;
	unsigned short AFInf = 0, AFMacro = 0;
	int CalGr = 1, CalGb = 1;
	int FacGr = 1, FacGb = 1;

	memset((void *)&pCamCalData->Single2A, 0, sizeof(struct STRUCT_CAM_CAL_SINGLE_2A_STRUCT));
	/* Check rule */
	if (pdata->sensor_cal_config.DataVer >= CAM_CAL_TYPE_NUM) {
		err = CAM_CAL_ERR_NO_DEVICE;
		error_log("Read Failed\n");
		show_cmd_error_log(pCamCalData->Command);
		return err;
	}

	must_log("awb_en high:%d, mid:%d, low:%d\n",
		pdata->sensor_cal_config.layout.awb_5100k_en,
		pdata->sensor_cal_config.layout.awb_4100k_en,
		pdata->sensor_cal_config.layout.awb_3100k_en);

	AWBAFConfig = pdata->sensor_cal_config.layout.default_2a_en;
	pCamCalData->Single2A.S2aVer = pdata->sensor_cal_config.layout.s2a_ver;
	pCamCalData->Single2A.S2aBitEn = (pdata->sensor_cal_config.layout.s2a_biten & AWBAFConfig);
	pCamCalData->Single2A.S2aAfBitflagEn = (pdata->sensor_cal_config.layout.s2a_af_bit_flag_en & AWBAFConfig);
	pCamCalData->Single2A.S2aAwb.rGainSetNum = 0;

	/* AWB Calibration Data*/
	if (pdata->sensor_cal_config.layout.has_awb_config & AWBAFConfig) {
		/* AWB Calibration Data for 5100K, 4100K, 3100K */
		if (pdata->sensor_cal_config.layout.awb_5100k_en == 1) {
			read_data_size = read_data(pdata, pdata->sensor_cal_config.sensor_id,
				pdata->sensor_cal_config.device_id,
				pdata->sensor_cal_config.layout.awb_5100k_offset,
				//start_addr + 2,
				pdata->sensor_cal_config.layout.awb_gain_read_size,
				(unsigned char *)&CalGain);
			pCamCalData->Single2A.S2aAwb.rValueR = CalGain&pdata->sensor_cal_config.layout.awb_mask;
			CalGr = (CalGain>>pdata->sensor_cal_config.layout.awb_gr_mask)
				&pdata->sensor_cal_config.layout.awb_mask;
			CalGb = (CalGain>>pdata->sensor_cal_config.layout.awb_gb_mask)
				&pdata->sensor_cal_config.layout.awb_mask;
			pCamCalData->Single2A.S2aAwb.rValueGr = CalGr;
			pCamCalData->Single2A.S2aAwb.rValueGb = CalGb;
			//pCamCalData->Single2A.S2aAwb.rUnitGainu4G_high = ((CalGr + CalGb) + 1) >> 1;
			pCamCalData->Single2A.S2aAwb.rValueB =
				(CalGain>>pdata->sensor_cal_config.layout.awb_b_mask)
				&pdata->sensor_cal_config.layout.awb_mask;

			read_data_size = read_data(pdata, pdata->sensor_cal_config.sensor_id,
				pdata->sensor_cal_config.device_id,
				pdata->sensor_cal_config.layout.awb_5100k_golden_offset,
				//start_addr + 6,
				pdata->sensor_cal_config.layout.awb_gain_read_size,
				(unsigned char *)&FacGain);
			pCamCalData->Single2A.S2aAwb.rGoldenR = FacGain&pdata->sensor_cal_config.layout.awb_mask;
			FacGr = (FacGain>>pdata->sensor_cal_config.layout.awb_gr_mask)
				&pdata->sensor_cal_config.layout.awb_mask;
			FacGb = (FacGain>>pdata->sensor_cal_config.layout.awb_gb_mask)
				&pdata->sensor_cal_config.layout.awb_mask;
			pCamCalData->Single2A.S2aAwb.rGoldenGr = FacGr;
			pCamCalData->Single2A.S2aAwb.rGoldenGb = FacGb;
			//pCamCalData->Single2A.S2aAwb.rGoldGainu4G_high = ((FacGr + FacGb) + 1) >> 1;
			pCamCalData->Single2A.S2aAwb.rGoldenB =
				(CalGain>>pdata->sensor_cal_config.layout.awb_b_mask)
				&pdata->sensor_cal_config.layout.awb_mask;
			pCamCalData->Single2A.S2aAwb.rGainSetNum ++;
		}
		if (pdata->sensor_cal_config.layout.awb_4100k_en == 1) {
			read_data_size = read_data(pdata, pdata->sensor_cal_config.sensor_id,
				pdata->sensor_cal_config.device_id,
				pdata->sensor_cal_config.layout.awb_4100k_offset,
				pdata->sensor_cal_config.layout.awb_gain_read_size,
				(unsigned char *)&CalGain);
			pCamCalData->Single2A.S2aAwb.rValueR_mid  = CalGain&pdata->sensor_cal_config.layout.awb_mask;
			CalGr = (CalGain>>pdata->sensor_cal_config.layout.awb_gr_mask)
				&pdata->sensor_cal_config.layout.awb_mask;
			CalGb = (CalGain>>pdata->sensor_cal_config.layout.awb_gb_mask)
				&pdata->sensor_cal_config.layout.awb_mask;
			pCamCalData->Single2A.S2aAwb.rValueGr_mid = CalGr;
			pCamCalData->Single2A.S2aAwb.rValueGb_mid = CalGb;
			//pCamCalData->Single2A.S2aAwb.rUnitGainu4G_mid = ((CalGr + CalGb) + 1) >> 1;
			pCamCalData->Single2A.S2aAwb.rValueB_mid =
				(CalGain>>pdata->sensor_cal_config.layout.awb_b_mask)
				&pdata->sensor_cal_config.layout.awb_mask;

			read_data_size = read_data(pdata, pdata->sensor_cal_config.sensor_id,
				pdata->sensor_cal_config.device_id,
				pdata->sensor_cal_config.layout.awb_4100k_golden_offset,
				pdata->sensor_cal_config.layout.awb_gain_read_size,
				(unsigned char *)&FacGain);
			pCamCalData->Single2A.S2aAwb.rGoldenR_mid = FacGain&pdata->sensor_cal_config.layout.awb_mask;
			FacGr = (FacGain>>pdata->sensor_cal_config.layout.awb_gr_mask)
				&pdata->sensor_cal_config.layout.awb_mask;
			FacGb = (FacGain>>pdata->sensor_cal_config.layout.awb_gb_mask)
				&pdata->sensor_cal_config.layout.awb_mask;
			pCamCalData->Single2A.S2aAwb.rGoldenGr_mid = FacGr;
			pCamCalData->Single2A.S2aAwb.rGoldenGb_mid = FacGb;
			//pCamCalData->Single2A.S2aAwb.rGoldGainu4G_mid = ((FacGr + FacGb) + 1) >> 1;
			pCamCalData->Single2A.S2aAwb.rGoldenB_mid =
				(CalGain>>pdata->sensor_cal_config.layout.awb_b_mask)
				&pdata->sensor_cal_config.layout.awb_mask;
			pCamCalData->Single2A.S2aAwb.rGainSetNum ++;
		}
		if (pdata->sensor_cal_config.layout.awb_3100k_en == 1) {
			read_data_size = read_data(pdata,
				pdata->sensor_cal_config.sensor_id, pdata->sensor_cal_config.device_id,
				pdata->sensor_cal_config.layout.awb_3100k_offset,
				pdata->sensor_cal_config.layout.awb_gain_read_size,
				(unsigned char *)&CalGain);
			pCamCalData->Single2A.S2aAwb.rValueR_low = CalGain&pdata->sensor_cal_config.layout.awb_mask;
			CalGr = (CalGain>>pdata->sensor_cal_config.layout.awb_gr_mask)
				&pdata->sensor_cal_config.layout.awb_mask;
			CalGb = (CalGain>>pdata->sensor_cal_config.layout.awb_gb_mask)
				&pdata->sensor_cal_config.layout.awb_mask;
			pCamCalData->Single2A.S2aAwb.rValueGr_low = CalGr;
			pCamCalData->Single2A.S2aAwb.rValueGb_low = CalGb;
			//pCamCalData->Single2A.S2aAwb.rUnitGainu4G_low = ((CalGr + CalGb) + 1) >> 1;
			pCamCalData->Single2A.S2aAwb.rValueB_low =
				(CalGain>>pdata->sensor_cal_config.layout.awb_b_mask)
				&pdata->sensor_cal_config.layout.awb_mask;
			read_data_size = read_data(pdata, pdata->sensor_cal_config.sensor_id,
				pdata->sensor_cal_config.device_id,
				pdata->sensor_cal_config.layout.awb_3100k_golden_offset,
				pdata->sensor_cal_config.layout.awb_gain_read_size,
				(unsigned char *)&FacGain);
			pCamCalData->Single2A.S2aAwb.rGoldenR_low = FacGain&pdata->sensor_cal_config.layout.awb_mask;
			FacGr = (FacGain>>pdata->sensor_cal_config.layout.awb_gr_mask)
				&pdata->sensor_cal_config.layout.awb_mask;
			FacGb = (FacGain>>pdata->sensor_cal_config.layout.awb_gb_mask)
				&pdata->sensor_cal_config.layout.awb_mask;
			pCamCalData->Single2A.S2aAwb.rGoldenGr_low = FacGr;
			pCamCalData->Single2A.S2aAwb.rGoldenGb_low = FacGb;
			//pCamCalData->Single2A.S2aAwb.rGoldGainu4G_low = ((FacGr + FacGb) + 1) >> 1;
			pCamCalData->Single2A.S2aAwb.rGoldenB_low =
				(CalGain>>pdata->sensor_cal_config.layout.awb_b_mask)
				&pdata->sensor_cal_config.layout.awb_mask;
			pCamCalData->Single2A.S2aAwb.rGainSetNum ++;
		}
	}
	/* AF Calibration Data*/
	if (pdata->sensor_cal_config.layout.has_af_config & AWBAFConfig) {
		read_data_size = read_data(pdata, pdata->sensor_cal_config.sensor_id,
				pdata->sensor_cal_config.device_id,
				start_addr + 10,
				pdata->sensor_cal_config.layout.af_read_size, (unsigned char *)&AFInf);
		if (read_data_size > 0)
			err = CAM_CAL_ERR_NO_ERR;
		else {
			pCamCalData->Single2A.S2aBitEn = CAM_CAL_NONE_BITEN;
			error_log("Read Failed\n");
			show_cmd_error_log(pCamCalData->Command);
		}

		read_data_size = read_data(pdata, pdata->sensor_cal_config.sensor_id,
				pdata->sensor_cal_config.device_id,
				start_addr +12,
				pdata->sensor_cal_config.layout.af_read_size, (unsigned char *)&AFMacro);
		if (read_data_size > 0)
			err = CAM_CAL_ERR_NO_ERR;
		else {
			pCamCalData->Single2A.S2aBitEn = CAM_CAL_NONE_BITEN;
			error_log("Read Failed\n");
			show_cmd_error_log(pCamCalData->Command);
		}
		pCamCalData->Single2A.S2aAf[0] = AFInf;
		pCamCalData->Single2A.S2aAf[1] = AFMacro;

		////Only AF Gathering <////
		must_log("======================AF CAM_CAL==================\n");
		must_log("[AFInf] = %d\n", AFInf);
		must_log("[AFMacro] = %d\n", AFMacro);
		must_log("======================AF CAM_CAL==================\n");
	}
	return err;
}

unsigned int do_single_lsc(struct EEPROM_DRV_FD_DATA *pdata,
	unsigned int start_addr, unsigned int block_size,
	unsigned int *pGetSensorCalData)
{
	(void) start_addr;
	(void) block_size;
	struct STRUCT_CAM_CAL_DATA_STRUCT *pCamCalData =
	(struct STRUCT_CAM_CAL_DATA_STRUCT *)pGetSensorCalData;

	int read_data_size;
	unsigned int err = CamCalReturnErr[pCamCalData->Command];
	unsigned short table_size = 0;

	if (pdata->sensor_cal_config.DataVer >= CAM_CAL_TYPE_NUM) {
		err = CAM_CAL_ERR_NO_DEVICE;
		error_log("Read Failed\n");
		show_cmd_error_log(pCamCalData->Command);
		return err;
	}
	if (pdata->sensor_cal_config.layout.lsc_size != CAM_CAL_SINGLE_LSC_SIZE)
		error_log("block_size(%d) is not match (%d)\n",
				pdata->sensor_cal_config.layout.lsc_size, CAM_CAL_SINGLE_LSC_SIZE);

	pCamCalData->SingleLsc.LscTable.MtkLcsData.MtkLscType = pdata->sensor_cal_config.layout.lsc_type;//mtk type
	pCamCalData->SingleLsc.LscTable.MtkLcsData.PixId = pdata->sensor_cal_config.layout.lsc_pixid;

	//debug_log("u4Offset=%d u4Length=%u", start_addr - 2, sizeof(table_size));
	read_data_size = read_data(pdata, pdata->sensor_cal_config.sensor_id, pdata->sensor_cal_config.device_id,
			pdata->sensor_cal_config.layout.lsc_addr - 2, sizeof(table_size), (unsigned char *)&table_size);
	if (read_data_size <= 0)
		err = CAM_CAL_ERR_NO_SHADING;

	debug_log("lsc table_size %d\n", table_size);
	pCamCalData->SingleLsc.LscTable.MtkLcsData.TableSize = table_size;
	if (table_size > 0) {
		pCamCalData->SingleLsc.TableRotation = 0;
		debug_log("u4Offset=%d u4Length=%d", pdata->sensor_cal_config.layout.lsc_addr, table_size);
		read_data_size = read_data(pdata,
			pdata->sensor_cal_config.sensor_id, pdata->sensor_cal_config.device_id,
			pdata->sensor_cal_config.layout.lsc_addr, table_size, (unsigned char *)
			&pCamCalData->SingleLsc.LscTable.MtkLcsData.SlimLscType);
		if (table_size == read_data_size)
			err = CAM_CAL_ERR_NO_ERR;
		else {
			error_log("Read Failed\n");
			err = CamCalReturnErr[pCamCalData->Command];
			show_cmd_error_log(pCamCalData->Command);
		}
	}

	must_log("======================SingleLsc Data==================\n");
	must_log("[1st] = %x, %x, %x, %x\n",
		pCamCalData->SingleLsc.LscTable.Data[0],
		pCamCalData->SingleLsc.LscTable.Data[1],
		pCamCalData->SingleLsc.LscTable.Data[2],
		pCamCalData->SingleLsc.LscTable.Data[3]);
	must_log("[1st] = SensorLSC(1)?MTKLSC(2)?  %x\n",
		pCamCalData->SingleLsc.LscTable.MtkLcsData.MtkLscType);
	must_log("CapIspReg =0x%x, 0x%x, 0x%x, 0x%x, 0x%x",
		pCamCalData->SingleLsc.LscTable.MtkLcsData.CapIspReg[0],
		pCamCalData->SingleLsc.LscTable.MtkLcsData.CapIspReg[1],
		pCamCalData->SingleLsc.LscTable.MtkLcsData.CapIspReg[2],
		pCamCalData->SingleLsc.LscTable.MtkLcsData.CapIspReg[3],
		pCamCalData->SingleLsc.LscTable.MtkLcsData.CapIspReg[4]);
	must_log("RETURN = 0x%x\n", err);
	must_log("======================SingleLsc Data==================\n");

	return err;
}

unsigned int do_pdaf(struct EEPROM_DRV_FD_DATA *pdata,
	unsigned int start_addr, unsigned int block_size,
	unsigned int *pGetSensorCalData)
{
	(void) start_addr;
	(void) block_size;
	struct STRUCT_CAM_CAL_DATA_STRUCT *pCamCalData =
	(struct STRUCT_CAM_CAL_DATA_STRUCT *)pGetSensorCalData;

	int read_data_size;
	int err =  CamCalReturnErr[pCamCalData->Command];

	pCamCalData->PDAF.Size_of_PDAF = pdata->sensor_cal_config.layout.pdaf_segments.size;
	debug_log("PDAF start_addr =%x table_size=%d\n",
		pdata->sensor_cal_config.layout.pdaf_segments.address,
		pdata->sensor_cal_config.layout.pdaf_segments.size);

	read_data_size = read_data(pdata, pdata->sensor_cal_config.sensor_id,
			pdata->sensor_cal_config.device_id,
			pdata->sensor_cal_config.layout.pdaf_segments.address,
			pdata->sensor_cal_config.layout.pdaf_segments.size,
			(unsigned char *)&pCamCalData->PDAF.Data[0]);
	if (read_data_size > 0)
		err = CAM_CAL_ERR_NO_ERR;

	must_log("======================PDAF Data==================\n");
	must_log("First five %x, %x, %x, %x, %x\n",
		pCamCalData->PDAF.Data[0],
		pCamCalData->PDAF.Data[1],
		pCamCalData->PDAF.Data[2],
		pCamCalData->PDAF.Data[3],
		pCamCalData->PDAF.Data[4]);
	must_log("RETURN = 0x%x\n", err);
	must_log("======================PDAF Data==================\n");

	return err;
}

unsigned int do_stereo_data(struct EEPROM_DRV_FD_DATA *pdata,
	unsigned int start_addr, unsigned int block_size,
	unsigned int *pGetSensorCalData)
{
	(void) start_addr;
	(void) block_size;
	struct STRUCT_CAM_CAL_DATA_STRUCT *pCamCalData =
				(struct STRUCT_CAM_CAL_DATA_STRUCT *)pGetSensorCalData;

	int read_data_size;
	unsigned int err =  0;
	char Stereo_Data[1360];

	must_log("DoCamCal_Stereo_Data sensorID = %x\n", pdata->sensor_cal_config.sensor_id);
	read_data_size = read_data(pdata, pdata->sensor_cal_config.sensor_id, pdata->sensor_cal_config.device_id,
			pdata->sensor_cal_config.layout.stereo_addr,
			pdata->sensor_cal_config.layout.stereo_size,
			(unsigned char *)Stereo_Data);
	if (read_data_size > 0)
		err = CAM_CAL_ERR_NO_ERR;
	else {
		error_log("Read Failed\n");
		show_cmd_error_log(pCamCalData->Command);
	}

	must_log("======================DoCamCal_Stereo_Data==================\n");
	must_log("======================DoCamCal_Stereo_Data==================\n");

	return err;
}


unsigned int do_lens_id_base(struct EEPROM_DRV_FD_DATA *pdata,
	unsigned int start_addr, unsigned int block_size,
	unsigned int *pGetSensorCalData)
{
	(void) start_addr;
	(void) block_size;
	struct STRUCT_CAM_CAL_DATA_STRUCT *pCamCalData =
			(struct STRUCT_CAM_CAL_DATA_STRUCT *)pGetSensorCalData;
	int read_data_size;
	unsigned int err = CamCalReturnErr[pCamCalData->Command];
	unsigned int size_limit = sizeof(pCamCalData->LensDrvId);

	memset(&pCamCalData->LensDrvId[0], 0, size_limit);

	if (pdata->sensor_cal_config.layout.lens_id_addr > size_limit) {
		error_log("lens id size can't larger than %u\n", size_limit);
		return err;
	}

	read_data_size = read_data(pdata, pdata->sensor_cal_config.sensor_id, pdata->sensor_cal_config.device_id,
			pdata->sensor_cal_config.layout.lens_id_addr,
			pdata->sensor_cal_config.layout.lens_id_size,
			(unsigned char *)&pCamCalData->LensDrvId[0]);
	if (read_data_size > 0)
		err = CAM_CAL_ERR_NO_ERR;
	else {
		error_log("Read Failed\n");
		show_cmd_error_log(pCamCalData->Command);
	}

	must_log("======================Lens Id==================\n");
	must_log("[Lens Id] = %x %x %x %x %x\n",
			pCamCalData->LensDrvId[0], pCamCalData->LensDrvId[1],
			pCamCalData->LensDrvId[2], pCamCalData->LensDrvId[3],
			pCamCalData->LensDrvId[4]);
	must_log("[Lens Id] = %x %x %x %x %x\n",
			pCamCalData->LensDrvId[5], pCamCalData->LensDrvId[6],
			pCamCalData->LensDrvId[7], pCamCalData->LensDrvId[8],
			pCamCalData->LensDrvId[9]);
	must_log("======================Lens Id==================\n");

	return err;
}

unsigned int do_lens_id(struct EEPROM_DRV_FD_DATA *pdata,
		unsigned int start_addr, unsigned int block_size, unsigned int *pGetSensorCalData)
{
	struct STRUCT_CAM_CAL_DATA_STRUCT *pCamCalData =
				(struct STRUCT_CAM_CAL_DATA_STRUCT *)pGetSensorCalData;

	unsigned int err = CamCalReturnErr[pCamCalData->Command];

	if (get_mtk_format_version(pdata, pGetSensorCalData) >= 0x18) {
		debug_log("No lens id data\n");
		return err;
	}

	return do_lens_id_base(pdata, start_addr, block_size, pGetSensorCalData);
}


unsigned int get_is_need_power_on(struct EEPROM_DRV_FD_DATA *pdata, unsigned int *pGetNeedPowerOn)
{
	struct STRUCT_CAM_CAL_NEED_POWER_ON *pCamCalNeedPowerOn =
				(struct STRUCT_CAM_CAL_NEED_POWER_ON *)pGetNeedPowerOn;

	enum ENUM_CAMERA_CAM_CAL_TYPE_ENUM lsCommand = pCamCalNeedPowerOn->Command;
	unsigned int uint_lsCommand = (unsigned int)lsCommand;
	unsigned int result = CAM_CAL_ERR_NO_DEVICE;
	unsigned short cam_cal_index;

	if (lsCommand >= CAMERA_CAM_CAL_DATA_LIST) {
		error_log("Invalid Command = 0x%x\n", lsCommand);
		return CAM_CAL_ERR_NO_CMD;
	}

	if (pdata->pdrv->config_info.mp_layout_preload == NULL) {
		must_log("Preloading layout type");
		must_log("search %u layouts", cam_cal_number);
		for (cam_cal_index = 0; cam_cal_index < cam_cal_number; cam_cal_index++) {
			cam_cal_config = cam_cal_config_list[cam_cal_index];
			if ((cam_cal_config->check_layout_function != NULL) &&
			(cam_cal_config->check_layout_function(pdata, pCamCalNeedPowerOn->sensorID,
				(unsigned int *)cam_cal_config) == CAM_CAL_ERR_NO_ERR))
				break;
		}
		if (cam_cal_index < cam_cal_number) {
			pdata->pdrv->config_info.mp_layout_preload = kmalloc(2, GFP_KERNEL);
			memcpy(pdata->pdrv->config_info.mp_layout_preload, &cam_cal_index, 2);
		}
	} else {
		debug_log("Read layout type from memory. device_id(%u)",
			pCamCalNeedPowerOn->deviceID);
		memcpy(&cam_cal_index, pdata->pdrv->config_info.mp_layout_preload, 2);
	}

	if (cam_cal_index < cam_cal_number) {
		cam_cal_config = cam_cal_config_list[cam_cal_index];
		must_log(
		"device_id = %u current_sensor_id = 0x%x layout type %s found",
		pCamCalNeedPowerOn->deviceID, pCamCalNeedPowerOn->sensorID, cam_cal_config->name);
		pCamCalNeedPowerOn->needPowerOn = cam_cal_config->has_stored_data &&
			cam_cal_config->layout->cal_layout_tbl[uint_lsCommand].Include;
		result = CAM_CAL_ERR_NO_ERR;
		return result;
	}
	must_log(
		"device_id = %u current_sensor_id = 0x%x layout type not found",
		pCamCalNeedPowerOn->deviceID, pCamCalNeedPowerOn->sensorID);

	result = CamCalReturnErr[uint_lsCommand];
	show_cmd_error_log(lsCommand);
	return result;
}

unsigned int get_cal_data(struct EEPROM_DRV_FD_DATA *pdata, unsigned int *pGetSensorCalData)
{
	struct STRUCT_CAM_CAL_DATA_STRUCT *pCamCalData =
				(struct STRUCT_CAM_CAL_DATA_STRUCT *)pGetSensorCalData;

	enum ENUM_CAMERA_CAM_CAL_TYPE_ENUM lsCommand = pCamCalData->Command;
	unsigned int uint_lsCommand = (unsigned int)lsCommand;
	unsigned int result = CAM_CAL_ERR_NO_ERR;
	unsigned short cam_cal_index;

	if (lsCommand >= CAMERA_CAM_CAL_DATA_LIST) {
		error_log("Invalid Command = 0x%x device_id = %u\n",
			lsCommand, pdata->sensor_cal_config.device_id);
		return CAM_CAL_ERR_NO_CMD;
	}

	if (pdata->pdrv->config_info.mp_layout_preload == NULL) {
		must_log("Preloading layout type");
		must_log("search %u layouts", cam_cal_number);
		for (cam_cal_index = 0; cam_cal_index < cam_cal_number; cam_cal_index++) {
			cam_cal_config = cam_cal_config_list[cam_cal_index];
			if ((cam_cal_config->check_layout_function != NULL) &&
			(cam_cal_config->check_layout_function(pdata, pCamCalData->sensorID,
				(unsigned int *)cam_cal_config) == CAM_CAL_ERR_NO_ERR))
				break;
		}
		if (cam_cal_index < cam_cal_number) {
			must_log("kmalloc and memcpy layout_preload\n");
			pdata->pdrv->config_info.mp_layout_preload = kmalloc(2, GFP_KERNEL);
			memcpy(pdata->pdrv->config_info.mp_layout_preload, &cam_cal_index, 2);
		}
	} else {
		must_log("Read layout type from memory. device_id(%u)", pCamCalData->deviceID);
		memcpy(&cam_cal_index, pdata->pdrv->config_info.mp_layout_preload, 2);
	}

	if (cam_cal_index < cam_cal_number) {
		cam_cal_config = cam_cal_config_list[cam_cal_index];
		must_log("cam_cal_index = %d\n", cam_cal_index);
		must_log("device_id = %u current_sensor_id = 0x%x layout type %s found",
			pCamCalData->deviceID, cam_cal_config->sensor_id, cam_cal_config->name);

		pCamCalData->DataVer = (enum ENUM_CAM_CAL_DATA_VER_ENUM)cam_cal_config->layout->data_ver;

		if ((cam_cal_config->layout->cal_layout_tbl[uint_lsCommand].Include != 0) &&
			(cam_cal_config->layout->cal_layout_tbl[uint_lsCommand].GetCalDataProcess != NULL)) {
			result =
			cam_cal_config->layout->cal_layout_tbl[uint_lsCommand].GetCalDataProcess(
			pdata,
			cam_cal_config->layout->cal_layout_tbl[uint_lsCommand].start_addr,
			cam_cal_config->layout->cal_layout_tbl[uint_lsCommand].block_size,
			pGetSensorCalData);
			return result;
		}
	} else
		must_log("device_id = %u current_sensor_id = 0x%x layout type not found",
			pCamCalData->deviceID, pCamCalData->sensorID);


	result = CamCalReturnErr[uint_lsCommand];
	show_cmd_error_log(lsCommand);
	return result;
}

int read_data(struct EEPROM_DRV_FD_DATA *pdata, unsigned int sensor_id, unsigned int device_id,
		unsigned int offset, unsigned int length, unsigned char *data)
{
	unsigned int staAddr = cam_cal_config->base_address;
	unsigned int bufSize = (cam_cal_config->preload_size > cam_cal_config->max_size)
		? cam_cal_config->max_size : cam_cal_config->preload_size;

	(void) sensor_id;

	if (cam_cal_config->enable_preload && bufSize) {
		// Preloading to memory and read from memory
		if (pdata->pdrv->config_info.mp_eeprom_preload == NULL) {
			pdata->pdrv->config_info.mp_eeprom_preload = kmalloc(bufSize, GFP_KERNEL);
			must_log("Preloading data %u bytes", bufSize);
			if (read_data_region(pdata, pdata->pdrv->config_info.mp_eeprom_preload,
					staAddr, bufSize, cam_cal_config) != bufSize) {
				error_log("Preload data failed");
				kfree(pdata->pdrv->config_info.mp_eeprom_preload);
				pdata->pdrv->config_info.mp_eeprom_preload = NULL;
			}
		} else if (!(pdata->pdrv->config_info.mp_eeprom_preload == NULL ||
				offset < staAddr || offset + length > staAddr + bufSize)) {
			must_log("Read data from memory. device_id(%u)", device_id);
			memcpy(data, pdata->pdrv->config_info.mp_eeprom_preload + offset - staAddr, length);
			return length;
		}
	}
	// Read data from EEPROM
	must_log("Read data from EEPROM");
	return read_data_region(pdata, data, offset, length, cam_cal_config);
}

unsigned int read_data_region(struct EEPROM_DRV_FD_DATA *pdata,
			unsigned char *buf,
			unsigned int offset, unsigned int size,
			struct STRUCT_CAM_CAL_CONFIG_STRUCT *cfg)
{
	unsigned int ret;
	unsigned short dts_addr;
	unsigned int sta_addr;
	unsigned int size_limit;
	struct i2c_client *client;

	if (cfg == NULL) {
		error_log("null STRUCT_CAM_CAL_CONFIG_STRUCT arg\n");
		return 0;
	}

	sta_addr = cfg->base_address;
	size_limit = (cfg->max_size > 0) ? cfg->max_size : DEFAULT_MAX_EEPROM_SIZE_8K;

	client = (version == 1) ?
		cfg->client : (pdata != NULL) ?
		pdata->pdrv->pi2c_client : NULL;

	if (client == NULL) {
		error_log("i2c_client == NULL\n");
		return 0;
	}

	if (offset < sta_addr || offset + size > sta_addr + size_limit) {
		error_log("Out of address 0x%x ~ 0x%x!!\n", sta_addr, sta_addr + size_limit - 1);
		return 0;
	}

	if (cfg->read_function) {
		must_log("i2c read 0x%02x %d %d\n", cfg->i2c_write_id, offset, size);
		if (pdata)
			mutex_lock(&pdata->pdrv->eeprom_mutex);
		dts_addr = client->addr;
		client->addr = (cfg->i2c_write_id >> 1);
		ret = cfg->read_function(client, offset, buf, size);
		client->addr = dts_addr;
		if (pdata)
			mutex_unlock(&pdata->pdrv->eeprom_mutex);
	} else {
		debug_log("no customized. i2c read 0x%02x %d %d\n", (client->addr << 1), offset, size);
		if (pdata)
			mutex_lock(&pdata->pdrv->eeprom_mutex);
		ret = Common_read_region(client, offset, buf, size);
		if (pdata)
			mutex_unlock(&pdata->pdrv->eeprom_mutex);
	}
	return ret;
}

bool get_if_use_legacy(struct EEPROM_DRV_FD_DATA *pdata)
{
	struct STRUCT_CAM_CAL_CONFIG_STRUCT *cfg;
	bool ret = false;
	int i = 0;

	for (i = 0; i < cam_cal_number; i++) {
		cfg = cam_cal_config_list[i];
		if (pdata->sensor_info.sensor_id == cfg->sensor_id)
			ret |= cfg->use_legacy;

		debug_log("[%d] current_sensor_id = 0x%x layout type %s sensor_id 0x%x ret %d",
			i, pdata->sensor_info.sensor_id, cfg->name, cfg->sensor_id, ret);
	}
	return ret;
}

int read_cam_cal(unsigned int sensor_id, unsigned char *buf,
			unsigned int offset, unsigned int size);
int read_cam_cal(unsigned int sensor_id, unsigned char *buf,
			unsigned int offset, unsigned int size)
{
	struct STRUCT_CAM_CAL_CONFIG_STRUCT *config;
	unsigned short index;

	if (version == 0) {
		debug_log("read EEPROM data in sensor driver");
		return -1;
	}

	must_log("offset = 0x%x size = 0x%x", offset, size);
	debug_log("search %u layouts", cam_cal_number);
	for (index = 0; index < cam_cal_number; index++) {
		config = cam_cal_config_list[index];
		if ((config->check_layout_function != NULL) &&
			(config->check_layout_function(NULL, sensor_id,
			(unsigned int *)config) == CAM_CAL_ERR_NO_ERR))
			break;
	}

	if (index < cam_cal_number) {
		must_log("sensor_id = 0x%x layout type %s found", sensor_id, config->name);
		if (config->read_function)
			return config->read_function(config->client, offset, buf, size);
		else
			return Common_read_region(config->client, offset, buf, size);
	}
	error_log("sensor_id = 0x%x layout type not found", sensor_id);
	return 0;
}
EXPORT_SYMBOL(read_cam_cal);
