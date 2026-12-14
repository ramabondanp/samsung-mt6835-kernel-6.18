
# SPDX-License-Identifier: GPL-2.0
# COPYRIGHT(C) 2025 Samsung Electronics Co., Ltd. All Right Reserved.

lego_module_list_first = [

]

lego_module_list_second = [
"drivers/input/input_boost/input_booster_lkm.ko"
]

lego_module_list = [
"drivers/battery/charger/sm5461_charger/sm5461-charger.ko",
"drivers/battery/common/sb_wireless.ko",
"drivers/battery/common/sec-battery.ko",
"drivers/battery/common/sec-direct-charger.ko",
"drivers/battery/common/sec_pd.ko",
"drivers/battery/core/sb-core.ko",
"drivers/gpu/drm/samsung/panel/mcd-panel.ko",
"drivers/gpu/drm/samsung/panel/oled_common/usdm-panel-oled-common.ko",
"drivers/input/sec_input/sec_common_fn.ko",
"drivers/input/sec_input/sec_input_notifier.ko",
"drivers/knox/kzt/kzt.ko",
"drivers/mstdrv/mstdrv.ko",
"drivers/muic/common/common_muic.ko",
"drivers/nfc/snvm/snvm.ko",
"drivers/regulator/s2mpb03/s2mpb03.ko",
"drivers/samsung/pm/sec_thermistor/sec_thermistor.ko",
"drivers/sec_panel_notifier_v2/sec_panel_notifier_v2.ko",
"drivers/sensorhub/shub.ko",
"drivers/sensorhub/utility/sensor_core.ko",
"drivers/sensors/sx9385/sx9385.ko",
"drivers/sti/abc/abc.ko",
"drivers/sti/abc/abc_hub.ko",
"drivers/usb/common/vbus_notifier/vbus_notifier.ko",
"drivers/usb/typec/common/pdic_notifier_module.ko",
"drivers/usb/typec/manager/if_cb_manager.ko",
"drivers/usb/typec/manager/usb_typec_manager.ko",
"drivers/vibrator/common/sec_vibrator.ko",
"drivers/vibrator/common/vib_info/vibrator_vib_info.ko",
"drivers/vibrator/dc/dc_vibrator.ko"
]

lego_dtbo_list = [
"a15x_sea_open_coosa_6.18_w00_r06.dtbo",
"a15x_sea_open_coosa_6.18_w00_r03.dtbo",
"a15x_sea_open_coosa_6.18_w00_r02.dtbo",
"a15x_sea_open_coosa_6.18_w00_r01.dtbo",
"a15x_sea_open_coosa_6.18_w00_r00.dtbo"
]
lego_model = 'a15x'