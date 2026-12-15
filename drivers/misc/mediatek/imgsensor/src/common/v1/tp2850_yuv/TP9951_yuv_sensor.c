/*
 * Techpoint TP9951 AHD / TVI receiver (MIPI CSI-2), used instead of the TP2850 on some Jancar
 * boards. Source: Jancar kernel 4.9 (autochips-gpl-jancar, GPL-2.0, Techpoint init tables below).
 * Called by tp2850_yuv_sensor.c when the chip id reads 0x2860. LibreHU changes: I2C address given
 * by the caller (0x8A or 0x88, the Jancar file has 0x8A only), helpers static, log at info level.
 */
/*
2020-12-07
1.first release

2020-12-10
1.update AHD new setting to save power
2.add CVBS 720H support  

2021-08-04
1.add MIPI_1LANE setting  

2021-08-12
1.fix MIPI reg0x15 setting for HD(720p25/30) mode.  

2022-06-10
1.fix decoder reg0x06=0x32 for PAL 720H mode.  
*/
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

#include "tp2850_yuv_sensor.h"
#define CVBS_960H 1 //1->960H 0->720H
enum{
		VIN1=0,
    VIN2=1,
    VIN3=2,
    VIN4=3,
};
enum{
    STD_TVI,
    STD_HDA, //AHD
};

enum{
    MIPI_2LANE,
    MIPI_1LANE,
};

static kal_uint16 tp2850_i2c_write_id = 0x8A;	/* set by TP9951_sensor_init() */
static int tp2850_i2c_speed = 400;

#define PFX "[TP9951]"

#define LOG_INF(format, args...)    pr_info(PFX " %s " format, __FUNCTION__, ##args)

static int TP9950_write_reg(kal_uint32 addr, kal_uint32 para)
{
	char pu_send_cmd[2] = { (char)(addr & 0xFF), (char)(para & 0xFF) };

	return iWriteRegI2CTiming(
		pu_send_cmd, 2, tp2850_i2c_write_id, tp2850_i2c_speed);
}
/////////////////////////////////////////////////////
static void TP2860_mipi_out(unsigned char fmt, unsigned char std, unsigned char lane)
{
	//mipi setting
	TP9950_write_reg(0x40, 0x08); //select MIPI page
	TP9950_write_reg(0x02, 0x79);
	TP9950_write_reg(0x03, 0x71);
	TP9950_write_reg(0x04, 0x71);

	TP9950_write_reg(0x20, 0x00);	
	
	if(MIPI_1LANE == lane)
	    TP9950_write_reg(0x21, 0x11);
	else
	    TP9950_write_reg(0x21, 0x12);
	
	TP9950_write_reg(0x23, 0x9e);
	
	if(FORMAT_FHD_30 == fmt || FORMAT_FHD_25 == fmt)
	{
		TP9950_write_reg(0x12, 0x54);			
		TP9950_write_reg(0x13, 0xef);	
		
	    if(MIPI_1LANE == lane)
	    		TP9950_write_reg(0x14, 0x00);	
			else
			    TP9950_write_reg(0x14, 0x41);
			
			TP9950_write_reg(0x15, 0x02);			

		TP9950_write_reg(0x2a, 0x08);
		TP9950_write_reg(0x2b, 0x04);
		TP9950_write_reg(0x2c, 0x0c);
		TP9950_write_reg(0x2e, 0x02);				
	}

	else if(FORMAT_HD_30 == fmt || FORMAT_HD_25 == fmt)
	{
		TP9950_write_reg(0x12, 0x54);			
		TP9950_write_reg(0x13, 0xef);	
		
	    if(MIPI_1LANE == lane)
	    		TP9950_write_reg(0x14, 0x00);	
			else
			    TP9950_write_reg(0x14, 0x41);
			    
			TP9950_write_reg(0x15, 0x12);			
			
		TP9950_write_reg(0x2a, 0x08);
		TP9950_write_reg(0x2b, 0x01);
		TP9950_write_reg(0x2c, 0x0e);
		TP9950_write_reg(0x2e, 0x02);					
	}
		
	
	TP9950_write_reg(0x10, 0xa0);
	TP9950_write_reg(0x10, 0x20);
	/* Enable MIPI CSI2 output */
	TP9950_write_reg(0x28, 0x02);	 //stream off 
	TP9950_write_reg(0x28, 0x00);	 //stream on
	TP9950_write_reg(0x40, 0x00); //back to decoder page
}
/////////////////////////////////
//ch: video channel
//fmt: PAL/NTSC/HD_25/HD_30
//std: STD_TVI/STD_HDA
//lane: MIPI_2LANE/MIPI_1LANE
//sample: TP2860_sensor_init(VIN1,HD_30,STD_TVI,MIPI_2LANE); //video is TVI 720p30 from Vin1
////////////////////////////////
void TP9951_sensor_init(unsigned char format, unsigned short i2c_id)
{
	unsigned char lane = MIPI_2LANE;
	unsigned char ch = VIN1;
	unsigned char fmt = format, std = STD_HDA;
	tp2850_i2c_write_id = i2c_id;
	LOG_INF("TP9951 sensor init enter source_format = %d \n",format);
	if(format >= FORMAT_TVI_HD_25 && format < FORMAT_MAX)
	{
		fmt = format - 4;
		std = STD_TVI;
	}
	TP9950_write_reg(0x40, 0x00); //select decoder page
	TP9950_write_reg(0x06, 0x12); //default value	
	TP9950_write_reg(0x42, 0x00);	//common setting for all format	
	TP9950_write_reg(0x4e, 0x00); //common setting for MIPI output
	TP9950_write_reg(0x54, 0x00); //common setting for MIPI output
	TP9950_write_reg(0x41, ch);		//video MUX select
	
	if(FORMAT_HD_25 == fmt)
	{
		TP9950_write_reg(0x02, 0x42);
		TP9950_write_reg(0x07, 0xc0); 
		TP9950_write_reg(0x0b, 0xc0);  		
		TP9950_write_reg(0x0c, 0x13); 
		TP9950_write_reg(0x0d, 0x50);  

		TP9950_write_reg(0x14, 0x0f);
		TP9950_write_reg(0x15, 0x13);
		TP9950_write_reg(0x16, 0x15); 
		TP9950_write_reg(0x17, 0x00); 
		TP9950_write_reg(0x18, 0x19);
		TP9950_write_reg(0x19, 0xd0);
		TP9950_write_reg(0x1a, 0x25);			
		TP9950_write_reg(0x1c, 0x07);  //1280*720, 25fps
		TP9950_write_reg(0x1d, 0xbc);  //1280*720, 25fps

		TP9950_write_reg(0x20, 0x30);  
		TP9950_write_reg(0x21, 0x84); 
		TP9950_write_reg(0x22, 0x36);
		TP9950_write_reg(0x23, 0x3c);

		TP9950_write_reg(0x2b, 0x60);  
		TP9950_write_reg(0x2c, 0x2a); 
		TP9950_write_reg(0x2d, 0x30);
		TP9950_write_reg(0x2e, 0x70);

		TP9950_write_reg(0x30, 0x48);  
		TP9950_write_reg(0x31, 0xbb); 
		TP9950_write_reg(0x32, 0x2e);
		TP9950_write_reg(0x33, 0x90);
		
		TP9950_write_reg(0x35, 0x25); 
		TP9950_write_reg(0x38, 0x00);	
		TP9950_write_reg(0x39, 0x18); 

		if(STD_HDA == std)  //AHD720p25 extra
		{
    			TP9950_write_reg(0x02, 0x46);

    			TP9950_write_reg(0x0d, 0x71);
    			
    			TP9950_write_reg(0x18, 0x1b);
    			
    			TP9950_write_reg(0x20, 0x40);
    			TP9950_write_reg(0x21, 0x46);

    			TP9950_write_reg(0x25, 0xfe);
    			TP9950_write_reg(0x26, 0x01);

    			TP9950_write_reg(0x2c, 0x3a);
    			TP9950_write_reg(0x2d, 0x5a);
    			TP9950_write_reg(0x2e, 0x40);

    			TP9950_write_reg(0x30, 0x9e);
    			TP9950_write_reg(0x31, 0x20);
    			TP9950_write_reg(0x32, 0x10);
    			TP9950_write_reg(0x33, 0x90);
		}	
	}
	else if(FORMAT_HD_30 == fmt)
	{
		TP9950_write_reg(0x02, 0x42);
		TP9950_write_reg(0x07, 0xc0); 
		TP9950_write_reg(0x0b, 0xc0);  		
		TP9950_write_reg(0x0c, 0x13); 
		TP9950_write_reg(0x0d, 0x50);  
		TP9950_write_reg(0x14, 0x0f);
		TP9950_write_reg(0x15, 0x13);
		TP9950_write_reg(0x16, 0x15); 
		TP9950_write_reg(0x17, 0x00); 
		TP9950_write_reg(0x18, 0x19);
		TP9950_write_reg(0x19, 0xd0);
		TP9950_write_reg(0x1a, 0x25);			
		TP9950_write_reg(0x1c, 0x06);  //1280*720, 30fps
		TP9950_write_reg(0x1d, 0x72);  //1280*720, 30fps

		TP9950_write_reg(0x20, 0x30);  
		TP9950_write_reg(0x21, 0x84); 
		TP9950_write_reg(0x22, 0x36);
		TP9950_write_reg(0x23, 0x3c);

		TP9950_write_reg(0x2b, 0x60);  
		TP9950_write_reg(0x2c, 0x2a); 
		TP9950_write_reg(0x2d, 0x30);
		TP9950_write_reg(0x2e, 0x70);

		TP9950_write_reg(0x30, 0x48);  
		TP9950_write_reg(0x31, 0xbb); 
		TP9950_write_reg(0x32, 0x2e);
		TP9950_write_reg(0x33, 0x90);
		
		TP9950_write_reg(0x35, 0x25); 
		TP9950_write_reg(0x38, 0x00);	
		TP9950_write_reg(0x39, 0x18); 

		if(STD_HDA == std) //AHD720p30 extra
		{
    			TP9950_write_reg(0x02, 0x46);

    			TP9950_write_reg(0x0d, 0x70);
    			
    			TP9950_write_reg(0x18, 0x1b);
    			
    			TP9950_write_reg(0x20, 0x40);
    			TP9950_write_reg(0x21, 0x46);

    			TP9950_write_reg(0x25, 0xfe);
    			TP9950_write_reg(0x26, 0x01);

    			TP9950_write_reg(0x2c, 0x3a);
    			TP9950_write_reg(0x2d, 0x5a);
    			TP9950_write_reg(0x2e, 0x40);

    			TP9950_write_reg(0x30, 0x9d);
    			TP9950_write_reg(0x31, 0xca);
    			TP9950_write_reg(0x32, 0x01);
    			TP9950_write_reg(0x33, 0xd0);
		}	
	}
	else if(FORMAT_FHD_30 == fmt)
	{	
			TP9950_write_reg(0x02, 0x40);
			TP9950_write_reg(0x07, 0xc0); 
			TP9950_write_reg(0x0b, 0xc0);  		
			TP9950_write_reg(0x0c, 0x03); 
			TP9950_write_reg(0x0d, 0x50);  
			TP9950_write_reg(0x14, 0x0f);
			TP9950_write_reg(0x15, 0x03);
			TP9950_write_reg(0x16, 0xd2); 
			TP9950_write_reg(0x17, 0x80); 
			TP9950_write_reg(0x18, 0x29);
			TP9950_write_reg(0x19, 0x38);
			TP9950_write_reg(0x1a, 0x47);				
			TP9950_write_reg(0x1c, 0x08);  //1920*1080, 30fps
			TP9950_write_reg(0x1d, 0x98);  //
	
			TP9950_write_reg(0x20, 0x30);  
			TP9950_write_reg(0x21, 0x84); 
			TP9950_write_reg(0x22, 0x36);
			TP9950_write_reg(0x23, 0x3c);

			TP9950_write_reg(0x2b, 0x60);  
			TP9950_write_reg(0x2c, 0x2a); 
			TP9950_write_reg(0x2d, 0x30);
			TP9950_write_reg(0x2e, 0x70);

			TP9950_write_reg(0x30, 0x48);  
			TP9950_write_reg(0x31, 0xbb); 
			TP9950_write_reg(0x32, 0x2e);
			TP9950_write_reg(0x33, 0x90);
			
			TP9950_write_reg(0x35, 0x05);
			TP9950_write_reg(0x38, 0x00); 
			TP9950_write_reg(0x39, 0x1C); 	
	
			if(STD_HDA == std) //AHD1080p30 extra
			{
   			TP9950_write_reg(0x02, 0x44);
   			
   			TP9950_write_reg(0x0d, 0x72);
   			
   			TP9950_write_reg(0x15, 0x01);
   			TP9950_write_reg(0x16, 0xf0);
   			TP9950_write_reg(0x18, 0x2a);
   			   			
   			TP9950_write_reg(0x20, 0x38);
   			TP9950_write_reg(0x21, 0x46);
   			
   			TP9950_write_reg(0x25, 0xfe);
   			TP9950_write_reg(0x26, 0x0d);
   			
   			TP9950_write_reg(0x2c, 0x3a);
   			TP9950_write_reg(0x2d, 0x54);
   			TP9950_write_reg(0x2e, 0x40);
   			
   			TP9950_write_reg(0x30, 0xa5);
   			TP9950_write_reg(0x31, 0x95);
   			TP9950_write_reg(0x32, 0xe0);
   			TP9950_write_reg(0x33, 0x60);		  		
			}
		}
		else if(FORMAT_FHD_25 == fmt)
		{
			TP9950_write_reg(0x02, 0x40);
			TP9950_write_reg(0x07, 0xc0); 
			TP9950_write_reg(0x0b, 0xc0);  		
			TP9950_write_reg(0x0c, 0x03); 
			TP9950_write_reg(0x0d, 0x50);  
			TP9950_write_reg(0x14, 0x0f);
			TP9950_write_reg(0x15, 0x03);
			TP9950_write_reg(0x16, 0xd2); 
			TP9950_write_reg(0x17, 0x80); 
			TP9950_write_reg(0x18, 0x29);
			TP9950_write_reg(0x19, 0x38);
			TP9950_write_reg(0x1a, 0x47);				
  		
			TP9950_write_reg(0x1c, 0x0a);  //1920*1080, 25fps
			TP9950_write_reg(0x1d, 0x50);  //
			
			TP9950_write_reg(0x20, 0x30);  
			TP9950_write_reg(0x21, 0x84); 
			TP9950_write_reg(0x22, 0x36);
			TP9950_write_reg(0x23, 0x3c);
  		
			TP9950_write_reg(0x2b, 0x60);  
			TP9950_write_reg(0x2c, 0x2a); 
			TP9950_write_reg(0x2d, 0x30);
			TP9950_write_reg(0x2e, 0x70);
  		
			TP9950_write_reg(0x30, 0x48);  
			TP9950_write_reg(0x31, 0xbb); 
			TP9950_write_reg(0x32, 0x2e);
			TP9950_write_reg(0x33, 0x90);
					
			TP9950_write_reg(0x35, 0x05);
			TP9950_write_reg(0x38, 0x00); 
			TP9950_write_reg(0x39, 0x1C); 	

			if(STD_HDA == std)  //AHD1080p25 extra                   
			{                                     
   			TP9950_write_reg(0x02, 0x44);
   			
   			TP9950_write_reg(0x0d, 0x73);
   			
   			TP9950_write_reg(0x15, 0x01);
   			TP9950_write_reg(0x16, 0xf0);
   			TP9950_write_reg(0x18, 0x2a);
   			   			
   			TP9950_write_reg(0x20, 0x3c);
   			TP9950_write_reg(0x21, 0x46);
   			
   			TP9950_write_reg(0x25, 0xfe);
   			TP9950_write_reg(0x26, 0x0d);
   			
   			TP9950_write_reg(0x2c, 0x3a);
   			TP9950_write_reg(0x2d, 0x54);
   			TP9950_write_reg(0x2e, 0x40);
   			
   			TP9950_write_reg(0x30, 0xa5);
   			TP9950_write_reg(0x31, 0x86);
   			TP9950_write_reg(0x32, 0xfb);
   			TP9950_write_reg(0x33, 0x60); 		   			
			}			
		}
		
	TP2860_mipi_out(fmt, std, lane);
}
