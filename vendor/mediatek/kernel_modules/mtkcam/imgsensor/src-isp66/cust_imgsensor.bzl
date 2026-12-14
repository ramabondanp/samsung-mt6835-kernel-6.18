load("@mgk_info//:dict.bzl", "DEFCONFIG_OVERLAYS",)

# List the sensor driver Makefile to be built
def get_imgsenosr_drv_mk_list():
    # Default build all drvs which contains Makefile under common folder
    subdrvs_mk = [
        "common/**/Makefile",
    ]

    # Example to custom the subdrvs_mk by overlay config
    # if "kxxx1_camera_overlay.config" in DEFCONFIG_OVERLAYS:
    #     subdrvs_mk = [
    #         "common/**/Makefile",
    #         # Example to add source under camera_project
    #         "camera_project/k6983v1_64_alpha/**/Makefile",
    #     ]
    # elif "kxxx2_camera_overlay.config" in DEFCONFIG_OVERLAYS:
    #     subdrvs_mk = [
    #         # Example to build imx766o_mipi_raw under camera_prjoect only
    #         "camera_project/k6983v1_64_alpha/imx766o_mipi_raw/Makefile",
    #     ]

    return subdrvs_mk


# Get specified cflag defines if need
def get_cust_compile_option():
    # Extra c source files to be compiled
    cust_include_c_files = [
        "common/imx598_mipi_raw/legacy/imx598mipiraw_Sensor.c",
        "common/imx758_mipi_raw/legacy/imx758mipiraw_Sensor.c",
        "common/imx989_mipi_raw/legacy/imx989mipiraw_Sensor.c",
        "common/ov64b_mipi_raw/legacy/ov64bmipiraw_Sensor.c",
    ]
    # C source files didn't want to be compiled
    cust_exclude_c_files = [
    ]
    # Extra macro to be defined in -D
    cust_cflag_defs = [
        "IMX598_ISF_DBG=1",
        "IMX758_ISF_DBG=1",
        "IMX989_ISF_DBG=1",
        "OV64B_ISF_DBG=1",
    ]

    # Example to custom the cflag defines by overlay config
    #  -DCONFIG_PROJECT=kxxx1
    # if "kxxx1_camera_overlay.config" in DEFCONFIG_OVERLAYS:
    #     cust_cflag_defs = [
    #         "CONFIG_PROJECT=kxxx1"
    #     ]

    return cust_include_c_files, cust_exclude_c_files, cust_cflag_defs

