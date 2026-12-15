subdir-ccflags-y += 
ccflags-y += -I$(srctree)/drivers/misc/mediatek/include/mt-plat/
ccflags-y += -I$(srctree)/drivers/input/touchscreen/mediatek
ccflags-y += -I$(srctree)/drivers/misc/mediatek/include/mt-plat/$(MTK_PLATFORM)/include
# In case the platform does NOT support this type of sensors
obj-y   +=  mtk_tpd.o
obj-y   +=  tpd_button.o
obj-y   +=  tpd_calibrate.o
obj-y   +=  tpd_debug.o
obj-y   +=  tpd_default.o
obj-y   +=  tpd_misc.o
obj-y   +=  tpd_setting.o
obj-$(CONFIG_TOUCHSCREEN_MTK_SOLOMON)	+=  SOLOMON/
obj-$(CONFIG_TOUCHSCREEN_MTK_FOCALTECH_TS)	+=  focaltech_touch/
obj-$(CONFIG_TOUCHSCREEN_MTK_GT1151)	+=  GT1151/
obj-$(CONFIG_TOUCHSCREEN_MTK_GT928)	+=  GT928/
obj-$(CONFIG_TOUCHSCREEN_MTK_GT911)	+=  GT911/
obj-$(CONFIG_TOUCHSCREEN_MTK_GSLX680)	+=  gslX680/
obj-$(CONFIG_TOUCHSCREEN_MTK_NT36xxx)	+=  NT36xxx/
# LibreHU: other panels of the stock UJC201 kernel, after GT928 (tried in link order)
obj-$(CONFIG_TOUCHSCREEN_FTS)	+=  $(subst ",,$(CONFIG_TOUCHSCREEN_FTS_DIRECTORY))/
obj-$(CONFIG_TOUCHSCREEN_MTK_ILITEK_V3)	+=  ILITEK_V3/
obj-$(CONFIG_TOUCHSCREEN_HIMAX_CHIPSET)	+=  hxchipset/
# Sitronix ST7123 last: it moves the I2C client to 0x55 and pulses the reset line while probing
obj-$(CONFIG_TOUCHSCREEN_MTK_SITRONIX_ST7123)	+=  sitronix_st7123/

# LibreHU 4.19: headers and APIs the 4.9 vendor drivers got implicitly (include/linux/librehu_compat_4_9.h)
subdir-ccflags-y += -include $(srctree)/include/linux/librehu_compat_4_9.h -Wno-macro-redefined
