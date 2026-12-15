/*
* Copyright (c) 2019 AutoChips Inc.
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
*   tp9963_yuv_Sensor.c
*
* Project:
* --------
*   Android P on AC8257
 *
 * Description:
 * ------------
 *   Image sensor driver function
 *
 * Author:
 * -------
 *   Atc0168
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
#include "metazone/metazone.h"
#include "metazone/metazone_ioctl.h"


#include "kd_camera_typedef.h"
#include "kd_imgsensor.h"
#include "kd_imgsensor_define.h"
#include "kd_imgsensor_errcode.h"

#include "tp9963_yuv_sensor.h"

/****************************Modify Following Strings for Debug****************************/
#define PFX "[TP9963]"

/****************************   Modify end    *******************************************/
#define LOG_DBG(format, args...)    pr_debug(PFX " %s " format, __FUNCTION__, ##args)
#define LOG_INF(format, args...)    pr_err(PFX " %s " format, __FUNCTION__, ##args)
#define LOG_ERR(format, args...)    pr_err(PFX " %s " format, __FUNCTION__, ##args)

#define METAZONE_AHD_FORMAT_DEFAULT             0x10045
#define METAZONE_SENSOR_ID         0x1019D

static kal_uint16 tp9963_i2c_write_id = 0x8A;
static int tp9963_i2c_speed = 200;
static VIDEO_FORMAT source_format = FORMAT_MAX;
kal_uint32 TP9963_isp_master_clock;


static kal_uint32 input_source_width = TP9963_IMAGE_SENSOR_HD30_WIDTH;
static kal_uint32 input_source_height = TP9963_IMAGE_SENSOR_HD30_HEIGHT;
static kal_uint32 input_source_fps = TP9963_FPS_30;
static kal_uint32 input_source_width_ch = TP9963_IMAGE_SENSOR_HD30_WIDTH;
static kal_uint32 input_source_height_ch = TP9963_IMAGE_SENSOR_HD30_HEIGHT;
static int interlace_flag[4] = {0};

MSDK_SENSOR_CONFIG_STRUCT TP9963SensorConfigData;


static kal_uint16 TP9963_read_cmos_sensor(kal_uint32 addr)
{
	kal_uint16 get_byte = 0;

	char pu_send_cmd[1] = { (char)(addr & 0xFF) };

	iReadRegI2C(pu_send_cmd, 1, (u8 *) &get_byte, 1, tp9963_i2c_write_id);

	return get_byte;
}

static int TP9963_write_cmos_sensor(kal_uint32 addr, kal_uint32 para)
{
	char pu_send_cmd[2] = { (char)(addr & 0xFF), (char)(para & 0xFF) };

	return iWriteRegI2CTiming(
		pu_send_cmd, 2, tp9963_i2c_write_id, tp9963_i2c_speed);
}

/////////////////////////////////
//ch: video channel
//fmt: PAL/NTSC/HD25/HD30
//std: STD_TVI/STD_HDA
////////////////////////////////
static void TP9963_decoder_init(unsigned char ch,unsigned char fmt,unsigned char std)
{
	unsigned char tmp;
const unsigned char REG42_43[]={0x01,0x02,0x00,0x00,0x03};
const unsigned char MASK42_43[]={0xfe,0xfd,0xff,0xff,0xfc};

	TP9963_write_cmos_sensor(0x40, ch);
	TP9963_write_cmos_sensor(0x06, 0x12); //default value			
	TP9963_write_cmos_sensor(0x50, 0x00); //VIN1/3
	TP9963_write_cmos_sensor(0x51, 0x00); //	
	TP9963_write_cmos_sensor(0x54, 0x03); 	
	if(FORMAT_PAL == fmt)
	{
		tmp = TP9963_read_cmos_sensor(0x42);
		tmp |= REG42_43[ch];
		TP9963_write_cmos_sensor(0x42, tmp);

		tmp = TP9963_read_cmos_sensor(0x43);
		tmp &= MASK42_43[ch];
		TP9963_write_cmos_sensor(0x43, tmp);
		
		TP9963_write_cmos_sensor(0x06, 0x32);		
		TP9963_write_cmos_sensor(0x02, 0x47);
		TP9963_write_cmos_sensor(0x07, 0x80); 
		TP9963_write_cmos_sensor(0x0b, 0x80);  				
		TP9963_write_cmos_sensor(0x0c, 0x13); 
		TP9963_write_cmos_sensor(0x0d, 0x51);  

		TP9963_write_cmos_sensor(0x15, 0x03);
		TP9963_write_cmos_sensor(0x16, 0xf0); 
		TP9963_write_cmos_sensor(0x17, 0xa0); 
		TP9963_write_cmos_sensor(0x18, 0x17);
		TP9963_write_cmos_sensor(0x19, 0x20);
		TP9963_write_cmos_sensor(0x1a, 0x15);				
		TP9963_write_cmos_sensor(0x1c, 0x06);
		TP9963_write_cmos_sensor(0x1d, 0xc0);
	
		TP9963_write_cmos_sensor(0x20, 0x48);  
		TP9963_write_cmos_sensor(0x21, 0x84); 
		TP9963_write_cmos_sensor(0x22, 0x37);
		TP9963_write_cmos_sensor(0x23, 0x3f);

		TP9963_write_cmos_sensor(0x2b, 0x70);  
		TP9963_write_cmos_sensor(0x2c, 0x2a); 
		TP9963_write_cmos_sensor(0x2d, 0x4b);
		TP9963_write_cmos_sensor(0x2e, 0x56);

		TP9963_write_cmos_sensor(0x30, 0x7a);  
		TP9963_write_cmos_sensor(0x31, 0x4a); 
		TP9963_write_cmos_sensor(0x32, 0x4d);
		TP9963_write_cmos_sensor(0x33, 0xfb);	
		
		TP9963_write_cmos_sensor(0x35, 0x65); 
		
		TP9963_write_cmos_sensor(0x39, 0x04); 		
	}
	else if(FORMAT_NTSC == fmt)
	{
		tmp = TP9963_read_cmos_sensor(0x42);
		tmp |= REG42_43[ch];
		TP9963_write_cmos_sensor(0x42, tmp);

		tmp = TP9963_read_cmos_sensor(0x43);
		tmp &= MASK42_43[ch];
		TP9963_write_cmos_sensor(0x43, tmp);
				
		TP9963_write_cmos_sensor(0x02, 0x47);
		TP9963_write_cmos_sensor(0x07, 0x80); 
		TP9963_write_cmos_sensor(0x0b, 0x80);  				
		TP9963_write_cmos_sensor(0x0c, 0x13); 
		TP9963_write_cmos_sensor(0x0d, 0x50);  

		TP9963_write_cmos_sensor(0x15, 0x03);
		TP9963_write_cmos_sensor(0x16, 0xd6); 
		TP9963_write_cmos_sensor(0x17, 0xa0); 
		TP9963_write_cmos_sensor(0x18, 0x12);
		TP9963_write_cmos_sensor(0x19, 0xf0);
		TP9963_write_cmos_sensor(0x1a, 0x05);				
		TP9963_write_cmos_sensor(0x1c, 0x06);
		TP9963_write_cmos_sensor(0x1d, 0xb4);
	
		TP9963_write_cmos_sensor(0x20, 0x40);  
		TP9963_write_cmos_sensor(0x21, 0x84); 
		TP9963_write_cmos_sensor(0x22, 0x36);
		TP9963_write_cmos_sensor(0x23, 0x3c);

		TP9963_write_cmos_sensor(0x2b, 0x70);  
		TP9963_write_cmos_sensor(0x2c, 0x2a); 
		TP9963_write_cmos_sensor(0x2d, 0x4b);
		TP9963_write_cmos_sensor(0x2e, 0x57);

		TP9963_write_cmos_sensor(0x30, 0x62);  
		TP9963_write_cmos_sensor(0x31, 0xbb); 
		TP9963_write_cmos_sensor(0x32, 0x96);
		TP9963_write_cmos_sensor(0x33, 0xcb);
		
		TP9963_write_cmos_sensor(0x35, 0x65); 
		
		TP9963_write_cmos_sensor(0x39, 0x04); 	
	}
	else if(FORMAT_HD_25 == fmt)
	{
		tmp = TP9963_read_cmos_sensor(0x42);
		tmp |= REG42_43[ch];
		TP9963_write_cmos_sensor(0x42, tmp);

		tmp = TP9963_read_cmos_sensor(0x43);
		tmp &= MASK42_43[ch];
		TP9963_write_cmos_sensor(0x43, tmp);
				
		TP9963_write_cmos_sensor(0x02, 0x42);
		TP9963_write_cmos_sensor(0x07, 0xc0); 
		TP9963_write_cmos_sensor(0x0b, 0xc0);  		
		TP9963_write_cmos_sensor(0x0c, 0x13); 
		TP9963_write_cmos_sensor(0x0d, 0x50);  

		TP9963_write_cmos_sensor(0x15, 0x13);
		TP9963_write_cmos_sensor(0x16, 0x15); 
		TP9963_write_cmos_sensor(0x17, 0x00); 
		TP9963_write_cmos_sensor(0x18, 0x19);
		TP9963_write_cmos_sensor(0x19, 0xd0);
		TP9963_write_cmos_sensor(0x1a, 0x25);			
		TP9963_write_cmos_sensor(0x1c, 0x07);  //1280*720, 25fps
		TP9963_write_cmos_sensor(0x1d, 0xbc);  //1280*720, 25fps

		TP9963_write_cmos_sensor(0x20, 0x30);  
		TP9963_write_cmos_sensor(0x21, 0x84); 
		TP9963_write_cmos_sensor(0x22, 0x36);
		TP9963_write_cmos_sensor(0x23, 0x3c);

		TP9963_write_cmos_sensor(0x2b, 0x60);  
		TP9963_write_cmos_sensor(0x2c, 0x0a); 
		TP9963_write_cmos_sensor(0x2d, 0x30);
		TP9963_write_cmos_sensor(0x2e, 0x70);

		TP9963_write_cmos_sensor(0x30, 0x48);  
		TP9963_write_cmos_sensor(0x31, 0xbb); 
		TP9963_write_cmos_sensor(0x32, 0x2e);
		TP9963_write_cmos_sensor(0x33, 0x90);
		
		TP9963_write_cmos_sensor(0x35, 0x25); 
		TP9963_write_cmos_sensor(0x39, 0x08); 

		if(STD_HDA == std)
		{
    	TP9963_write_cmos_sensor(0x02, 0x46);

    	TP9963_write_cmos_sensor(0x0d, 0x71);

    	TP9963_write_cmos_sensor(0x20, 0x40);
    	TP9963_write_cmos_sensor(0x21, 0x46);

    	TP9963_write_cmos_sensor(0x25, 0xfe);
    	TP9963_write_cmos_sensor(0x26, 0x01);

    	TP9963_write_cmos_sensor(0x2c, 0x3a);
    	TP9963_write_cmos_sensor(0x2d, 0x5a);
    	TP9963_write_cmos_sensor(0x2e, 0x40);

    	TP9963_write_cmos_sensor(0x30, 0x9e);
    	TP9963_write_cmos_sensor(0x31, 0x20);
    	TP9963_write_cmos_sensor(0x32, 0x10);
    	TP9963_write_cmos_sensor(0x33, 0x90);
		}	
	}
	else if(FORMAT_HD_30 == fmt)
	{
		tmp = TP9963_read_cmos_sensor(0x42);
		tmp |= REG42_43[ch];
		TP9963_write_cmos_sensor(0x42, tmp);

		tmp = TP9963_read_cmos_sensor(0x43);
		tmp &= MASK42_43[ch];
		TP9963_write_cmos_sensor(0x43, tmp);
				
		TP9963_write_cmos_sensor(0x02, 0x42);
		TP9963_write_cmos_sensor(0x07, 0xc0); 
		TP9963_write_cmos_sensor(0x0b, 0xc0);  		
		TP9963_write_cmos_sensor(0x0c, 0x13); 
		TP9963_write_cmos_sensor(0x0d, 0x50);  

		TP9963_write_cmos_sensor(0x15, 0x13);
		TP9963_write_cmos_sensor(0x16, 0x15); 
		TP9963_write_cmos_sensor(0x17, 0x00); 
		TP9963_write_cmos_sensor(0x18, 0x19);
		TP9963_write_cmos_sensor(0x19, 0xd0);
		TP9963_write_cmos_sensor(0x1a, 0x25);			
		TP9963_write_cmos_sensor(0x1c, 0x06);  //1280*720, 30fps
		TP9963_write_cmos_sensor(0x1d, 0x72);  //1280*720, 30fps

		TP9963_write_cmos_sensor(0x20, 0x30);  
		TP9963_write_cmos_sensor(0x21, 0x84); 
		TP9963_write_cmos_sensor(0x22, 0x36);
		TP9963_write_cmos_sensor(0x23, 0x3c);

		TP9963_write_cmos_sensor(0x2b, 0x60);  
		TP9963_write_cmos_sensor(0x2c, 0x0a); 
		TP9963_write_cmos_sensor(0x2d, 0x30);
		TP9963_write_cmos_sensor(0x2e, 0x70);

		TP9963_write_cmos_sensor(0x30, 0x48);  
		TP9963_write_cmos_sensor(0x31, 0xbb); 
		TP9963_write_cmos_sensor(0x32, 0x2e);
		TP9963_write_cmos_sensor(0x33, 0x90);
		
		TP9963_write_cmos_sensor(0x35, 0x25); 
		TP9963_write_cmos_sensor(0x39, 0x08); 

		if(STD_HDA == std)
		{
    	TP9963_write_cmos_sensor(0x02, 0x46);

    	TP9963_write_cmos_sensor(0x0d, 0x70);

    	TP9963_write_cmos_sensor(0x20, 0x40);
    	TP9963_write_cmos_sensor(0x21, 0x46);

    	TP9963_write_cmos_sensor(0x25, 0xfe);
    	TP9963_write_cmos_sensor(0x26, 0x01);

    	TP9963_write_cmos_sensor(0x2c, 0x3a);
    	TP9963_write_cmos_sensor(0x2d, 0x5a);
    	TP9963_write_cmos_sensor(0x2e, 0x40);

    	TP9963_write_cmos_sensor(0x30, 0x9d);
    	TP9963_write_cmos_sensor(0x31, 0xca);
    	TP9963_write_cmos_sensor(0x32, 0x01);
    	TP9963_write_cmos_sensor(0x33, 0xd0);
		}	
	}
	else if(FORMAT_FHD_30 == fmt)
	{
		tmp = TP9963_read_cmos_sensor(0x42);
		tmp &= MASK42_43[ch];
		TP9963_write_cmos_sensor(0x42, tmp);

		tmp = TP9963_read_cmos_sensor(0x43);
		tmp &= MASK42_43[ch];
		TP9963_write_cmos_sensor(0x43, tmp);
		
		TP9963_write_cmos_sensor(0x02, 0x40);
		TP9963_write_cmos_sensor(0x07, 0xc0); 
		TP9963_write_cmos_sensor(0x0b, 0xc0);  		
		TP9963_write_cmos_sensor(0x0c, 0x03); 
		TP9963_write_cmos_sensor(0x0d, 0x50);  

		TP9963_write_cmos_sensor(0x15, 0x03);
		TP9963_write_cmos_sensor(0x16, 0xd2); 
		TP9963_write_cmos_sensor(0x17, 0x80); 
		TP9963_write_cmos_sensor(0x18, 0x29);
		TP9963_write_cmos_sensor(0x19, 0x38);
		TP9963_write_cmos_sensor(0x1a, 0x47);				
		TP9963_write_cmos_sensor(0x1c, 0x08);  //1920*1080, 30fps
		TP9963_write_cmos_sensor(0x1d, 0x98);  //
	
		TP9963_write_cmos_sensor(0x20, 0x30);  
		TP9963_write_cmos_sensor(0x21, 0x84); 
		TP9963_write_cmos_sensor(0x22, 0x36);
		TP9963_write_cmos_sensor(0x23, 0x3c);

		TP9963_write_cmos_sensor(0x2b, 0x60);  
		TP9963_write_cmos_sensor(0x2c, 0x0a); 
		TP9963_write_cmos_sensor(0x2d, 0x30);
		TP9963_write_cmos_sensor(0x2e, 0x70);

		TP9963_write_cmos_sensor(0x30, 0x48);  
		TP9963_write_cmos_sensor(0x31, 0xbb); 
		TP9963_write_cmos_sensor(0x32, 0x2e);
		TP9963_write_cmos_sensor(0x33, 0x90);
			
		TP9963_write_cmos_sensor(0x35, 0x05);
		TP9963_write_cmos_sensor(0x39, 0x0C); 	
	
		if(STD_HDA == std)
		{
    			TP9963_write_cmos_sensor(0x02, 0x44);

    			TP9963_write_cmos_sensor(0x0d, 0x72);
    
    			TP9963_write_cmos_sensor(0x15, 0x01);
    			TP9963_write_cmos_sensor(0x16, 0xf0);
    
    			TP9963_write_cmos_sensor(0x20, 0x38);
    			TP9963_write_cmos_sensor(0x21, 0x46);

    			TP9963_write_cmos_sensor(0x25, 0xfe);
    			TP9963_write_cmos_sensor(0x26, 0x0d);

    			TP9963_write_cmos_sensor(0x2c, 0x3a);
    			TP9963_write_cmos_sensor(0x2d, 0x54);
    			TP9963_write_cmos_sensor(0x2e, 0x40);

    			TP9963_write_cmos_sensor(0x30, 0xa5);
    			TP9963_write_cmos_sensor(0x31, 0x95);
    			TP9963_write_cmos_sensor(0x32, 0xe0);
    			TP9963_write_cmos_sensor(0x33, 0x60);
		}
	}
	else if(FORMAT_FHD_25 == fmt)
	{
		tmp = TP9963_read_cmos_sensor(0x42);
		tmp &= MASK42_43[ch];
		TP9963_write_cmos_sensor(0x42, tmp);

		tmp = TP9963_read_cmos_sensor(0x43);
		tmp &= MASK42_43[ch];
		TP9963_write_cmos_sensor(0x43, tmp);
		
		TP9963_write_cmos_sensor(0x02, 0x40);
		TP9963_write_cmos_sensor(0x07, 0xc0); 
		TP9963_write_cmos_sensor(0x0b, 0xc0);  		
		TP9963_write_cmos_sensor(0x0c, 0x03); 
		TP9963_write_cmos_sensor(0x0d, 0x50);  
  		
		TP9963_write_cmos_sensor(0x15, 0x03);
		TP9963_write_cmos_sensor(0x16, 0xd2); 
		TP9963_write_cmos_sensor(0x17, 0x80); 
		TP9963_write_cmos_sensor(0x18, 0x29);
		TP9963_write_cmos_sensor(0x19, 0x38);
		TP9963_write_cmos_sensor(0x1a, 0x47);				
  		
		TP9963_write_cmos_sensor(0x1c, 0x0a);  //1920*1080, 25fps
		TP9963_write_cmos_sensor(0x1d, 0x50);  //
			
		TP9963_write_cmos_sensor(0x20, 0x30);  
		TP9963_write_cmos_sensor(0x21, 0x84); 
		TP9963_write_cmos_sensor(0x22, 0x36);
		TP9963_write_cmos_sensor(0x23, 0x3c);
  		
		TP9963_write_cmos_sensor(0x2b, 0x60);  
		TP9963_write_cmos_sensor(0x2c, 0x0a); 
		TP9963_write_cmos_sensor(0x2d, 0x30);
		TP9963_write_cmos_sensor(0x2e, 0x70);
  		
		TP9963_write_cmos_sensor(0x30, 0x48);  
		TP9963_write_cmos_sensor(0x31, 0xbb); 
		TP9963_write_cmos_sensor(0x32, 0x2e);
		TP9963_write_cmos_sensor(0x33, 0x90);
					
		TP9963_write_cmos_sensor(0x35, 0x05);
		TP9963_write_cmos_sensor(0x39, 0x0C); 	

		if(STD_HDA == std)                    
		{
   			TP9963_write_cmos_sensor(0x02, 0x44);
   			
   			TP9963_write_cmos_sensor(0x0d, 0x73);
   			
   			TP9963_write_cmos_sensor(0x15, 0x01);
   			TP9963_write_cmos_sensor(0x16, 0xf0);
   			
   			TP9963_write_cmos_sensor(0x20, 0x3c);
   			TP9963_write_cmos_sensor(0x21, 0x46);
   			
   			TP9963_write_cmos_sensor(0x25, 0xfe);
   			TP9963_write_cmos_sensor(0x26, 0x0d);
   			
   			TP9963_write_cmos_sensor(0x2c, 0x3a);
   			TP9963_write_cmos_sensor(0x2d, 0x54);
   			TP9963_write_cmos_sensor(0x2e, 0x40);
   			
   			TP9963_write_cmos_sensor(0x30, 0xa5);
   			TP9963_write_cmos_sensor(0x31, 0x86);
   			TP9963_write_cmos_sensor(0x32, 0xfb);
   			TP9963_write_cmos_sensor(0x33, 0x60);
		}
   			
	}	


}
static void TP9963_mipi_out(unsigned char output)
{
	//mipi setting
	TP9963_write_cmos_sensor(0x40, MIPI_PAGE); //MIPI page 
    TP9963_write_cmos_sensor(0x02, 0x78);
    TP9963_write_cmos_sensor(0x03, 0x70);
    TP9963_write_cmos_sensor(0x04, 0x70);
    TP9963_write_cmos_sensor(0x05, 0x70);
    TP9963_write_cmos_sensor(0x06, 0x70);
    
		TP9963_write_cmos_sensor(0x13, 0xef);

		TP9963_write_cmos_sensor(0x20, 0x00);
		TP9963_write_cmos_sensor(0x21, 0x22);
		TP9963_write_cmos_sensor(0x22, 0x20);
		TP9963_write_cmos_sensor(0x23, 0x9e);
						
	if( MIPI_2CH2LANE_594M == output)
	{
		TP9963_write_cmos_sensor(0x21, 0x22);

		TP9963_write_cmos_sensor(0x14, 0x00);
		TP9963_write_cmos_sensor(0x15, 0x01);		
		
		TP9963_write_cmos_sensor(0x2a, 0x08);
		TP9963_write_cmos_sensor(0x2b, 0x08);
		TP9963_write_cmos_sensor(0x2c, 0x10);
		TP9963_write_cmos_sensor(0x2e, 0x0a);
		
		TP9963_write_cmos_sensor(0x10, 0xa0);
		TP9963_write_cmos_sensor(0x10, 0x20);
	
	}
	else if( MIPI_2CH2LANE_297M == output)
	{

		TP9963_write_cmos_sensor(0x21, 0x22);

		TP9963_write_cmos_sensor(0x14, 0x41);
		TP9963_write_cmos_sensor(0x15, 0x02);	
		
		TP9963_write_cmos_sensor(0x2a, 0x04);
		TP9963_write_cmos_sensor(0x2b, 0x03);
		TP9963_write_cmos_sensor(0x2c, 0x09);
		TP9963_write_cmos_sensor(0x2e, 0x02);
		
		TP9963_write_cmos_sensor(0x10, 0xa0);
		TP9963_write_cmos_sensor(0x10, 0x20);
	
	}
	else if( MIPI_2CH4LANE_594M == output)
	{
		TP9963_write_cmos_sensor(0x21, 0x24);

		TP9963_write_cmos_sensor(0x14, 0x00);
		TP9963_write_cmos_sensor(0x15, 0x00);		
		
		TP9963_write_cmos_sensor(0x2a, 0x08);
		TP9963_write_cmos_sensor(0x2b, 0x08);
		TP9963_write_cmos_sensor(0x2c, 0x10);
		TP9963_write_cmos_sensor(0x2e, 0x0a);
		
		TP9963_write_cmos_sensor(0x10, 0xa0);
		TP9963_write_cmos_sensor(0x10, 0x20);
	
	}
	else if( MIPI_2CH4LANE_297M == output)
	{

		TP9963_write_cmos_sensor(0x21, 0x24);

		TP9963_write_cmos_sensor(0x14, 0x41);
		TP9963_write_cmos_sensor(0x15, 0x01);	
		
		TP9963_write_cmos_sensor(0x2a, 0x04);
		TP9963_write_cmos_sensor(0x2b, 0x03);
		TP9963_write_cmos_sensor(0x2c, 0x09);
		TP9963_write_cmos_sensor(0x2e, 0x02);
		
		TP9963_write_cmos_sensor(0x10, 0xa0);
		TP9963_write_cmos_sensor(0x10, 0x20);
	
	}
	/* Enable MIPI CSI2 output */
	TP9963_write_cmos_sensor(0x28, 0x02);
	TP9963_write_cmos_sensor(0x28, 0x00);
		
}

static void TP9963_Sensor_Init(VIDEO_FORMAT source_format)
{
	LOG_INF("TP9963 sensor init enter source_format = %d \n",source_format);
	TP9963_decoder_init(CH_ALL,source_format, STD_HDA);
	TP9963_mipi_out(MIPI_2CH2LANE_594M);
		
}
#if 0
static void TP9963_Clk_Enable(void)
{
	TP9963_write_cmos_sensor(0x40,0x08);
	TP9963_write_cmos_sensor(0x23,0x02);
	TP9963_write_cmos_sensor(0x23,0x00);
	TP9963_write_cmos_sensor(0x40,0x00);
}

static void TP9963_Hvlock_Detect(void)
{
	int retry = 100;
	int hv_status = 0;

	TP9963_write_cmos_sensor(0x40, 0x00);
	while (retry--) {
		hv_status = TP9963_read_cmos_sensor(0x01);
		if (0x7a == hv_status) {
			LOG_INF("HVlocked  = %d,status = 0x%x\n", (100-retry),hv_status);
			break;
		}
		mdelay(10);
	}

}
#endif
static VIDEO_FORMAT _TP9963_Format_Detect(void)
{
	uint32_t value = 0x00;
	VIDEO_FORMAT format = FORMAT_MAX;

	value = TP9963_read_cmos_sensor(0x03);
	value &= 0x07; //save bit0~2

	if (0x02 == value) {
		format = FORMAT_FHD_30;
	} else if (0x03 == value) {
		format = FORMAT_FHD_25;
	} else if (0x04 == value) {
		format = FORMAT_HD_30;
	} else if (0x05 == value) {
		format = FORMAT_HD_25;
	} else {
		format = FORMAT_MAX;
	}
	LOG_INF("the tmp format is %d, value is 0x%x\n", format, value);
	return format;
}


static UINT32 TP9963_GetSensorID(uint32_t *sensorId)
{
	int retry = 3, metazone_sensor_id_value;
	do {
		*sensorId = ((TP9963_read_cmos_sensor(0xfe) << 8) | TP9963_read_cmos_sensor(0xff));
		LOG_INF("sensor id = 0x%x\n", *sensorId);
		if (*sensorId == SENSOR_ID) {
			break;
		}
		retry--;
	} while (retry > 0);

    //LOG_INF("only print force sensor id = 0x%x", SENSOR_ID);
   // *sensorId = SENSOR_ID;
	if (*sensorId != SENSOR_ID) {
		*sensorId = SENSOR_ID_ERROR;
		return ERROR_SENSOR_CONNECT_FAIL;
	}

	if (MZ_SUCCESS != MetaZone_Read(METAZONE_SENSOR_ID, &metazone_sensor_id_value)) {
		LOG_ERR("TP9963 YUV metazone read fail\n");
		MetaZone_Write(METAZONE_SENSOR_ID, 1);
		MetaZone_Flush(true);
	} else {
		if(metazone_sensor_id_value != 1)
		{
			MetaZone_Write(METAZONE_SENSOR_ID, 1);
			MetaZone_Flush(true);
		}
		LOG_INF("metazone_sensor_id_value = %d\n",metazone_sensor_id_value);
	}
	return ERROR_NONE;
}

UINT32 TP9963Preview(MSDK_SENSOR_EXPOSURE_WINDOW_STRUCT *image_window,
					 MSDK_SENSOR_CONFIG_STRUCT *sensor_config_data)
{
	LOG_INF("Enter\n");

	image_window->GrabStartX = 0;
	image_window->GrabStartY = 0;
	image_window->ExposureWindowWidth = input_source_width;
	image_window->ExposureWindowHeight = input_source_height;

	memcpy(&TP9963SensorConfigData, sensor_config_data, sizeof(MSDK_SENSOR_CONFIG_STRUCT));

	LOG_INF("Leave\n");
	return ERROR_NONE;
}

UINT32 TP9963Capture(MSDK_SENSOR_EXPOSURE_WINDOW_STRUCT *image_window,
					 MSDK_SENSOR_CONFIG_STRUCT *sensor_config_data)
{
	LOG_INF("Enter\n");

	image_window->GrabStartX = 0;
	image_window->GrabStartY = 0;
	image_window->ExposureWindowWidth = input_source_width;
	image_window->ExposureWindowHeight = input_source_height;

	memcpy(&TP9963SensorConfigData, sensor_config_data, sizeof(MSDK_SENSOR_CONFIG_STRUCT));
	LOG_INF("Leave\n");
	return ERROR_NONE;
}

UINT32 TP9963GetResolution(MSDK_SENSOR_RESOLUTION_INFO_STRUCT *pSensorResolution)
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

	return ERROR_NONE;
}

SIGNAL_STATUS TP9963_Get_SignalStatus(unsigned int ch)
{
	UINT32 value = 0xff;
	SIGNAL_STATUS signal_status = SIGNAL_IDLE;

	LOG_INF("get signal status enter:%d\n",ch);
	if(ch > 3)
		ch = 0;
	TP9963_write_cmos_sensor(0x40, ch);
	value = TP9963_read_cmos_sensor(0x01);
	if (value == 0x7a){
		signal_status = SIGNAL_READY;
	}else{
		signal_status = SIGNAL_LOST;
	}
	LOG_INF("TP9963 ch:%d,signal status is %d\n",ch, value);
	return signal_status;
}
static void TP9963_Param_Set(VIDEO_FORMAT source_format)
{
	switch (source_format){
	case FORMAT_HD_25:
		input_source_height_ch = TP9963_IMAGE_SENSOR_HD25_HEIGHT;
		input_source_width_ch = TP9963_IMAGE_SENSOR_HD25_WIDTH;
		input_source_fps = TP9963_FPS_25;
		break;
	case FORMAT_HD_30:
		input_source_height_ch = TP9963_IMAGE_SENSOR_HD30_HEIGHT;
		input_source_width_ch = TP9963_IMAGE_SENSOR_HD30_WIDTH;
		input_source_fps = TP9963_FPS_30;
		break;
	case FORMAT_FHD_25:
		input_source_height_ch = TP9963_IMAGE_SENSOR_FHD25_HEIGHT;
		input_source_width_ch = TP9963_IMAGE_SENSOR_FHD25_WIDTH;
		input_source_fps = TP9963_FPS_25;
		break;
	case FORMAT_FHD_30:
		input_source_height_ch = TP9963_IMAGE_SENSOR_FHD30_HEIGHT;
		input_source_width_ch = TP9963_IMAGE_SENSOR_FHD30_WIDTH;
		input_source_fps = TP9963_FPS_30;
		break;
	case FORMAT_NTSC:
		input_source_height_ch = 240;
		input_source_width_ch = 720;
		input_source_fps = TP9963_FPS_30;
		interlace_flag[0] = 1;
		interlace_flag[1] = 1;
		break;
	case FORMAT_PAL:
		input_source_height_ch = 288;
		input_source_width_ch = 720;
		input_source_fps = TP9963_FPS_25;
		interlace_flag[0] = 1;
		interlace_flag[1] = 1;
		break;
	default:
		LOG_ERR("this may be impossible\n");
		break;
	}
}

static VIDEO_FORMAT TP9963_Format_Detect(void)
{
	int retry = 12;
	VIDEO_FORMAT pre_format = FORMAT_MAX ;
	VIDEO_FORMAT cur_format = FORMAT_MAX ;

	do {
		cur_format = _TP9963_Format_Detect();
		if ((pre_format == cur_format) && ( FORMAT_MAX != cur_format)) {
			TP9963_Param_Set(cur_format);
			break;
		}
		pre_format = cur_format;
		mdelay(50);
		retry--;
	} while (retry > 0);

	LOG_INF("detect format have try %d times\n", ((12 - retry) + 1));

	if(0 == retry) {
		input_source_height = TP9963_IMAGE_SENSOR_HD30_HEIGHT;
		input_source_width = TP9963_IMAGE_SENSOR_HD30_WIDTH;
		input_source_fps = TP9963_FPS_30;
		cur_format = FORMAT_MAX;
		LOG_ERR("format detect fail,use default param!\n");
	}
	LOG_INF("source_height = %d, source_width =%d, source_format =%d\n",input_source_height,input_source_width,cur_format);
	return cur_format;
}

#define METAZONE_JAC_SENSOR_FORMAT  0x101e2
static void jac_detect_format_from_metazone() 
{
	unsigned int value = 0;
	if (MZ_SUCCESS != MetaZone_Read(METAZONE_JAC_SENSOR_FORMAT, &value)) {
		LOG_ERR("TP2850 YUV metazone read fail\n");
	} else {
		LOG_INF("metazone value = %d\n",value);
	}
	if (value == 0)
	{
		source_format = FORMAT_HD_25;
	}
	else if (value == 2)
	{
		source_format = FORMAT_HD_30;
	}
	else if (value == 1)
	{
		source_format = FORMAT_FHD_25;
	}
	else if (value == 3)
	{
		source_format = FORMAT_FHD_30;
	}
	else
		source_format =	FORMAT_HD_25;
}

UINT32 TP9963Open(void)
{
	UINT32 sensor_id = 0;
	UINT32 ret = 0;
	unsigned int value = 0;

	LOG_INF("TP9963Open Enter\n");

	ret = TP9963_GetSensorID(&sensor_id);
	if (ERROR_NONE != ret) {
		LOG_ERR("TP9963 YUV read sensor id failed\n");
		return ERROR_SENSOR_CONNECT_FAIL;
	}
#if 1
	if (MZ_SUCCESS != MetaZone_Read(METAZONE_AHD_FORMAT_DEFAULT, &value)) {
		LOG_ERR("TP9963 YUV metazone read fail\n");
	} else {
		LOG_INF("metazone value = %d\n",value);
	}
	if ((FORMAT_HD_25 <= value) && (FORMAT_FHD_30 >= value)) {
		source_format = value;
		TP9963_Param_Set(source_format);
	} else {
		TP9963_decoder_init(CH_ALL,FORMAT_HD_25, STD_HDA);
		mdelay(100);
		source_format = TP9963_Format_Detect();
	}
#endif
jac_detect_format_from_metazone(); 
TP9963_Param_Set(source_format);
LOG_INF("source_format:%d\n",source_format);
	if (FORMAT_MAX != source_format) {
		TP9963_Sensor_Init(source_format);
		//TP9963_Hvlock_Detect();
	}
	//TP9963_Clk_Enable();
	LOG_INF("Leave\n");
	return ERROR_NONE;
}

UINT32 TP9963Close(void)
{
	LOG_INF("TP9963Close");
	input_source_width = TP9963_IMAGE_SENSOR_HD30_WIDTH;
	input_source_height = TP9963_IMAGE_SENSOR_HD30_HEIGHT;
	input_source_fps = TP9963_FPS_30;
	return ERROR_NONE;
}


UINT32 TP9963GetInfo(enum MSDK_SCENARIO_ID_ENUM ScenarioId,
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

	pSensorInfo->SensorOutputDataFormat = SENSOR_OUTPUT_FORMAT_UYVY;

	pSensorInfo->SensorClockPolarity = SENSOR_CLOCK_POLARITY_LOW;
	pSensorInfo->SensorClockFallingPolarity = SENSOR_CLOCK_POLARITY_LOW;
	pSensorInfo->SensorHsyncPolarity = SENSOR_CLOCK_POLARITY_LOW; //inverse
	pSensorInfo->SensorVsyncPolarity = SENSOR_CLOCK_POLARITY_LOW;

	pSensorInfo->SensorInterruptDelayLines = 1;
	pSensorInfo->CaptureDelayFrame = 5;
	pSensorInfo->PreviewDelayFrame = 4;
	pSensorInfo->VideoDelayFrame = 5;
	pSensorInfo->YUVAwbDelayFrame = 0;
	pSensorInfo->YUVEffectDelayFrame = 0;
	pSensorInfo->AESensorGainDelayFrame = 0;
	pSensorInfo->AEISPGainDelayFrame = 2;
	pSensorInfo->SensorModeNum = 5;

	pSensorInfo->SensorMasterClockSwitch = 0;
	pSensorInfo->SensorDrivingCurrent = ISP_DRIVING_6MA;
	pSensorInfo->SensroInterfaceType = SENSOR_INTERFACE_TYPE_MIPI;
	pSensorInfo->SensorMIPILaneNumber = SENSOR_MIPI_2_LANE;

	pSensorInfo->MIPIDataLowPwr2HighSpeedTermDelayCount = 0;
	pSensorInfo->MIPICLKLowPwr2HighSpeedTermDelayCount = 0;
	pSensorInfo->SensorWidthSampling = 0;  // 0 is default 1x
	pSensorInfo->SensorHightSampling = 0;   // 0 is default 1x
	pSensorInfo->SensorPacketECCOrder = 1;
	pSensorInfo->MIPIDataLowPwr2HighSpeedSettleDelayCount = 30;

	pSensorInfo->SettleDelayMode = MIPI_SETTLEDELAY_MANUAL;
	pSensorInfo->MIPIsensorType = MIPI_OPHY_NCSI2;

	switch (ScenarioId) {
	case MSDK_SCENARIO_ID_CAMERA_PREVIEW:
	case MSDK_SCENARIO_ID_VIDEO_PREVIEW:
		pSensorInfo->SensorClockFreq = 24;
		pSensorInfo->SensorClockDividCount = 3;
		pSensorInfo->SensorClockRisingCount = 0;
		pSensorInfo->SensorClockFallingCount = 2;
		pSensorInfo->SensorPixelClockCount = 3;
		pSensorInfo->SensorDataLatchCount = 2;
		pSensorInfo->SensorGrabStartX = 0;
		pSensorInfo->SensorGrabStartY = 0;
		break;

	case MSDK_SCENARIO_ID_CAMERA_CAPTURE_JPEG:
		pSensorInfo->SensorClockFreq = 24;
		pSensorInfo->SensorClockDividCount = 3;
		pSensorInfo->SensorClockRisingCount = 0;
		pSensorInfo->SensorClockFallingCount = 2;
		pSensorInfo->SensorPixelClockCount = 3;
		pSensorInfo->SensorDataLatchCount = 2;
		pSensorInfo->SensorGrabStartX = 0;
		pSensorInfo->SensorGrabStartY = 0;
		break;

	default:
		pSensorInfo->SensorClockFreq = 24;
		pSensorInfo->SensorClockDividCount = 3;
		pSensorInfo->SensorClockRisingCount = 0;
		pSensorInfo->SensorClockFallingCount = 2;
		pSensorInfo->SensorPixelClockCount = 3;
		pSensorInfo->SensorDataLatchCount = 2;
		pSensorInfo->SensorGrabStartX = 0;
		pSensorInfo->SensorGrabStartY = 0;
		break;
	}

	memcpy(pSensorConfigData, &TP9963SensorConfigData, sizeof(MSDK_SENSOR_CONFIG_STRUCT));

	return ERROR_NONE;

}

UINT32 TP9963Control(enum MSDK_SCENARIO_ID_ENUM ScenarioId,
		MSDK_SENSOR_EXPOSURE_WINDOW_STRUCT *pImageWindow,
		MSDK_SENSOR_CONFIG_STRUCT *pSensorConfigData)
{
	LOG_INF("Enter, ScenarioId = %d\n", ScenarioId);
	switch (ScenarioId) {
	case MSDK_SCENARIO_ID_CAMERA_PREVIEW:
	case MSDK_SCENARIO_ID_VIDEO_PREVIEW:
		TP9963Preview(pImageWindow, pSensorConfigData);
		break;
	case MSDK_SCENARIO_ID_CAMERA_CAPTURE_JPEG:
		TP9963Capture(pImageWindow, pSensorConfigData);
		break;

	default:
		break;
	}

	LOG_INF("Leave\n");

	return ERROR_NONE;
}

UINT32 TP9963FeatureControl(MSDK_SENSOR_FEATURE_ENUM FeatureId,
		UINT8 *pFeaturePara,UINT32 *pFeatureParaLen)
{
	UINT16 *pFeatureReturnPara16 = (UINT16 *) pFeaturePara;
	UINT32 *pFeatureReturnPara32 = (UINT32 *) pFeaturePara;
	UINT32 *pFeatureData32 = (UINT32 *) pFeaturePara;
	MSDK_SENSOR_CONFIG_STRUCT *pSensorConfigData = (MSDK_SENSOR_CONFIG_STRUCT *) pFeaturePara;
	MSDK_SENSOR_REG_INFO_STRUCT *pSensorRegData = (MSDK_SENSOR_REG_INFO_STRUCT *) pFeaturePara;
	static int channel = 0;
	static int pq_value = 0;
	unsigned long long *feature_data = (unsigned long long *)pFeaturePara;
	switch (FeatureId) {
	case SENSOR_FEATURE_GET_RESOLUTION:
		*pFeatureReturnPara16++ = input_source_width;
		*pFeatureReturnPara16 = input_source_height;
		*pFeatureParaLen = 4;
		break;
	case SENSOR_FEATURE_GET_PERIOD:
		*pFeatureReturnPara16++ = input_source_width;
		*pFeatureReturnPara16 = input_source_height;
		*pFeatureParaLen = 4;
		break;
	case SENSOR_FEATURE_GET_PIXEL_CLOCK_FREQ:
		*pFeatureReturnPara32 = 648000000;
		*pFeatureParaLen = 4;
		break;
	case SENSOR_FEATURE_SET_ESHUTTER:
		break;
	case SENSOR_FEATURE_SET_NIGHTMODE:
		break;
	case SENSOR_FEATURE_SET_GAIN:
		break;
	case SENSOR_FEATURE_SET_FLASHLIGHT:
		break;
	case SENSOR_FEATURE_SET_ISP_MASTER_CLOCK_FREQ:
		TP9963_isp_master_clock = *pFeatureData32;
		break;
	case SENSOR_FEATURE_SET_REGISTER:
		TP9963_write_cmos_sensor(pSensorRegData->RegAddr, pSensorRegData->RegData);
		break;
	case SENSOR_FEATURE_GET_REGISTER:
		pSensorRegData->RegData = TP9963_read_cmos_sensor(pSensorRegData->RegAddr);
		break;
	case SENSOR_FEATURE_GET_CONFIG_PARA:
		memcpy(pSensorConfigData, &TP9963SensorConfigData, sizeof(MSDK_SENSOR_CONFIG_STRUCT));
		*pFeatureParaLen = sizeof(MSDK_SENSOR_CONFIG_STRUCT);
		break;
	case SENSOR_FEATURE_SET_CCT_REGISTER:
	case SENSOR_FEATURE_SET_ENG_REGISTER:
	case SENSOR_FEATURE_GET_REGISTER_DEFAULT:
	case SENSOR_FEATURE_CAMERA_PARA_TO_SENSOR:
	case SENSOR_FEATURE_SENSOR_TO_CAMERA_PARA:
	case SENSOR_FEATURE_GET_GROUP_COUNT:
		*pFeatureReturnPara32++ = 0;
		*pFeatureParaLen = 4;
		break;
	case SENSOR_FEATURE_GET_GROUP_INFO:
	case SENSOR_FEATURE_GET_ITEM_INFO:
	case SENSOR_FEATURE_SET_ITEM_INFO:
	case SENSOR_FEATURE_GET_ENG_INFO:
		break;
	case SENSOR_FEATURE_GET_LENS_DRIVER_ID:
		*pFeatureReturnPara32 = LENS_DRIVER_ID_DO_NOT_CARE;
		*pFeatureParaLen = 4;
		break;
	case SENSOR_FEATURE_CHECK_SENSOR_ID:
		TP9963_GetSensorID(pFeatureData32);
		break;
	case SENSOR_FEATURE_GET_DELAY_INFO:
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
	case SENSOR_FEATURE_GET_AHD_SIGNAL_STATUS:
		*pFeatureData32 = TP9963_Get_SignalStatus(0);
		break;
	case SENSOR_FEATURE_SET_BRIGHTNESS_VALUE:
               channel = *feature_data;
               pq_value = *(feature_data + 1);
               LOG_INF("Channel is %d, brightness value is %d\n", channel, pq_value);
			   TP9963_write_cmos_sensor(0x40, channel);
			   TP9963_write_cmos_sensor(0x10, pq_value);////default is 0, -64~63
               break;
       case SENSOR_FEATURE_SET_CONTRAST_VALUE:
               channel = *feature_data;
               pq_value = *(feature_data + 1);
               LOG_INF("Channel is %d, contrast value is %d\n", channel, pq_value);
			   TP9963_write_cmos_sensor(0x40, channel);
			   TP9963_write_cmos_sensor(0x11, pq_value);//////default is 64, 0~127
               break;

       case SENSOR_FEATURE_SET_SATURATION_VALUE:
               channel = *feature_data;
               pq_value = *(feature_data + 1);
               LOG_INF("Channel is %d, saturation value is %d\n", channel, pq_value);
               TP9963_write_cmos_sensor(0x40, channel);
			   TP9963_write_cmos_sensor(0x12, pq_value);////default is 64, 0~127
               break;
       case SENSOR_FEATURE_SET_HUE_VALUE:
               channel = *feature_data;
               pq_value = *(feature_data + 1);
               LOG_INF("Channel is %d, hue value is %d\n", channel, pq_value);
               TP9963_write_cmos_sensor(0x40, channel);
			   TP9963_write_cmos_sensor(0x13, pq_value);///default is 0, -128~127
               break;
	case SENSOR_FEATURE_GET_CH0_SIGNAL_STATUS:
		*pFeatureData32 = TP9963_Get_SignalStatus(0);
		break;
	case SENSOR_FEATURE_GET_CH1_SIGNAL_STATUS:
		*pFeatureData32 = TP9963_Get_SignalStatus(1);
		break;
	case SENSOR_FEATURE_GET_CH0_INTERLACE_FLAG:
			if (1 == interlace_flag[0]) {
				*pFeatureData32 = 1;
			} else {
				*pFeatureData32 = 0;
			}
			break;
	case SENSOR_FEATURE_GET_CH1_INTERLACE_FLAG:
			if (1 == interlace_flag[1]) {
				*pFeatureData32 = 1;
			} else {
				*pFeatureData32 = 0;
			}
			break;
	default:
		break;
	}
	return ERROR_NONE;
}


static struct SENSOR_FUNCTION_STRUCT sensor_func =
{
	TP9963Open,
	TP9963GetInfo,
	TP9963GetResolution,
	TP9963FeatureControl,
	TP9963Control,
	TP9963Close,
	//TP9963_Get_SignalStatus
};

UINT32 TP9963_YUV_SensorInit(
			struct SENSOR_FUNCTION_STRUCT **pfFunc)
{
	if (pfFunc != NULL) {
		*pfFunc = &sensor_func;
	}
	return ERROR_NONE;
}






