// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/string.h>
#include "vip_engine/vip_engine_main.h"
#include "vip_engine_binder.h"
#include "vip_engine_sysfs.h"

#define VIP_ENGINE_SYSFS_DIR_NAME "vip_engine"

static struct kobject *vip_engine_kobj;

/* Command handler structure */
struct cmd_handler {
	const char *cmd_name;
	int (*handler)(const char *cmd);
};

/* Direct kobject attribute show/store functions */
static ssize_t cpu_loading_thres_show(struct kobject *kobj,
	struct kobj_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%d\n", cpu_loading_thres);
}

static ssize_t cpu_loading_thres_store(struct kobject *kobj,
	struct kobj_attribute *attr, const char *buf, size_t count)
{
	int val;

	if (kstrtoint(buf, 0, &val))
		return -EINVAL;

	cpu_loading_thres = val;
	return count;
}

static ssize_t vip_util_thres_show(struct kobject *kobj,
	struct kobj_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%d\n", READ_ONCE(vip_util_thres));
}

static ssize_t vip_util_thres_store(struct kobject *kobj,
	struct kobj_attribute *attr, const char *buf, size_t count)
{
	int val;

	if (kstrtoint(buf, 0, &val))
		return -EINVAL;

	WRITE_ONCE(vip_util_thres, val);
	return count;
}

/* Command handlers are defined in vip_engine_sysfs_handlers.c */
/* These are included via vip_engine_sysfs.h */

/* Command handlers table */
static const struct cmd_handler cmd_handlers[] = {
	{"set_tgd", handle_set_tgd},
	{"unset_tgd", handle_unset_tgd},
	{"set_vctd", handle_set_vctd},
	{"unset_vctd", handle_unset_vctd},
	{"set_tdtgd", handle_set_tdtgd},
	{"unset_tdtgd", handle_unset_tdtgd},
	{"enforce_ct_to_vip_param", handle_enforce_ct_to_vip_param},
	{"set_binder_uclamp_param", handle_set_binder_uclamp_param},
	{"unset_binder_uclamp_param", handle_unset_binder_uclamp_param},
	{"binder_uclamp_stuff", handle_binder_uclamp_stuff},
	{"binder_vipServer_stuff", handle_binder_vipServer_stuff},
	{"set_server_vip", handle_set_server_vip},
	{"set_tdp", handle_set_tdp},
	{NULL, NULL}
};

/* Debug node implementation */
ssize_t debug_node_store(struct kobject *kobj,
	struct kobj_attribute *attr,
	const char *buf, size_t count)
{
	char *cmd_buf, *cmd_copy;
	char *cmd;
	int i, ret = -EINVAL;

	if (count >= VIP_ENGINE_SYSFS_MAX_BUFF_SIZE)
		return -ENOMEM;

	cmd_buf = kzalloc(count + 1, GFP_KERNEL);
	if (!cmd_buf)
		return -ENOMEM;

	cmd_copy = cmd_buf;
	memcpy(cmd_buf, buf, count);
	cmd_buf[count] = '\0';

	/* Get command name */
	cmd = strsep(&cmd_buf, " ");
	if (!cmd) {
		ret = -EINVAL;
		goto out;
	}

	/* Find and execute handler */
	for (i = 0; cmd_handlers[i].cmd_name != NULL; i++) {
		if (strcmp(cmd, cmd_handlers[i].cmd_name) == 0) {
			ret = cmd_handlers[i].handler(cmd_buf);
			break;
		}
	}

	if (cmd_handlers[i].cmd_name == NULL) {
		pr_debug("VIP Engine: Unknown command: %s\n", cmd);
		ret = -EINVAL;
	}

out:
	kfree(cmd_copy);
	return (ret < 0) ? ret : count;
}

ssize_t debug_node_show(struct kobject *kobj,
	struct kobj_attribute *attr,
	char *buf)
{
	int len = 0;

	len += sysfs_emit_at(buf, len,
		"VIP Engine Debug Node Usage:\n"
		"echo [command] [params] > debug_node\n\n"
		"Available commands:\n"
		"set_tgd [tgd]\n"
		"unset_tgd [tgd]\n"
		"set_vctd [pid] [vip_prio] [throttle_time] <module_id>\n"
		"unset_vctd [pid] [vip_prio] [module_id]\n"
		"set_tdtgd [tgd]\n"
		"unset_tdtgd [tgd]\n"
		"enforce_ct_to_vip_param [val] [caller_id]\n"
		"set_binder_uclamp_param [pid] [min] [max]\n"
		"unset_binder_uclamp_param [pid]\n"
		"binder_uclamp_stuff [cmd]\n"
		"binder_vipServer_stuff [cmd]\n"
		"set_server_vip [pid] [enable]\n"
		"set_tdp [pid] [prio]\n"
	);

	return len;
}

/* Status node implementation */

/*
 * Hook wiring visibility.
 *
 * Every *_hook below is NULL in vip_engine until init_task_turbo_hook() in
 * task_turbo_v.ko wires it.  On a CUS build that module can be the do-nothing
 * stub (task_turbo_main_shell.c, used when CONFIG_MTK_TASK_TURBO is not m):
 * it then loads fine, wires nothing, and every hook-driven vip_engine feature
 * silently no-ops.  Reporting the pointers here makes that directly readable.
 *
 * The table stores the NULL test rather than the pointer, which keeps it
 * uniform across the differing hook signatures without casting to void *.
 *
 * vip_loom_select_task_rq_fair_hook is excluded: vip_engine wires that one
 * itself (vip_engine_loom.c), so it says nothing about task_turbo_v.ko.
 */
struct vip_engine_hook_status {
	const char *name;
	bool wired;
};

#define VIP_ENGINE_HOOK_STATUS(h)	{ #h, (h) != NULL }

ssize_t vip_status_show(struct kobject *kobj,
	struct kobj_attribute *attr,
	char *buf)
{
	const struct vip_engine_hook_status hooks[] = {
		VIP_ENGINE_HOOK_STATUS(tt_vip_algo_hook),
		VIP_ENGINE_HOOK_STATUS(disable_tt_vip_hook),
		VIP_ENGINE_HOOK_STATUS(wi_add_tgid_hook),
		VIP_ENGINE_HOOK_STATUS(wi_del_tgid_hook),
		VIP_ENGINE_HOOK_STATUS(is_target_found_hook),
		VIP_ENGINE_HOOK_STATUS(set_td_hook),
		VIP_ENGINE_HOOK_STATUS(unset_td_hook),
		VIP_ENGINE_HOOK_STATUS(set_tgd_hook),
		VIP_ENGINE_HOOK_STATUS(unset_tgd_hook),
		VIP_ENGINE_HOOK_STATUS(turn_on_tgd_hook),
		VIP_ENGINE_HOOK_STATUS(turn_off_tgd_hook),
		VIP_ENGINE_HOOK_STATUS(set_tdtgd_hook),
		VIP_ENGINE_HOOK_STATUS(unset_tdtgd_hook),
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
		VIP_ENGINE_HOOK_STATUS(binder_start_vip_inherit_hook),
		VIP_ENGINE_HOOK_STATUS(binder_stop_vip_inherit_hook),
#endif
	};
	int len = 0;
	unsigned int i, wired = 0;

	/* Add status information here */
	len += sysfs_emit_at(buf, len,
		"VIP Engine Status:\n"
		"tt_vip_enable: %d\n"
		"cpu_loading_thres: %d\n"
		"vip_util_thres: %d\n",
		tt_vip_enable,
		cpu_loading_thres,
		READ_ONCE(vip_util_thres)
	);

	len += sysfs_emit_at(buf, len, "\nHooks (wired by task_turbo_v.ko):\n");
	for (i = 0; i < ARRAY_SIZE(hooks); i++) {
		if (hooks[i].wired)
			wired++;
		len += sysfs_emit_at(buf, len, "  %-34s %s\n",
			hooks[i].name, hooks[i].wired ? "SET" : "NULL");
	}
	len += sysfs_emit_at(buf, len, "hooks_wired: %u/%zu\n",
		wired, ARRAY_SIZE(hooks));

	return len;
}

/* Define kobject attributes */
KOBJ_ATTR_RW(debug_node);
KOBJ_ATTR_RO(vip_status);
KOBJ_ATTR_RW(cpu_loading_thres);
KOBJ_ATTR_RW(vip_util_thres);

/* Initialize sysfs interface */
int vip_engine_sysfs_init(void)
{
	int ret = 0;

	vip_engine_kobj = kobject_create_and_add(VIP_ENGINE_SYSFS_DIR_NAME,
		kernel_kobj);
	if (!vip_engine_kobj) {
		pr_debug("Failed to create '%s' sysfs root directory\n",
			VIP_ENGINE_SYSFS_DIR_NAME);
	return -ENOMEM;
	}

	ret = sysfs_create_file(vip_engine_kobj, &kobj_attr_debug_node.attr);
	if (ret) {
		pr_debug("Failed to create debug_node sysfs file\n");
		goto err_debug_node;
	}

	ret = sysfs_create_file(vip_engine_kobj, &kobj_attr_vip_status.attr);
	if (ret) {
		pr_debug("Failed to create vip_status sysfs file\n");
		goto err_vip_status;
	}

	ret = sysfs_create_file(vip_engine_kobj, &kobj_attr_cpu_loading_thres.attr);
	if (ret) {
		pr_debug("Failed to create cpu_loading_thres sysfs file\n");
		goto err_cpu_loading_thres;
	}

	ret = sysfs_create_file(vip_engine_kobj, &kobj_attr_vip_util_thres.attr);
	if (ret) {
		pr_debug("Failed to create vip_util_thres sysfs file\n");
		goto err_vip_util_thres;
	}

	return 0;

err_vip_util_thres:
	sysfs_remove_file(vip_engine_kobj, &kobj_attr_cpu_loading_thres.attr);
err_cpu_loading_thres:
	sysfs_remove_file(vip_engine_kobj, &kobj_attr_vip_status.attr);
err_vip_status:
	sysfs_remove_file(vip_engine_kobj, &kobj_attr_debug_node.attr);
err_debug_node:
	kobject_put(vip_engine_kobj);
	return ret;
}

/* Cleanup sysfs interface */
void vip_engine_sysfs_exit(void)
{
	sysfs_remove_file(vip_engine_kobj, &kobj_attr_vip_util_thres.attr);
	sysfs_remove_file(vip_engine_kobj, &kobj_attr_cpu_loading_thres.attr);
	sysfs_remove_file(vip_engine_kobj, &kobj_attr_vip_status.attr);
	sysfs_remove_file(vip_engine_kobj, &kobj_attr_debug_node.attr);
	kobject_put(vip_engine_kobj);
}
