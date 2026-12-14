# Please uncomment and modify if you want to use
# Remove comment when you done.

config = {
    "header": {
        # Automatically generated
        "uuid": "7f14a773-41ff-45a3-a3d5-64d2f06c072b",
        # Type is the first depth of the path
        "type": "KNOX",
        # Vendor is last-1 depth of the path only if path has 3 more depth
        "vendor": "S.MOBILE",
        # last depth of the path
        "product": "ngksm",
        # if you want to use variation for the device
        "variant": "ngksm",
        # same as product for now
        "name": "ngksm",
    },
    "build": {
        "path": "knox/ngksm",  # path for reach this file
        "file": "knox_ngksm.py",  # file name
        "location": [
            {
                "src": "*.c *.h Kconfig Makefile",
                "dst": "drivers/knox/ngksm/",
            },
            {
                "src": "include/linux/ngksm.h",
                "dst": "include/linux/ngksm.h",
            },
            {
                "depend": "feature['CHIP'] == 'qcom'",
                "src": "qcom/uh_entry.S qcom/uh.h",
                "dst": "drivers/knox/ngksm/",
            },
            {
                "depend": "feature['CHIP'] == 'exynos'",
                "src": "exynos/uh_entry.S exynos/uh.h",
                "dst": "drivers/knox/ngksm/",
            },
            {
                "depend": "feature['CHIP'] == 'mtk'",
                "src": "mtk/uh_entry.S mtk/uh.h",
                "dst": "drivers/knox/ngksm/",
            },
        ],
    },
    "features": [
        {
            "configs": {
                "built-in": [
                    "CONFIG_NGKSM=y"
                ],
                "module": [
                    "CONFIG_NGKSM=m"
                ],
                "not set": [
                    "# CONFIG_NGKSM is not set"
                ]
            },
            "label": "Runtime-Audit",
            "value": "module",
            "type": "list",
            "list_value": [
                    "built-in",
                    "module",
                    "not set",
            ],
        },
        {
            "configs": {
                "built-in": [
                    "CONFIG_NGKPAD=y"
                ],
                "module": [
                    "CONFIG_NGKPAD=m"
                ],
                "not set": [
                    "# CONFIG_NGKPAD is not set"
                ]
            },
            "label": "Peripheral Access Detection",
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
                    "CONFIG_NGKSM_QCOM=y"
                ],
                "exynos": [
                    "CONFIG_NGKSM_EXYNOS=y"
                ],
                "mtk": [
                    "CONFIG_NGKSM_MTK=y"
                ]
            },
        },
    ],
}


def load():
    return config

if __name__ == '__main__':
    print(load())
