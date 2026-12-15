/*
 * LED Core
 *
 * Copyright 2005 Openedhand Ltd.
 *
 * Author: Richard Purdie <rpurdie@openedhand.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 */
#ifndef __LEDS_H_INCLUDED
#define __LEDS_H_INCLUDED

#include <linux/rwsem.h>
#include <linux/leds.h>

#include "metazone.h"

#define METAZONE_BRIGHTNESS_SET_MASK_INDEX 0x101D7
#define METAZONE_MAX_BRIGHTNESS_INDEX 0x101D8
#define METAZONE_MIN_BRIGHTNESS_INDEX 0x101D9
#define METAZONE_BRIGHTNESS_SET_MASK  0x51525354
extern unsigned int jancar_max_brightness,jancar_min_brightness;

static inline void get_jancar_brightness(void)
{
	unsigned int jancar_brightness_set;
	static int first = 1; 
	if(first == 1)
	{
			first = 0;
			MetaZone_Read(METAZONE_BRIGHTNESS_SET_MASK_INDEX, &jancar_brightness_set);
			if(jancar_brightness_set != METAZONE_BRIGHTNESS_SET_MASK)
				return ;
			MetaZone_Read(METAZONE_MAX_BRIGHTNESS_INDEX, &jancar_max_brightness);
			MetaZone_Read(METAZONE_MIN_BRIGHTNESS_INDEX, &jancar_min_brightness);
	}
}
static inline unsigned int trans_value(unsigned int value)
{
	get_jancar_brightness();
	return (value*(jancar_max_brightness - jancar_min_brightness)/255 + jancar_min_brightness);
}

static inline int led_get_brightness(struct led_classdev *led_cdev)
{
	return led_cdev->brightness;
}

void led_init_core(struct led_classdev *led_cdev);
void led_stop_software_blink(struct led_classdev *led_cdev);
void led_set_brightness_nopm(struct led_classdev *led_cdev,
				enum led_brightness value);
void led_set_brightness_nosleep(struct led_classdev *led_cdev,
				enum led_brightness value);

extern struct rw_semaphore leds_list_lock;
extern struct list_head leds_list;
extern struct list_head trigger_list;

#endif	/* __LEDS_H_INCLUDED */
