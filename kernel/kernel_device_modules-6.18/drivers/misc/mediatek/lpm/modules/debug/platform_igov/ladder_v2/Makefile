MTK_LPM_MODULES_FOLDER=$(DEVICE_MODULES_PATH)/drivers/misc/mediatek/lpm/modules/
MTK_LPM_DBG_PLATFORM_IGOV_NAME = mtk-lpm-dbg-platform-igov-ladder-v2

ccflags-y += -I$(MTK_LPM_MODULES_FOLDER)/include/

obj-$(CONFIG_MTK_LOW_POWER_MODULE) += ${MTK_LPM_DBG_PLATFORM_IGOV_NAME}.o
${MTK_LPM_DBG_PLATFORM_IGOV_NAME}-objs += lpm_dbg_platform_igov_fs.o

