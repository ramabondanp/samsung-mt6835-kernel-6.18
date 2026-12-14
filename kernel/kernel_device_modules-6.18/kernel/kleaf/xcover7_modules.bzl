load("@mgk_info//:kernel_version.bzl",
     "kernel_version",
)

product_device_modules_srcs = [
    # keep sorted
    # "//kernel_device_modules-{}/drivers/samsung:ddk_srcs".format(kernel_version),
    # "//kernel_device_modules-{}/drivers/samsung/debug:ddk_srcs".format(kernel_version),
    "//kernel_device_modules-{}/drivers/gpu/drm/panel/mcd_panel:srcs".format(kernel_version),
    "//kernel_device_modules-{}/drivers/firmware/cirrus:srcs".format(kernel_version),
    "//kernel_device_modules-{}/sound/soc/samsung:srcs".format(kernel_version),
	"//kernel_device_modules-{}/drivers/knox/hdm:srcs".format(kernel_version),
	"//kernel_device_modules-{}/drivers/knox/ngksm:srcs".format(kernel_version),
]

product_device_modules_kconfig = [
    # "//kernel_device_modules-{}/drivers/samsung:ddk_kconfigs".format(kernel_version),
    # "//kernel_device_modules-{}/drivers/samsung/debug:ddk_kconfigs".format(kernel_version),
    "//kernel_device_modules-{}/sound/soc/samsung:ddk_kconfigs".format(kernel_version),
    "//kernel_device_modules-{}/drivers/firmware/cirrus:ddk_kconfigs".format(kernel_version),
    "//kernel_device_modules-{}/drivers/knox/hdm:ddk_kconfigs".format(kernel_version), 
    "//kernel_device_modules-{}/drivers/knox/ngksm:ddk_kconfigs".format(kernel_version), 
]

product_device_modules = [
    # "//kernel_device_modules-{}/drivers/samsung/debug:sec_debug".format(kernel_version),
    # "//kernel_device_modules-{}/drivers/samsung/sec_reboot".format(kernel_version),
    "//kernel_device_modules-{}/drivers/gpu/drm/panel/mcd_panel:mcd_panel_adapter".format(kernel_version),
    "//kernel_device_modules-{}/drivers/firmware/cirrus:snd-soc-cs-dsp".format(kernel_version),
    "//kernel_device_modules-{}/sound/soc/codecs:snd-soc-cs35l43-i2c".format(kernel_version),
    "//kernel_device_modules-{}/sound/soc/codecs:snd-soc-cirrus-amp".format(kernel_version),
    "//kernel_device_modules-{}/sound/soc/codecs:snd-soc-wm-adsp".format(kernel_version),
    "//kernel_device_modules-{}/sound/soc/samsung:snd-soc-sec-audio".format(kernel_version),
	"//kernel_device_modules-{}/drivers/knox/hdm:hdm".format(kernel_version),
	"//kernel_device_modules-{}/drivers/knox/ngksm:ngksm".format(kernel_version),
    "//kernel_device_modules-{}/drivers/leds:leds-aw36518".format(kernel_version),
    "//kernel_device_modules-{}/drivers/misc/mediatek/flashlight:flashlights-aw36518".format(kernel_version),
]

product_gki_modules = [
    # "drivers/watchdog/softdog.ko",
    "fs/nls/nls_ucs2_utils.ko",
    "fs/smb/common/cifs_md4.ko",
    "fs/smb/server/ksmbd.ko",
    "fs/smb/client/cifs.ko",
    "net/dns_resolver/dns_resolver.ko",
    "fs/netfs/netfs.ko",
    "drivers/i2c/algos/i2c-algo-bit.ko",
    "drivers/i2c/busses/i2c-gpio.ko",
]
