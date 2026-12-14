// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#define MT_PREFETCH_SMC_ACT_SET		(1<<0UL)
#define MT_PREFETCH_SMC_ACT_CLR		(1<<1UL)
#define MT_PREFETCH_SMC_ACT_GET		(1<<2UL)
#define MT_PREFETCH_SMC_MAGIC		(0xDA000000)
#define DEFAULT_SMC_OFFSET		21
#define MSEC_PER_NSEC			(1000000L)
#define PF_MIN_INTERVAL			(300)   // 0.3s
#define PF_MAX_INTERVAL			(100000) // 100s
#define MAX_CPU				8
#define MAX_CLUSTER			3
#define PF_CIRC_BUF_SIZE		1024
#define PF_IPC_CIRC_BUF_SIZE		256

struct pf_info {
	u64 pf_ts[MAX_CPU], pf_off_total_time[MAX_CLUSTER];
	bool pf_set[MAX_CPU], pf_get[MAX_CPU];
};
struct pf_work_struct {
	struct work_struct work;
	int pf_type;
	int cpu;
};
enum pf_work_type {
	PF_DISABLE,
	PF_ENABLE,
};

struct pf_record {
	unsigned int ts, count, pf_off_total_time;
	bool pf_dis;
};

struct pf_buf {
	struct pf_record *buf;
	int head;
	int tail;
};

struct pf_ipc_record {
	unsigned long long cycle, inst;
	unsigned int ipc, ts;
	bool pf_dis;
};

struct pf_ipc_buf {
	struct pf_ipc_record *buf;
	int head;
	int tail;
};

enum pf_ctrl_user {
	PF_CTRL_USER_VP,
	PF_CTRL_USER_CAM,

	PF_CTRL_USER_NUM,
};

enum pf_ctrl_ver {
	PF_CTRL_V1 = 1,
	PF_CTRL_V2 = 2,
};

int mtk_pf_ctrl_init(void);
void mtk_pf_ctrl_exit(void);
int mtk_get_pf_ctrl_enable(void);
int mtk_set_pf_ctrl_enable(bool enable, unsigned int user);
