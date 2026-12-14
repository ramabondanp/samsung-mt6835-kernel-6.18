/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#ifndef __VIP_ENGINE_SYSFS_H__
#define __VIP_ENGINE_SYSFS_H__

#include <linux/kobject.h>

#define VIP_ENGINE_SYSFS_MAX_BUFF_SIZE 2048

#define KOBJ_ATTR_RW(_name) \
	struct kobj_attribute kobj_attr_##_name = \
		__ATTR(_name, 0660, \
		_name##_show, _name##_store)
#define KOBJ_ATTR_RO(_name) \
	struct kobj_attribute kobj_attr_##_name = \
		__ATTR(_name, 0440, \
		_name##_show, NULL)
#define KOBJ_ATTR_WO(_name) \
	struct kobj_attribute kobj_attr_##_name = \
	__ATTR(_name, 0660, \
	NULL, _name##_store)

/* Sysfs initialization and cleanup */
int vip_engine_sysfs_init(void);
void vip_engine_sysfs_exit(void);

/* Debug node for unified parameter control */
ssize_t debug_node_store(struct kobject *kobj,
	struct kobj_attribute *attr,
	const char *buf, size_t count);
ssize_t debug_node_show(struct kobject *kobj,
	struct kobj_attribute *attr,
	char *buf);

/* win_pid_status node for user space pid status sync */
ssize_t win_pid_status_store(struct kobject *kobj,
	struct kobj_attribute *attr,
	const char *buf, size_t count);
ssize_t win_pid_status_show(struct kobject *kobj,
	struct kobj_attribute *attr,
	char *buf);

/* Status nodes */
ssize_t vip_status_show(struct kobject *kobj,
	struct kobj_attribute *attr,
	char *buf);

/* Command handlers declarations from vip_engine_sysfs_handlers.c */
int handle_enable_tt_vip(const char *cmd);
int handle_enable_tgd(const char *cmd);
int handle_set_tgd(const char *cmd);
int handle_unset_tgd(const char *cmd);
int handle_set_vctd(const char *cmd);
int handle_unset_vctd(const char *cmd);
int handle_set_tdtgd(const char *cmd);
int handle_unset_tdtgd(const char *cmd);
int handle_enable_binder_vip_inheritance(const char *cmd);
int handle_enable_binder_nonvip_inheritance(const char *cmd);
int handle_enforce_ct_to_vip_param(const char *cmd);
int handle_enable_binder_uclamp_inheritance(const char *cmd);
int handle_enable_binder_uclamp_inheritance_authority(const char *cmd);
int handle_set_binder_uclamp_param(const char *cmd);
int handle_unset_binder_uclamp_param(const char *cmd);
int handle_binder_uclamp_stuff(const char *cmd);
int handle_binder_vipServer_stuff(const char *cmd);
int handle_enable_binder_vipServer(const char *cmd);
int handle_set_server_vip(const char *cmd);
int handle_set_tdp(const char *cmd);

/* External functions from vip_engine.c that will be called by sysfs handlers */
extern int update_win_pid_status_func(int pid, int status);
extern int enable_tt_vip_func(int val);
extern int enable_tgd_func(int val);
extern int set_tgd_func(int tgd);
extern int unset_tgd_func(int tgd);
extern int set_vctd_func(int pid, int vip_prio, unsigned int throttle_time, int module_id);
extern int unset_vctd_func(int pid, int vip_prio, int module_id);
extern int set_tdtgd_func(int tdtgd);
extern int unset_tdtgd_func(int tdtgd);
extern int enable_binder_vip_inheritance_func(int val);
extern int enable_binder_nonvip_inheritance_func(int val);
extern int enforce_ct_to_vip_param_func(int val, int caller_id);
extern int enable_binder_uclamp_inheritance_func(int val);
extern int enable_binder_uclamp_inheritance_authority_func(int val);
extern int set_binder_uclamp_param_func(int pid, int min, int max);
extern int unset_binder_uclamp_param_func(int pid);
extern int binder_uclamp_stuff_func(int cmd);
extern int binder_vipServer_stuff_func(int cmd);
extern int enable_binder_vipServer_func(int val);
extern int set_server_vip_func(int pid, int enable);
extern int set_tdp_func(int pid, int prio);

/* Global variables from vip_engine.c that will be accessed by sysfs handlers */
extern int tt_vip_enable;
extern int cpu_loading_thres;
extern int vip_util_thres;

extern struct kobject *kernel_kobj;

#endif /* __VIP_ENGINE_SYSFS_H__ */
