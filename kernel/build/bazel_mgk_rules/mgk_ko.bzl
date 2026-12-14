load(
    "//build/kernel/kleaf:kernel.bzl",
    "kernel_module",
)
load(
    ":mgk.bzl",
    "kernel_versions_and_projects",
)

load("@mgk_info//:kleaf_device_modules.bzl",
    "kleaf_device_modules_srcs",
    "kleaf_eng_device_modules",
    "kleaf_userdebug_device_modules",
    "kleaf_user_device_modules",
    "kleaf_ack_device_modules",
)

def define_mgk_ko(
        name,
        srcs = None,
        outs = None,
        deps = []):
    
    print("{} please port to DDK, defing_mgk_ko is not supported in AN/B".format(name))
    return 0
