# SPDX-License-Identifier: GPL-2.0

ifeq ($(CONFIG_AW_USBPD), y)
subdir-ccflags-y += -I$(DEVICE_MODULES_PATH)/drivers/misc/mediatek/typec/tcpc_aw
else
subdir-ccflags-y += -I$(DEVICE_MODULES_PATH)/drivers/misc/mediatek/typec/tcpc
endif

obj-$(CONFIG_MTK_USB_TYPEC_MUX) += mux/

