# ILITEK V3 TDDI touch driver 3.0.7, MediaTek TPD, I2C (from rubikpi-ai/ilitek-driver, drivers/input/touchscreen/il7807s_touch)
ccflags-y += -I$(srctree)/drivers/input/touchscreen/mediatek/
ccflags-y += -I$(srctree)/drivers/input/touchscreen/mediatek/ILITEK_V3/
ccflags-y += -I$(srctree)/drivers/input/touchscreen/mediatek/ILITEK_V3/firmware/
ccflags-y += -I$(srctree)/drivers/misc/mediatek/include/mt-plat/
ccflags-y += -I$(srctree)/drivers/misc/mediatek/include/mt-plat/$(MTK_PLATFORM)/include/

obj-y += ilitek_v3.o ilitek_v3_i2c.o ilitek_v3_mtk.o ilitek_v3_ic.o ilitek_v3_touch.o ilitek_v3_mp.o ilitek_v3_flash.o \
	ilitek_v3_node.o
