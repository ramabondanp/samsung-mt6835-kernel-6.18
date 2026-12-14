// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#undef pr_fmt
#define pr_fmt(fmt) "MKP: " fmt

#include <asm/kvm_pkvm_module.h>
#include <asm/kvm_host.h>
#include <linux/types.h> // for list_head
#include <linux/module.h> // module_layout
#include <linux/init.h> // rodata_enable support
#include <linux/mutex.h>
#include <linux/kernel.h> // round_up
#include <linux/of_reserved_mem.h> // for pkvm dts node check

#include "mkp_host.h"
#ifdef DEMO_MKP
#include "mkp_demo.h"
#endif

#include "mkp.h"

/* ext policies */
#include "ext/mkp_pcpu.h"

static int __init mkp_init(void)
{
	struct device_node *node = NULL;
	const char *pkvm_status = NULL;
	int ret = 0;

	/* Get pkvm dts node */
	node = of_find_node_by_name(NULL, "pkvm");
	if (!node) {
		pr_info("Cannot find pkvm node, failed to initialize pkvm mkp\n");
		return 0;
	}

	ret = of_property_read_string(node, "status", &pkvm_status);
	if (ret) {
		pr_info("Cannot find pkvm_status: %d\n", ret);
		return 0;
	}

	if (strncmp(pkvm_status, "okay", sizeof("okay"))) {
		pr_info("pkvm is disabled\n");
		return 0;
	}

	/* Load mkp el2 module */
	ret = pkvm_load_el2_module(kvm_nvhe_sym(mkp_hyp_init));
	if (ret) {
		pr_info("%s:%d, ret: %d\n", __func__, __LINE__, ret);
		return 0;
	}

	/* Register hvc call to get hvc_number */
	ret = pkvm_register_el2_mod_call(kvm_nvhe_sym(handle__mkp_hyp_hvc));
	if (ret < 0) {
		pr_info("%s:%d, ret: %d\n", __func__, __LINE__, ret);
		return 0;
	}
	hvc_number = ret;

	/* Setup essential information */
	ret = mkp_setup_essential_hvc_call();
	if (ret != 0) {
		pr_info("%s: No mkp service, stop mkp initialization.\n", __func__);
		return 0;
	}

	pr_info("pkvm is enabled\n");

	/* Preparation for grant ticket */
	if (!prepare_grant_ticket()) {
		pr_info("%s: no grant ticket.\n", __func__);
		return 0;
	}

	/****************************************/
	/* Good position to call following APIs */
	/* - mkp_change_policy_action           */
	/* - mkp_request_new_policy             */
	/* - mkp_request_new_specified_policy   */
	/****************************************/

#if IS_ENABLED(CONFIG_MTK_PKVM_MKP_TEST)
	ret = mkp_request_new_specified_policy(NO_MAP_TO_DEVICE |
					       NO_UPGRADE_TO_WRITE |
					       HANDLE_PERMANENT |
					       SB_ENTRY_ORDERED |
					       ACTION_WARNING, test_sb_policy);
	if (ret < 0)
		pr_info("%s:%d failed for %d, ret: %d\n", __func__, __LINE__, test_sb_policy, ret);

	ret = mkp_request_new_specified_policy(NO_MAP_TO_DEVICE |
					       NO_UPGRADE_TO_WRITE |
					       HANDLE_PERMANENT |
					       SB_ENTRY_DISORDERED |
					       ACTION_WARNING, test_disorder_sb_policy);
	if (ret < 0)
		pr_info("%s:%d failed for %d, ret: %d\n", __func__, __LINE__, test_disorder_sb_policy, ret);
#endif

	/* Try to protect per cpu data */
	ret = mkp_protect_percpu_data();
	if (ret)
		pr_info("%s:%d failed, ret: %d\n", __func__, __LINE__, ret);

#ifdef DEMO_MKP
	ret = mkp_demo_init();
#endif

	if (ret)
		pr_info("%s: failed, ret: %d\n", __func__, ret);

	pr_info("%s:%d done\n", __func__, __LINE__);
	return ret;
}
module_init(mkp_init);

static void  __exit mkp_exit(void)
{
	/*
	 * vendor hook cannot unregister, please check vendor_hook.h
	 */
	pr_info("%s:%d\n", __func__, __LINE__);
}
module_exit(mkp_exit);

MODULE_AUTHOR("Chinwen Chang <chinwen.chang@mediatek.com>");
MODULE_AUTHOR("Kuan-Ying Lee <Kuan-Ying.Lee@mediatek.com>");
MODULE_DESCRIPTION("MediaTek MKP Driver");
MODULE_LICENSE("GPL");
