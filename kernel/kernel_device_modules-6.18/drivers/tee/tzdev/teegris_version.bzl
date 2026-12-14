"""
TEEGRIS version detection and build definition.

This module provides functions to:
1. Determine the TEEGRIS version from DEFCONFIG_OVERLAYS
2. Define the tzdev kernel module with version-specific sources

All source files and headers are managed here for easier maintenance.
"""

load("@mgk_info//:dict.bzl", "DEFCONFIG_OVERLAYS")
load("//build/bazel_mgk_rules:mgk_ddk_ko.bzl", "define_mgk_ddk_ko")
load("//build/kernel/kleaf:kernel.bzl", "ddk_headers")

def teegris_version():
    """
    Determine TEEGRIS version from DEFCONFIG_OVERLAYS.

    Searches for config files matching the pattern:
    - mt*_teegris_5_overlay.config -> returns 5
    - mt*_teegris_6_overlay.config -> returns 6

    Returns:
        int: TEEGRIS version number (5 or 6), defaults to 6 if not found
    """
    if "mt6993_teegris_6_overlay.config" in DEFCONFIG_OVERLAYS:
        teegris_version=6
    elif "mt6835_teegris_5_overlay.config" in DEFCONFIG_OVERLAYS:
        teegris_version=5
    else:
        teegris_version=6
    return teegris_version

def define_tzdev_headers():
    """
    Define version-specific headers.
    This must be called before define_tzdev_module().
    """
    version = teegris_version()
    version_path = str(version)

    # Public headers (visible to external modules)
    ddk_headers(
        name = "teegris_public_hdrs",
        hdrs = native.glob([
            "{}/**/*.h".format(version_path),
        ]),
        includes = [
            version_path,
            "{}/include".format(version_path),
            "{}/include/tzdev".format(version_path),
        ],
    )

def define_tzdev_module():
    """
    Define the tzdev kernel module based on the detected TEEGRIS version.
    All source files are listed here for centralized management.
    """
    version = teegris_version()
    version_path = str(version)

    # Core source files (version-specific)
    # Common core files for both versions
    core_srcs_common = [
        "{}/core/cdev.c".format(version_path),
        "{}/core/cred.c".format(version_path),
        "{}/core/event.c".format(version_path),
        "{}/core/iwservice.c".format(version_path),
        "{}/core/iwsock.c".format(version_path),
        "{}/core/kthread_pool.c".format(version_path),
        "{}/core/log.c".format(version_path),
        "{}/core/notifier.c".format(version_path),
        "{}/core/ree_time.c".format(version_path),
        "{}/core/subsystem.c".format(version_path),
        "{}/core/sysdep.c".format(version_path),
        "{}/core/tzdev.c".format(version_path),
        "{}/core/uiwsock.c".format(version_path),
        "{}/core/smc_channel.c".format(version_path),
        "{}/core/iw_mem.c".format(version_path),
        "{}/core/iw_events.c".format(version_path),
        "{}/core/iw_shmem.c".format(version_path),
        "{}/core/uiwshmem.c".format(version_path),
    ]

    # Version-specific core files
    if version == 5:
        core_srcs = core_srcs_common + [
            "{}/core/iwio.c".format(version_path),  # Version 5 only
        ]
    else:  # version == 6
        core_srcs = core_srcs_common + [
            "{}/core/id_limits.c".format(version_path),  # Version 6 only
        ]

    # Library source files
    lib_srcs = [
        "{}/lib/circ_buf.c".format(version_path),
        "{}/lib/circ_buf_packet.c".format(version_path),
    ]

    # TEEC source files
    teec_srcs = [
        "{}/teec/context.c".format(version_path),
        "{}/teec/misc.c".format(version_path),
        "{}/teec/session.c".format(version_path),
        "{}/teec/shared_memory.c".format(version_path),
    ]

    # Combine all unconditional sources
    all_srcs = core_srcs + lib_srcs + teec_srcs

    # Conditional sources based on CONFIG options (version-specific)
    if version == 5:
        conditional_srcs = {
            # Implementation selection for Version 5 (TVM vs TZ)
            "CONFIG_TZDEV_TVM": {
                True: [
                    "{}/core/tvm_shmem.c".format(version_path),
                    "{}/core/iwio_impl_tvm.c".format(version_path),  # Version 5 only
                    "{}/core/iw_mem_impl_tvm.c".format(version_path),
                    "{}/core/smc_channel_impl_tvm.c".format(version_path),
                ],
                False: [
                    "{}/core/iwio_impl_tz.c".format(version_path),  # Version 5 only
                    "{}/core/iw_mem_impl_tz.c".format(version_path),
                    "{}/core/smc_channel_impl_tz.c".format(version_path),
                ],
            },
            # Platform selection for Version 5 (QC > Gunyah > Default)
            "CONFIG_MSM_SCM": {
                True: [
                    "{}/core/qc_platform.c".format(version_path),  # Version 5 only
                    "{}/core/qc_clocks.c".format(version_path),  # Version 5 only
                ],
            },
            "CONFIG_TZDEV_GUNYAH": {
                True: ["{}/core/gunyah_platform.c".format(version_path)],
            },
            "CONFIG_TZDEV_USE_PLATFORM_DEFAULT": {
                True: ["{}/core/platform.c".format(version_path)],
            },
            # Common conditional sources
            "CONFIG_TZLOG": { True: ["{}/core/iwlog.c".format(version_path)], },
            "CONFIG_TZDEV_DEPLOY_TZAR": { True: ["{}/core/deploy_tzar.c".format(version_path)], },
            "CONFIG_TZDEV_BOOST": { True: ["{}/extensions/boost.c".format(version_path)], },
            "CONFIG_TZDEV_CPUFREQ_TRANSITION": { True: ["{}/extensions/cpufreq_trans.c".format(version_path)], },
            "CONFIG_TZDEV_HOTPLUG": { True: ["{}/extensions/hotplug.c".format(version_path)], },
            "CONFIG_TZIRS": { True: ["{}/extensions/irs.c".format(version_path)], },
            "CONFIG_TZ_SCMA": { True: ["{}/extensions/scma.c".format(version_path)], },
            "CONFIG_TZPROFILER": { True: ["{}/debug/profiler.c".format(version_path)], },
            "CONFIG_TZ_BOOT_LOG": { True: ["{}/debug/iw_boot_log.c".format(version_path)], },
            "CONFIG_TZ_PANIC_DUMP": { True: ["{}/debug/panic_dump.c".format(version_path)], },
            "CONFIG_TZ_PMF": { True: ["{}/debug/pmf.c".format(version_path)], },
            "CONFIG_TZDEV_TRACING": { True: ["{}/debug/trace.c".format(version_path)], },
            "CONFIG_TZDEV_DEBUG": { True: ["{}/debug/kmemleak.c".format(version_path)], },
            "CONFIG_EFUSE_TEST": { True: ["{}/tests/efuse_test.c".format(version_path)], },
            "CONFIG_TZASC_TEST": { True: ["{}/tests/tzasc_test.c".format(version_path)], },
            "CONFIG_TZPC_TEST": { True: ["{}/tests/tzpc_test.c".format(version_path)], },
            "CONFIG_TZ_CHTEST": { True: ["{}/tests/tz_chtest.c".format(version_path)], },
            "CONFIG_TZ_CLK_TEST_HELPER": { True: ["{}/tests/tz_clk_test_helper.c".format(version_path)], },
            "CONFIG_TZ_MEMDUMP_TEST": { True: ["{}/tests/tz_memdump_test.c".format(version_path)], },
            "CONFIG_TZ_MMAP_TEST": { True: ["{}/tests/tz_mmap_test.c".format(version_path)], },
            "CONFIG_TZ_PRINTK_TEST": { True: ["{}/tests/tz_printk_test.c".format(version_path)], },
            "CONFIG_TZ_SCMA_TEST": { True: ["{}/tests/tz_scma_test.c".format(version_path)], },
            "CONFIG_TZ_TEE_KERNEL_API_TEST": {
                True: [
                    "{}/tests/tz_tee_kernel_api_test.c".format(version_path),
                    "{}/tests/teec/tee_test.c".format(version_path),
                    "{}/tests/teec/tee_test_send_ta.c".format(version_path),
                    "{}/tests/teec/tee_test_cancellation.c".format(version_path),
                    "{}/tests/teec/tee_test_null_args.c".format(version_path),
                    "{}/tests/teec/tee_test_shared_ref.c".format(version_path),
                    "{}/tests/teec/tee_test_sleep.c".format(version_path),
                ],
            },
        }
    else:  # version == 6
        conditional_srcs = {
            # Implementation selection for Version 6 (TVM > FFA > TZ)
            "CONFIG_TZDEV_TVM": {
                True: [
                    "{}/core/tvm_shmem.c".format(version_path),
                    "{}/core/iw_mem_impl_tvm.c".format(version_path),
                    "{}/core/smc_channel_impl_tvm.c".format(version_path),
                ],
            },
            "CONFIG_TZDEV_USE_IMPL_FFA": {
                True: [
                    "{}/core/iw_mem_impl_ffa.c".format(version_path),  # Version 6 FFA support
                    "{}/core/smc_channel_impl_ffa.c".format(version_path),
                ],
            },
            "CONFIG_TZDEV_USE_IMPL_TZ": {
                True: [
                    "{}/core/iw_mem_impl_tz.c".format(version_path),
                    "{}/core/smc_channel_impl_tz.c".format(version_path),
                ],
            },
            # Platform selection for Version 6 (Gunyah > Default)
            "CONFIG_TZDEV_GUNYAH": {
                True: ["{}/core/gunyah_platform.c".format(version_path)],
            },
            "CONFIG_TZDEV_USE_PLATFORM_DEFAULT": {
                True: ["{}/core/platform.c".format(version_path)],
            },
            # FFA Driver selection for Version 6 (Wrapper > Default)
            "CONFIG_TZDEV_FFA_DRIVER_WRAPPER": {
                True: ["{}/core/ffa_driver_wrapper.c".format(version_path)],  # Version 6 only
            },
            "CONFIG_TZDEV_USE_FFA_DEFAULT": {
                True: ["{}/core/ffa.c".format(version_path)],  # Version 6 only
            },
            # Common conditional sources
            "CONFIG_TZLOG": { True: ["{}/core/iwlog.c".format(version_path)], },
            "CONFIG_TZDEV_DEPLOY_TZAR": { True: ["{}/core/deploy_tzar.c".format(version_path)], },
            "CONFIG_TZDEV_BOOST": { True: ["{}/extensions/boost.c".format(version_path)], },
            "CONFIG_TZDEV_CPUFREQ_TRANSITION": { True: ["{}/extensions/cpufreq_trans.c".format(version_path)], },
            "CONFIG_TZDEV_HOTPLUG": { True: ["{}/extensions/hotplug.c".format(version_path)], },
            "CONFIG_TZIRS": { True: ["{}/extensions/irs.c".format(version_path)], },
            "CONFIG_TZ_SCMA": { True: ["{}/extensions/scma.c".format(version_path)], },
            "CONFIG_TZPROFILER": { True: ["{}/debug/profiler.c".format(version_path)], },
            "CONFIG_TZ_BOOT_LOG": { True: ["{}/debug/iw_boot_log.c".format(version_path)], },
            "CONFIG_TZ_PANIC_DUMP": { True: ["{}/debug/panic_dump.c".format(version_path)], },
            "CONFIG_TZ_PMF": { True: ["{}/debug/pmf.c".format(version_path)], },
            "CONFIG_TZDEV_TRACING": { True: ["{}/debug/trace.c".format(version_path)], },
            "CONFIG_TZDEV_DEBUG": { True: ["{}/debug/kmemleak.c".format(version_path)], },
            "CONFIG_EFUSE_TEST": { True: ["{}/tests/efuse_test.c".format(version_path)], },
            "CONFIG_TZASC_TEST": { True: ["{}/tests/tzasc_test.c".format(version_path)], },
            "CONFIG_TZPC_TEST": { True: ["{}/tests/tzpc_test.c".format(version_path)], },
            "CONFIG_TZ_CHTEST": { True: ["{}/tests/tz_chtest.c".format(version_path)], },
            "CONFIG_TZ_CLK_TEST_HELPER": { True: ["{}/tests/tz_clk_test_helper.c".format(version_path)], },
            "CONFIG_TZ_MEMDUMP_TEST": { True: ["{}/tests/tz_memdump_test.c".format(version_path)], },
            "CONFIG_TZ_MMAP_TEST": { True: ["{}/tests/tz_mmap_test.c".format(version_path)], },
            "CONFIG_TZ_MMAP_FFA_TEST": { True: ["{}/tests/tz_mmap_ffa_test.c".format(version_path)], },  # Version 6 only
            "CONFIG_TZ_PRINTK_TEST": { True: ["{}/tests/tz_printk_test.c".format(version_path)], },
            "CONFIG_TZ_SCMA_TEST": { True: ["{}/tests/tz_scma_test.c".format(version_path)], },
            "CONFIG_TZ_TEE_KERNEL_API_TEST": {
                True: [
                    "{}/tests/tz_tee_kernel_api_test.c".format(version_path),
                    "{}/tests/teec/tee_test.c".format(version_path),
                    "{}/tests/teec/tee_test_send_ta.c".format(version_path),
                    "{}/tests/teec/tee_test_cancellation.c".format(version_path),
                    "{}/tests/teec/tee_test_null_args.c".format(version_path),
                    "{}/tests/teec/tee_test_shared_ref.c".format(version_path),
                    "{}/tests/teec/tee_test_sleep.c".format(version_path),
                ],
            },
        }

    # Define the tzdev kernel module
    define_mgk_ddk_ko(
        name = "tzdev",
        out = "tzdev.ko",
        srcs = all_srcs,
        hdrs = [
            ":teegris_public_hdrs",
        ],
        conditional_srcs = conditional_srcs,
        kconfig = "tzdev.kconfig",
    )
