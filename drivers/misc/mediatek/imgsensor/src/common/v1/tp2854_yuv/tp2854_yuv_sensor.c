/*
* Copyright (c) 2019 AutoChips Inc.
* Copyright (C) 2026 LibreHU
*
* This program is free software; you can redistribute it and/or modify
* it under the terms of the GNU General Public License version 2 as
* published by the Free Software Foundation.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
* GNU General Public License for more details.
*
*/

/*****************************************************************************
*
* Filename:
* ---------
*   tp2854_yuv_sensor.c
*
* Project:
* --------
*   Android P on AC8257
*
* Description:
* ------------
*   Techpoint TP2855 (4-channel HD-TVI / AHD decoder, MIPI CSI-2 4 lanes) in the "tp2854_yuv"
*   slot of the sensor list, as in the Jancar sources and in the stock UJC201 kernel (4.9.117+
*   #25 and #72: TP2855_* functions behind TP2854_YUV_SensorInit). The camera HAL keeps seeing
*   the tp2854_yuv entry; the chip answering at 0x88 must report ID 0x2855.
*   Register sequences are the Jancar ones (checked against the stock binary). Format from
*   MetaZone 0x101e2 (Jancar settings: 0 720p25, 1 1080p25, 2 720p30, 3 1080p30); 0x1019d is
*   set to 0 when a TP2855 answers (the TP9963 driver sets it to 1).
*   LibreHU changes: everything static, the 720p size is restored when the format goes back
*   from 1080p (the stock driver keeps 1080p until reboot), MetaZone read always built (Jancar
*   needed JANCAR_BOARD_COMMON from the build environment, else forced 720p30).
*
******************************************************************************/

#include <linux/videodev2.h>
#include <linux/i2c.h>
#include <linux/platform_device.h>
#include <linux/delay.h>
#include <linux/cdev.h>
#include <linux/uaccess.h>
#include <linux/fs.h>
#include <linux/atomic.h>
#include <linux/types.h>

#include "kd_camera_typedef.h"
#include "kd_imgsensor.h"
#include "kd_imgsensor_define.h"
#include "kd_imgsensor_errcode.h"

#include "tp2855_yuv_sensor.h"
#include "metazone/metazone.h"
#include "metazone/metazone_ioctl.h"

/* Camera format chosen in the Jancar settings. */
#define METAZONE_JAC_SENSOR_FORMAT	0x101e2
/* AHD decoder found: 0 = TP2855, 1 = TP9963. */
#define METAZONE_SENSOR_ID		0x1019d

#define TP2855_IMAGE_SENSOR_FHD_WIDTH	1920
#define TP2855_IMAGE_SENSOR_FHD_HEIGHT	1080

static kal_uint16 tp2855_i2c_write_id = 0x88;
static int tp2855_i2c_speed = 400;
static VIDEO_FORMAT source_format = FORMAT_MAX;

static kal_uint32 TP2855_isp_master_clock;

/* What the camera HAL is told: always 1280 x 720, per channel size below. */
static kal_uint32 input_source_width = TP2855_IMAGE_SENSOR_HD25_WIDTH;
static kal_uint32 input_source_height = TP2855_IMAGE_SENSOR_HD25_HEIGHT;
static kal_uint32 input_source_width_ch = TP2855_IMAGE_SENSOR_HD25_WIDTH;
static kal_uint32 input_source_height_ch = TP2855_IMAGE_SENSOR_HD25_HEIGHT;

static MSDK_SENSOR_CONFIG_STRUCT TP2855SensorConfigData;

#define PFX "[TP2855]"

#define LOG_INF(format, args...)    pr_info(PFX " %s " format, __func__, ##args)
#define LOG_ERR(format, args...)    pr_err(PFX " %s " format, __func__, ##args)

static struct SENSOR_VC_INFO_STRUCT SENSOR_VC_INFO[3] = {
	/* Preview mode setting */
	{0x03, 0x0a, 0x00, 0x08, 0x40, 0x00,
	 0x00, 0x1E, 0x02d0, 0x0120,/*VC0*/
	 0x01, 0x1E, 0x02d0, 0x0120,/*VC1*/
	 0x02, 0x1E, 0x02d0, 0x0120,/*VC2 LPD+RPD*/
	 0x03, 0x1E, 0x02d0, 0x0120},/*VC3*/
	/* Capture mode setting */
	{0x03, 0x0a, 0x00, 0x08, 0x40, 0x00,
	 0x00, 0x1E, 0x02d0, 0x0120,/*VC0*/
	 0x01, 0x1E, 0x02d0, 0x0120,/*VC1*/
	 0x02, 0x1E, 0x02d0, 0x0120,/*VC2 LPD+RPD*/
	 0x03, 0x1E, 0x02d0, 0x0120},/*VC3*/
	/* Video mode setting */
	{0x03, 0x0a, 0x00, 0x08, 0x40, 0x00,
	 0x00, 0x1E, 0x02d0, 0x0120,
	 0x01, 0x1E, 0x02d0, 0x0120,
	 0x02, 0x1E, 0x02d0, 0x0120,
	 0x03, 0x1E, 0x02d0, 0x0120}
};

struct tp2855_reg {
	u8 reg;
	u8 val;
};

/* Video page (0x40 = 0x04, all channels), after 0xf5. 720p: Techpoint's HD + AHD settings. */
static const struct tp2855_reg tp2855_hd_25[] = {
	{0x02, 0x42}, {0x07, 0xc0}, {0x0b, 0xc0}, {0x0c, 0x13},
	{0x0d, 0x50}, {0x15, 0x13}, {0x16, 0x15}, {0x17, 0x00},
	{0x18, 0x19}, {0x19, 0xd0}, {0x1a, 0x25}, {0x1c, 0x07},
	{0x1d, 0xbc}, {0x20, 0x30}, {0x21, 0x84}, {0x22, 0x36},
	{0x23, 0x3c}, {0x2b, 0x60}, {0x2c, 0x0a}, {0x2d, 0x30},
	{0x2e, 0x70}, {0x30, 0x48}, {0x31, 0xbb}, {0x32, 0x2e},
	{0x33, 0x90}, {0x35, 0x25}, {0x38, 0x00}, {0x39, 0x18},
	{0x02, 0x46}, {0x0d, 0x71}, {0x20, 0x40}, {0x21, 0x46},
	{0x25, 0xfe}, {0x26, 0x01}, {0x2c, 0x3a}, {0x2d, 0x5a},
	{0x2e, 0x40}, {0x30, 0x9e}, {0x31, 0x20}, {0x32, 0x10},
	{0x33, 0x90},
};

static const struct tp2855_reg tp2855_hd_30[] = {
	{0x02, 0x42}, {0x07, 0xc0}, {0x0b, 0xc0}, {0x0c, 0x13},
	{0x0d, 0x50}, {0x15, 0x13}, {0x16, 0x15}, {0x17, 0x00},
	{0x18, 0x19}, {0x19, 0xd0}, {0x1a, 0x25}, {0x1c, 0x06},
	{0x1d, 0x72}, {0x20, 0x30}, {0x21, 0x84}, {0x22, 0x36},
	{0x23, 0x3c}, {0x2b, 0x60}, {0x2c, 0x0a}, {0x2d, 0x30},
	{0x2e, 0x70}, {0x30, 0x48}, {0x31, 0xbb}, {0x32, 0x2e},
	{0x33, 0x90}, {0x35, 0x25}, {0x38, 0x00}, {0x39, 0x18},
	{0x02, 0x46}, {0x0d, 0x70}, {0x20, 0x40}, {0x21, 0x46},
	{0x25, 0xfe}, {0x26, 0x01}, {0x2c, 0x3a}, {0x2d, 0x5a},
	{0x2e, 0x40}, {0x30, 0x9d}, {0x31, 0xca}, {0x32, 0x01},
	{0x33, 0xd0},
};

static const struct tp2855_reg tp2855_fhd_25[] = {
	{0x02, 0x40}, {0x07, 0xc0}, {0x0b, 0xc0}, {0x0c, 0x03},
	{0x0d, 0x50}, {0x15, 0x03}, {0x16, 0xd2}, {0x17, 0x80},
	{0x18, 0x29}, {0x19, 0x38}, {0x1a, 0x47}, {0x1c, 0x0a},
	{0x1d, 0x50}, {0x20, 0x30}, {0x21, 0x84}, {0x22, 0x36},
	{0x23, 0x3c}, {0x2b, 0x60}, {0x2c, 0x0a}, {0x2d, 0x30},
	{0x2e, 0x70}, {0x30, 0x48}, {0x31, 0xbb}, {0x32, 0x2e},
	{0x33, 0x90}, {0x35, 0x05}, {0x38, 0x00}, {0x39, 0x1c},
	{0x02, 0x44}, {0x0d, 0x73}, {0x15, 0x01}, {0x16, 0xf0},
	{0x20, 0x3c}, {0x21, 0x46}, {0x25, 0xfe}, {0x26, 0x0d},
	{0x2c, 0x3a}, {0x2d, 0x54}, {0x2e, 0x40}, {0x30, 0xa5},
	{0x31, 0x86}, {0x32, 0xfb}, {0x33, 0x60},
};

static const struct tp2855_reg tp2855_fhd_30[] = {
	{0x02, 0x40}, {0x07, 0xc0}, {0x0b, 0xc0}, {0x0c, 0x03},
	{0x0d, 0x50}, {0x15, 0x03}, {0x16, 0xd2}, {0x17, 0x80},
	{0x18, 0x29}, {0x19, 0x38}, {0x1a, 0x47}, {0x1c, 0x08},
	{0x1d, 0x98}, {0x20, 0x30}, {0x21, 0x84}, {0x22, 0x36},
	{0x23, 0x3c}, {0x2b, 0x60}, {0x2c, 0x0a}, {0x2d, 0x30},
	{0x2e, 0x70}, {0x30, 0x48}, {0x31, 0xbb}, {0x32, 0x2e},
	{0x33, 0x90}, {0x35, 0x05}, {0x38, 0x00}, {0x39, 0x1c},
	{0x02, 0x44}, {0x0d, 0x72}, {0x15, 0x01}, {0x16, 0xf0},
	{0x20, 0x38}, {0x21, 0x46}, {0x25, 0xfe}, {0x26, 0x0d},
	{0x2c, 0x3a}, {0x2d, 0x54}, {0x2e, 0x40}, {0x30, 0xa5},
	{0x31, 0x95}, {0x32, 0xe0}, {0x33, 0x60},
};

/* MIPI page: 4 lanes, then CSI-2 output on and back to the video page. */
static const struct tp2855_reg tp2855_mipi_out[] = {
	{0x40, 0x08}, {0x01, 0xf0}, {0x02, 0x01}, {0x08, 0x0f},
	{0x20, 0x44}, {0x34, 0xe4}, {0x15, 0x0c}, {0x25, 0x08},
	{0x26, 0x06}, {0x27, 0x11}, {0x29, 0x0a}, {0x33, 0x07},
	{0x33, 0x00}, {0x14, 0x33}, {0x14, 0xb3}, {0x14, 0x33},
	{0x23, 0x02}, {0x23, 0x00}, {0x40, 0x04},
};

static kal_uint16 TP2855_read_cmos_sensor(kal_uint32 addr)
{
	kal_uint16 get_byte = 0;

	char pu_send_cmd[1] = { (char)(addr & 0xFF) };

	iReadRegI2C(pu_send_cmd, 1, (u8 *) &get_byte, 1, tp2855_i2c_write_id);

	return get_byte;
}

static int TP2855_write_cmos_sensor(kal_uint32 addr, kal_uint32 para)
{
	char pu_send_cmd[2] = { (char)(addr & 0xFF), (char)(para & 0xFF) };

	return iWriteRegI2CTiming(
		pu_send_cmd, 2, tp2855_i2c_write_id, tp2855_i2c_speed);
}

static void TP2855_write_table(const struct tp2855_reg *tbl, int n)
{
	int i;

	for (i = 0; i < n; i++)
		TP2855_write_cmos_sensor(tbl[i].reg, tbl[i].val);
}

static void jac_set_params(void)
{
	if ((source_format == FHD_25) || (source_format == FHD_30)) {
		input_source_width_ch = TP2855_IMAGE_SENSOR_FHD_WIDTH;
		input_source_height_ch = TP2855_IMAGE_SENSOR_FHD_HEIGHT;
	} else {
		input_source_width_ch = TP2855_IMAGE_SENSOR_HD25_WIDTH;
		input_source_height_ch = TP2855_IMAGE_SENSOR_HD25_HEIGHT;
	}
	LOG_INF("input_source_width = %d,input_source_height = %d\n",
		input_source_width_ch, input_source_height_ch);
}

static void jac_detect_format_from_metazone(void)
{
	unsigned int value = 0;

	if (MZ_SUCCESS != MetaZone_Read(METAZONE_JAC_SENSOR_FORMAT, &value))
		LOG_ERR("TP2855 YUV metazone read fail\n");
	else
		LOG_INF("metazone value = %d\n", value);

	switch (value) {
	case 1:
		source_format = FHD_25;
		break;
	case 2:
		source_format = HD_30;
		break;
	case 3:
		source_format = FHD_30;
		break;
	default:
		source_format = HD_25;
		break;
	}
}

static void TP2855_Sensor_Init(void)
{
	unsigned char tmp;

	LOG_INF("source_format = %d\n", source_format);
	switch (source_format) {
	case HD_25:
	case HD_30:
		TP2855_write_cmos_sensor(0x40, 0x04); /* video page, write all */
		tmp = TP2855_read_cmos_sensor(0xf5);
		TP2855_write_cmos_sensor(0xf5, tmp | 0x0f);
		if (source_format == HD_25)
			TP2855_write_table(tp2855_hd_25, ARRAY_SIZE(tp2855_hd_25));
		else
			TP2855_write_table(tp2855_hd_30, ARRAY_SIZE(tp2855_hd_30));
		break;
	case FHD_25:
	case FHD_30:
		TP2855_write_cmos_sensor(0x40, 0x04); /* video page, write all */
		TP2855_write_cmos_sensor(0xf5, 0xf0);
		if (source_format == FHD_25)
			TP2855_write_table(tp2855_fhd_25, ARRAY_SIZE(tp2855_fhd_25));
		else
			TP2855_write_table(tp2855_fhd_30, ARRAY_SIZE(tp2855_fhd_30));
		break;
	default:
		break;
	}

	TP2855_write_table(tp2855_mipi_out, ARRAY_SIZE(tp2855_mipi_out));
}

static UINT32 TP2855_GetSensorID(uint32_t *sensorId)
{
	int retry = 3;
	unsigned int metazone_sensor_id_value = 0;

	do {
		*sensorId = ((TP2855_read_cmos_sensor(0xfe) << 8) | TP2855_read_cmos_sensor(0xff));
		LOG_INF("sensor id = 0x%x\n", *sensorId);
		if (*sensorId == SENSOR_ID)
			break;
		retry--;
	} while (retry > 0);

	if (*sensorId != SENSOR_ID) {
		*sensorId = 0xFFFFFFFF;
		return ERROR_SENSOR_CONNECT_FAIL;
	}

	if (MZ_SUCCESS != MetaZone_Read(METAZONE_SENSOR_ID, &metazone_sensor_id_value)) {
		LOG_ERR("metazone read fail\n");
	} else {
		if (metazone_sensor_id_value != 0) {
			MetaZone_Write(METAZONE_SENSOR_ID, 0);
			MetaZone_Flush(1);
		}
		LOG_INF("metazone_sensor_id = %d\n", metazone_sensor_id_value);
	}
	return ERROR_NONE;
}

static UINT32 TP2855Preview(MSDK_SENSOR_EXPOSURE_WINDOW_STRUCT *image_window,
		MSDK_SENSOR_CONFIG_STRUCT *sensor_config_data)
{
	LOG_INF("Enter\n");

	image_window->GrabStartX = 0;
	image_window->GrabStartY = 0;
	image_window->ExposureWindowWidth = input_source_width;
	image_window->ExposureWindowHeight = input_source_height;

	memcpy(&TP2855SensorConfigData, sensor_config_data, sizeof(MSDK_SENSOR_CONFIG_STRUCT));

	LOG_INF("Leave\n");
	return ERROR_NONE;
}

static UINT32 TP2855Capture(MSDK_SENSOR_EXPOSURE_WINDOW_STRUCT *image_window,
		MSDK_SENSOR_CONFIG_STRUCT *sensor_config_data)
{
	LOG_INF("Enter\n");

	image_window->GrabStartX = 0;
	image_window->GrabStartY = 0;
	image_window->ExposureWindowWidth = input_source_width;
	image_window->ExposureWindowHeight = input_source_height;

	memcpy(&TP2855SensorConfigData, sensor_config_data, sizeof(MSDK_SENSOR_CONFIG_STRUCT));
	LOG_INF("Leave\n");
	return ERROR_NONE;
}

static UINT32 TP2855GetResolution(MSDK_SENSOR_RESOLUTION_INFO_STRUCT *pSensorResolution)
{
	pSensorResolution->SensorFullWidth = input_source_width;
	pSensorResolution->SensorFullHeight = input_source_height;
	pSensorResolution->SensorPreviewWidth = input_source_width;
	pSensorResolution->SensorPreviewHeight = input_source_height;
	pSensorResolution->SensorVideoWidth = input_source_width;
	pSensorResolution->SensorVideoHeight = input_source_height;
	pSensorResolution->SensorCh0Width = input_source_width_ch;
	pSensorResolution->SensorCh0Height = input_source_height_ch;
	pSensorResolution->SensorCh1Width = input_source_width_ch;
	pSensorResolution->SensorCh1Height = input_source_height_ch;
	pSensorResolution->SensorCh2Width = input_source_width_ch;
	pSensorResolution->SensorCh2Height = input_source_height_ch;
	pSensorResolution->SensorCh3Width = input_source_width_ch;
	pSensorResolution->SensorCh3Height = input_source_height_ch;

	return ERROR_NONE;
}

static UINT32 TP2855Open(void)
{
	int i;
	UINT32 sensor_id = 0;

	LOG_INF("TP2855Open Enter\n");

	/* Stock: 3 checks in a row (each one already retries 3 times). */
	for (i = 0; i < 3; i++) {
		TP2855_GetSensorID(&sensor_id);
		if (sensor_id != SENSOR_ID) {
			LOG_INF("TP2855 YUV read sensor id failed\n");
			return ERROR_SENSOR_CONNECT_FAIL;
		}
	}
	jac_detect_format_from_metazone();
	jac_set_params();
	TP2855_Sensor_Init();
	LOG_INF("TP2855Open leave\n");
	return ERROR_NONE;
}

static UINT32 TP2855Close(void)
{
	LOG_INF("TP2855Close\n");
	return ERROR_NONE;
}

static SIGNAL_STATUS TP2855_Get_SignalStatus(unsigned int ch)
{
	UINT32 value;

	if (ch > 3)
		ch = 0;
	TP2855_write_cmos_sensor(0x40, ch);
	value = TP2855_read_cmos_sensor(0x01);

	return (value == 0x7a) ? SIGNAL_READY : SIGNAL_LOST;
}

static UINT32 TP2855GetInfo(enum MSDK_SCENARIO_ID_ENUM ScenarioId,
		MSDK_SENSOR_INFO_STRUCT *pSensorInfo,
		MSDK_SENSOR_CONFIG_STRUCT *pSensorConfigData)
{
	pSensorInfo->SensorPreviewResolutionX = input_source_width;
	pSensorInfo->SensorPreviewResolutionY = input_source_height;
	pSensorInfo->SensorFullResolutionX = input_source_width;
	pSensorInfo->SensorFullResolutionY = input_source_height;
	pSensorInfo->SensorCameraPreviewFrameRate = 30;
	pSensorInfo->SensorVideoFrameRate = 30;
	pSensorInfo->SensorStillCaptureFrameRate = 10;
	pSensorInfo->SensorWebCamCaptureFrameRate = 15;

	pSensorInfo->SensorResetActiveHigh = FALSE;
	pSensorInfo->SensorResetDelayCount = 1;

	pSensorInfo->SensorOutputDataFormat = SENSOR_OUTPUT_FORMAT_YUYV;

	pSensorInfo->SensorClockPolarity = SENSOR_CLOCK_POLARITY_LOW;
	pSensorInfo->SensorClockFallingPolarity = SENSOR_CLOCK_POLARITY_LOW;
	pSensorInfo->SensorHsyncPolarity = SENSOR_CLOCK_POLARITY_LOW;
	pSensorInfo->SensorVsyncPolarity = SENSOR_CLOCK_POLARITY_LOW;

	pSensorInfo->SensorInterruptDelayLines = 1;
	pSensorInfo->CaptureDelayFrame = 5;
	pSensorInfo->PreviewDelayFrame = 13;
	pSensorInfo->VideoDelayFrame = 5;
	pSensorInfo->YUVAwbDelayFrame = 0;
	pSensorInfo->YUVEffectDelayFrame = 0;
	pSensorInfo->AESensorGainDelayFrame = 0;
	pSensorInfo->AEISPGainDelayFrame = 0;
	pSensorInfo->SensorModeNum = 5;

	pSensorInfo->SensorMasterClockSwitch = 0;
	pSensorInfo->SensorDrivingCurrent = ISP_DRIVING_6MA;
	pSensorInfo->SensroInterfaceType = SENSOR_INTERFACE_TYPE_MIPI;
	pSensorInfo->SensorMIPILaneNumber = SENSOR_MIPI_4_LANE;
	pSensorInfo->MIPIDataLowPwr2HighSpeedTermDelayCount = 0;
	pSensorInfo->MIPICLKLowPwr2HighSpeedTermDelayCount = 0;
	pSensorInfo->SensorWidthSampling = 0;  /* 0 is default 1x */
	pSensorInfo->SensorHightSampling = 0;  /* 0 is default 1x */
	pSensorInfo->SensorPacketECCOrder = 1;
	pSensorInfo->MIPIDataLowPwr2HighSpeedSettleDelayCount = 30;

	pSensorInfo->SettleDelayMode = MIPI_SETTLEDELAY_MANUAL;
	pSensorInfo->MIPIsensorType = MIPI_OPHY_NCSI2;

	/* Same timing for every scenario. */
	pSensorInfo->SensorClockFreq = 24;
	pSensorInfo->SensorClockDividCount = 3;
	pSensorInfo->SensorClockRisingCount = 0;
	pSensorInfo->SensorClockFallingCount = 2;
	pSensorInfo->SensorPixelClockCount = 3;
	pSensorInfo->SensorDataLatchCount = 2;
	pSensorInfo->SensorGrabStartX = 0;
	pSensorInfo->SensorGrabStartY = 0;

	memcpy(pSensorConfigData, &TP2855SensorConfigData, sizeof(MSDK_SENSOR_CONFIG_STRUCT));

	return ERROR_NONE;
}

static UINT32 TP2855Control(enum MSDK_SCENARIO_ID_ENUM ScenarioId,
		MSDK_SENSOR_EXPOSURE_WINDOW_STRUCT *pImageWindow,
		MSDK_SENSOR_CONFIG_STRUCT *pSensorConfigData)
{
	LOG_INF("Enter, ScenarioId = %d\n", ScenarioId);
	switch (ScenarioId) {
	case MSDK_SCENARIO_ID_CAMERA_PREVIEW:
	case MSDK_SCENARIO_ID_VIDEO_PREVIEW:
		TP2855Preview(pImageWindow, pSensorConfigData);
		break;
	case MSDK_SCENARIO_ID_CAMERA_CAPTURE_JPEG:
		TP2855Capture(pImageWindow, pSensorConfigData);
		break;
	default:
		break;
	}

	LOG_INF("Leave\n");

	return ERROR_NONE;
}

static void TP2855_Set_Picture(unsigned long long *feature_data, kal_uint32 reg)
{
	unsigned int channel = (unsigned int)feature_data[0];
	unsigned int value = (unsigned int)feature_data[1];

	LOG_INF("Channel is %d, register 0x%x value is %d\n", channel, reg, value);
	TP2855_write_cmos_sensor(0x40, channel);
	TP2855_write_cmos_sensor(reg, value);
}

static UINT32 TP2855FeatureControl(MSDK_SENSOR_FEATURE_ENUM FeatureId,
		UINT8 *pFeaturePara, UINT32 *pFeatureParaLen)
{
	UINT16 *pFeatureReturnPara16 = (UINT16 *) pFeaturePara;
	UINT32 *pFeatureReturnPara32 = (UINT32 *) pFeaturePara;
	UINT32 *pFeatureData32 = (UINT32 *) pFeaturePara;
	MSDK_SENSOR_CONFIG_STRUCT *pSensorConfigData = (MSDK_SENSOR_CONFIG_STRUCT *) pFeaturePara;
	MSDK_SENSOR_REG_INFO_STRUCT *pSensorRegData = (MSDK_SENSOR_REG_INFO_STRUCT *) pFeaturePara;
	struct SENSOR_VC_INFO_STRUCT *pvcinfo;
	unsigned long long *feature_data = (unsigned long long *)pFeaturePara;

	switch (FeatureId) {
	case SENSOR_FEATURE_GET_RESOLUTION:
	case SENSOR_FEATURE_GET_PERIOD:
		*pFeatureReturnPara16++ = input_source_width;
		*pFeatureReturnPara16 = input_source_height;
		*pFeatureParaLen = 4;
		break;
	case SENSOR_FEATURE_GET_PIXEL_CLOCK_FREQ:
		*pFeatureReturnPara32 = 648000000;
		*pFeatureParaLen = 4;
		break;
	case SENSOR_FEATURE_SET_ISP_MASTER_CLOCK_FREQ:
		TP2855_isp_master_clock = *pFeatureData32;
		break;
	case SENSOR_FEATURE_SET_REGISTER:
		TP2855_write_cmos_sensor(pSensorRegData->RegAddr, pSensorRegData->RegData);
		break;
	case SENSOR_FEATURE_GET_REGISTER:
		pSensorRegData->RegData = TP2855_read_cmos_sensor(pSensorRegData->RegAddr);
		break;
	case SENSOR_FEATURE_GET_CONFIG_PARA:
		memcpy(pSensorConfigData, &TP2855SensorConfigData, sizeof(MSDK_SENSOR_CONFIG_STRUCT));
		*pFeatureParaLen = sizeof(MSDK_SENSOR_CONFIG_STRUCT);
		break;
	case SENSOR_FEATURE_SET_CCT_REGISTER:
	case SENSOR_FEATURE_SET_ENG_REGISTER:
	case SENSOR_FEATURE_GET_REGISTER_DEFAULT:
	case SENSOR_FEATURE_CAMERA_PARA_TO_SENSOR:
	case SENSOR_FEATURE_SENSOR_TO_CAMERA_PARA:
	case SENSOR_FEATURE_GET_GROUP_COUNT:
		*pFeatureReturnPara32 = 0;
		*pFeatureParaLen = 4;
		break;
	case SENSOR_FEATURE_GET_LENS_DRIVER_ID:
		*pFeatureReturnPara32 = LENS_DRIVER_ID_DO_NOT_CARE;
		*pFeatureParaLen = 4;
		break;
	case SENSOR_FEATURE_CHECK_SENSOR_ID:
		TP2855_GetSensorID(pFeatureData32);
		break;
	case SENSOR_FEATURE_GET_VC_INFO:
		LOG_INF("SENSOR_FEATURE_GET_VC_INFO %d\n", (UINT16) *feature_data);
		pvcinfo = (struct SENSOR_VC_INFO_STRUCT *) (uintptr_t) (*(feature_data + 1));
		switch (*pFeatureData32) {
		case MSDK_SCENARIO_ID_CAMERA_CAPTURE_JPEG:
			memcpy((void *)pvcinfo, (void *)&SENSOR_VC_INFO[1],
				sizeof(struct SENSOR_VC_INFO_STRUCT));
			break;
		case MSDK_SCENARIO_ID_VIDEO_PREVIEW:
			memcpy((void *)pvcinfo, (void *)&SENSOR_VC_INFO[2],
				sizeof(struct SENSOR_VC_INFO_STRUCT));
			break;
		case MSDK_SCENARIO_ID_CAMERA_PREVIEW:
		default:
			memcpy((void *)pvcinfo, (void *)&SENSOR_VC_INFO[0],
				sizeof(struct SENSOR_VC_INFO_STRUCT));
			break;
		}
		break;
	case SENSOR_FEATURE_GET_PIXEL_RATE:
		*(MUINT32 *)(uintptr_t)(*(feature_data + 1)) = 364500000;
		break;
	case SENSOR_FEATURE_GET_MIPI_PIXEL_RATE:
		*(MUINT32 *)(uintptr_t)(*(feature_data + 1)) = 648000000;
		break;
	case SENSOR_FEATURE_GET_DEFAULT_FRAME_RATE_BY_SCENARIO:
		*(MUINT32 *)(uintptr_t)(*(feature_data + 1)) = 250;
		break;
	case SENSOR_FEATURE_GET_CH0_SIGNAL_STATUS:
		*pFeatureData32 = TP2855_Get_SignalStatus(0);
		break;
	case SENSOR_FEATURE_GET_CH1_SIGNAL_STATUS:
		*pFeatureData32 = TP2855_Get_SignalStatus(1);
		break;
	case SENSOR_FEATURE_GET_CH2_SIGNAL_STATUS:
		*pFeatureData32 = TP2855_Get_SignalStatus(2);
		break;
	case SENSOR_FEATURE_GET_CH3_SIGNAL_STATUS:
		*pFeatureData32 = TP2855_Get_SignalStatus(3);
		break;
	case SENSOR_FEATURE_SET_BRIGHTNESS_VALUE:
		TP2855_Set_Picture(feature_data, 0x10); /* default 0, -64..63 */
		break;
	case SENSOR_FEATURE_SET_CONTRAST_VALUE:
		TP2855_Set_Picture(feature_data, 0x11); /* default 64, 0..127 */
		break;
	case SENSOR_FEATURE_SET_SATURATION_VALUE:
		TP2855_Set_Picture(feature_data, 0x12); /* default 64, 0..127 */
		break;
	case SENSOR_FEATURE_SET_HUE_VALUE:
		TP2855_Set_Picture(feature_data, 0x13); /* default 0, -128..127 */
		break;
	default:
		break;
	}
	return ERROR_NONE;
}

static struct SENSOR_FUNCTION_STRUCT sensor_func = {
	TP2855Open,
	TP2855GetInfo,
	TP2855GetResolution,
	TP2855FeatureControl,
	TP2855Control,
	TP2855Close
};

UINT32 TP2854_YUV_SensorInit(struct SENSOR_FUNCTION_STRUCT **pfFunc)
{
	if (pfFunc != NULL)
		*pfFunc = &sensor_func;
	return ERROR_NONE;
}
