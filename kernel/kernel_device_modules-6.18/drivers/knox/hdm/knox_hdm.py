# Please uncomment and modify if you want to use
# Remove comment when you done.

config = {
    "header": {
        # Automatically generated
        "uuid": "c409c91c-665f-45c3-b340-1192cb185143",
        # Type is the first depth of the path
        "type": "KNOX",
        # Vendor is last-1 depth of the path only if path has 3 more depth
        "vendor": "S.MOBILE",
        # last depth of the path
        "product": "hdm",
        # if you want to use variation for the device
        "variant": "hdm",
        # same as product for now
        "name": "hdm",
    },
    "build": {
        "path": "knox/hdm",  # path for reach this file
        "file": "knox_hdm.py",  # file name
        "location": [
            {
                "src": "hdm_log.h main.c Makefile Kconfig",
                "dst": "drivers/knox/hdm/",
            },
            {
                "src": "include/linux/hdm.h",
                "dst": "include/linux/hdm.h",
            },
            {
                "depend": "feature['CHIP'] == 'qcom'",
                "src": "knox_hdm.dtsi",
                "dst": "arch/arm64/boot/dts/samsung/",
            },
            {
                "depend": "feature['CHIP'] == 'qcom'",
                "src": "qcom/uh_entry.S qcom/uh.h",
                "dst": "drivers/knox/hdm/",
            },
            {
                "depend": "feature['CHIP'] == 'exynos'",
                "src": "exynos/uh_entry.S exynos/uh.h",
                "dst": "drivers/knox/hdm/",
            },
            {
                "depend": "feature['CHIP'] == 'mtk'",
                "src": "mtk/uh_entry.S mtk/uh.h",
                "dst": "drivers/knox/hdm/",
            },
        ],
    },
    "features": [
        {
            "configs": {
                "built-in": [
                    "CONFIG_HDM=y"
                ],
                "module": [
                    "CONFIG_HDM=m"
                ],
                "not set": [
                    "# CONFIG_HDM is not set"
                ]
            },
            "label": "HDM_Kernel_Driver",
            "value": "module",
            "type": "list",
            "list_value": [
                    "built-in",
                    "module",
                    "not set",
            ],
        },
        {
            "label": "CHIP",
            "value": "qcom",
            "type": "list",
            "list_value": [
                    "qcom",
                    "exynos",
                    "mtk",
            ],
            "configs": {
                "qcom": [
                    "CONFIG_HDM_QCOM=y"
                ],
                "exynos": [
                    "CONFIG_HDM_EXYNOS=y"
                ],
                "mtk": [
                    "CONFIG_HDM_MTK=y"
                ]
            },
        },
    ],
}


def load():
    return config

if __name__ == '__main__':
    print(load())
