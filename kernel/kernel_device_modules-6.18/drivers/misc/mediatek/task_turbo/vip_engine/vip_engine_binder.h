// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2025 MediaTek Inc.
 */


 #ifndef _VIP_ENGINE_BINDER_H_
#define _VIP_ENGINE_BINDER_H_

#define VIP_PRIO_OFFSET 5
#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
#define is_VIP_basic(vts) (vts->basic_vip)
#define is_VVIP(vts) (vts->vvip)
#define is_priority_based_vip(vts) ((vts->priority_based_prio <= MAX_PRIORITY_BASED_VIP) &&	\
	(vts->priority_based_prio >= MIN_PRIORITY_BASED_VIP))
#endif
#define get_task_turbo_t(p)	\
		(&((struct mtk_task *)android_task_vendor_data(p))->turbo_data)
#define get_vip_t(p)	\
		(&((struct mtk_task *)android_task_vendor_data(p))->vip_task)

#include <linux/sched.h>
#include <uapi/linux/sched/types.h>
#include <linux/workqueue.h>
#include <linux/list.h>

struct uclamp_data_node {
	pid_t pid;
	struct list_head list;
};

struct vipServer_data_node {
	pid_t proc_pid;
	pid_t pid;
	struct list_head list;
};

struct sched_attr_work {
	struct work_struct work;
	struct task_struct *task;
	struct sched_attr attr;
	int toSet;
};

enum {
	PRINT_UCLAMP_LIST		= 1,
	CLEAR_UCLAMP_LIST		= 2,
};

/* Binder-related function declarations */
void do_set_binder_uclamp_param(pid_t pid, int binder_uclamp_max, int binder_uclamp_min);
void do_unset_binder_uclamp_param(int pid);
void do_binder_uclamp_stuff(int cmd);
void do_enable_binder_uclamp_inheritance(int enable);

int write_vipServer_to_list(pid_t proc_pid, pid_t pid);
void reset_and_erase_proc_vipServer_in_list(pid_t proc_pid);
void check_dirty_vipServer_in_list(void);
void print_vipServer_list(void);
void do_binder_vipServer_stuff(int cmd);
void do_enable_binder_vipServer(int enable);
int do_set_server_vip(pid_t pid, int enable);

void binder_start_uclamp_inherit(struct task_struct *from, struct task_struct *to);
void binder_stop_uclamp_inherit(struct task_struct *p);
void binder_start_set_vipServer(struct task_struct *from, struct task_struct *to);

#if IS_ENABLED(CONFIG_MTK_SCHED_VIP_TASK)
bool binder_start_vip_inherit(struct task_struct *from, struct task_struct *to);
void binder_stop_vip_inherit(struct task_struct *p);

/* Wired by init_task_turbo_hook() in task_turbo_v.ko; NULL until then. */
extern void (*binder_start_vip_inherit_hook)(int, int);
extern void (*binder_stop_vip_inherit_hook)(int, int);
#endif


/* sysfs/kparam callback interface for binder features */
int enable_binder_vip_inheritance_func(int val);
int enable_binder_nonvip_inheritance_func(int val);
int enable_binder_uclamp_inheritance_func(int val);
int enable_binder_uclamp_inheritance_authority_func(int val);
int set_binder_uclamp_param_func(int pid, int min, int max);
int unset_binder_uclamp_param_func(int pid);
int binder_uclamp_stuff_func(int cmd);
int binder_vipServer_stuff_func(int cmd);
int enable_binder_vipServer_func(int val);
int set_server_vip_func(int pid, int enable);

/* Binder module init */
int vip_engine_binder_init(void);
void vip_engine_binder_exit(void);

#endif /* _VIP_ENGINE_BINDER_H_ */
