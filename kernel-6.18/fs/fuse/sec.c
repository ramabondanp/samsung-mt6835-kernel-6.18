// SPDX-License-Identifier: GPL-2.0
#include <linux/proc_fs.h>
#include <linux/freezer.h>

#include "fuse_i.h"

#ifndef ST_LOG
#define ST_LOG(fmt, ...) pr_err(fmt, ##__VA_ARGS__)
#endif

static struct proc_dir_entry *fuse_proc_dir;

#ifdef CONFIG_FUSE_PERF
static struct proc_dir_entry *fuse_perf_proc_dir;
#endif

#ifdef CONFIG_FUSE_INFLIGHT
static struct proc_dir_entry *fuse_inflight_proc_dir;
#endif

static atomic_t fuse_sec_fc_id;

int fuse_sec_init(void)
{
	fuse_proc_dir = proc_mkdir("fs/fuse", NULL);
	if (!fuse_proc_dir)
		return 1;

	if (!fuse_perf_proc_create(fuse_proc_dir))
		goto free_fuse_proc_dir;

	if (!fuse_inflight_proc_create(fuse_proc_dir))
		goto free_fuse_perf_proc_dir;

	atomic_set(&fuse_sec_fc_id, 0);

	return 0;

free_fuse_perf_proc_dir:
	fuse_perf_proc_remove();
free_fuse_proc_dir:
	proc_remove(fuse_proc_dir);
	return 1;
}

void fuse_sec_cleanup(void)
{
	fuse_inflight_proc_remove();
	fuse_perf_proc_remove();
	proc_remove(fuse_proc_dir);
}

struct fuse_fs_context *fuse_sec_fs_context_alloc(gfp_t flags)
{
	struct fuse_sec_fs_context *sec_fsc = kzalloc(sizeof(struct fuse_sec_fs_context), flags);

	if (!sec_fsc)
		return NULL;

	return &sec_fsc->ctx;
}

void fuse_sec_fs_context_free(struct fuse_fs_context *ctx)
{
	struct fuse_sec_fs_context *sec_fsc = SEC_FUSE_FS_CONTEXT(ctx);

#ifdef CONFIG_FUSE_PERF
	kfree(sec_fsc->perf_node_name);
#endif

	kfree(sec_fsc);
}

struct fuse_conn *fuse_sec_conn_alloc(gfp_t flags)
{
	struct fuse_sec_conn *sec_fc = kzalloc(sizeof(struct fuse_sec_conn), flags);

	if (!sec_fc)
		return NULL;

	return &sec_fc->fc;
}

void fuse_sec_conn_free(struct fuse_conn *fc)
{
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);

	kfree(sec_fc);
}

struct fuse_dev *fuse_sec_dev_alloc(gfp_t flags)
{
	struct fuse_sec_dev *sec_fud = kzalloc(sizeof(struct fuse_sec_dev), flags);

	if (!sec_fud)
		return NULL;

	return &sec_fud->fud;
}

void fuse_sec_dev_free(struct fuse_dev *fud)
{
	struct fuse_sec_dev *sec_fud = SEC_FUSE_DEV(fud);

	kfree(sec_fud);
}

struct kmem_cache *fuse_sec_req_cache_create(const char *name,
		unsigned int align,
		slab_flags_t flags,
		void (*ctor)(void *))
{
	return kmem_cache_create(name, sizeof(struct fuse_sec_req), align, flags, ctor);
}

struct fuse_req *fuse_sec_req_zalloc(struct kmem_cache *fuse_req_cachep, gfp_t flags)
{
	struct fuse_sec_req *sec_req = kmem_cache_zalloc(fuse_req_cachep, flags);

	if (!sec_req)
		return NULL;

	return &sec_req->req;
}

void fuse_sec_req_free(struct kmem_cache *fuse_req_cachep, struct fuse_req *req)
{
	struct fuse_sec_req *sec_req = SEC_FUSE_REQ(req);

	kmem_cache_free(fuse_req_cachep, sec_req);
}

void fuse_sec_set_id(struct fuse_conn *fc)
{
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);

	sec_fc->sec_fc_id = (unsigned int)atomic_inc_return(&fuse_sec_fc_id);
}

#ifdef CONFIG_FUSE_WATCHDOG

#define FUSE_WATCHDOG_MAX_WAIT 2
#define FUSE_WATCHDOG_INTERVAL_SECS 10

static int watch_daemon(void *data)
{
	struct fuse_conn *fc = data;
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);
	struct task_struct *daemon = READ_ONCE(sec_fc->wd.daemon);
	int cnt = 0;
	const char *exit_msg;
	DECLARE_WAIT_QUEUE_HEAD_ONSTACK(wq);

	set_freezable();

	ST_LOG("fuse-wd++\n");

	while (cnt < FUSE_WATCHDOG_MAX_WAIT) {
		fuse_perf_check_last_read(fc);

		/*
		 * Use conditional wait to prevent race between system freezing
		 * request and sleep.
		 */
		wait_event_interruptible_timeout(wq,
				kthread_should_stop() ||
				daemon->exit_state == EXIT_DEAD ||
				freezing(current),
				secs_to_jiffies(FUSE_WATCHDOG_INTERVAL_SECS));

		if (kthread_should_stop()) {
			exit_msg = "kthread stop";
			break;
		}

		if (daemon->exit_state == EXIT_DEAD) {
			exit_msg = "EXIT_DAED";
			break;
		}

		if (try_to_freeze())
			continue;

		/*
		 * P231024-04181
		 * : The group_leader is a zombie, and other threads have exited.
		 *
		 * The group leader has completed do_exit(). However, the binder
		 * thread must call do_notify_parent() so that the parent process
		 * can clean up the MediaProvider process.
		 *
		 * do_exit()
		 *   exit_notify()
		 *     do_notify_parent()
		 */
		if (daemon->exit_state == EXIT_ZOMBIE) {
			exit_msg = "EXIT_ZOMBIE";
			cnt++;
			continue;
		}

		/*
		 * P231128-07435
		 * : Waiting for the binder thread to finish core dump.
		 *
		 * all threads wait at
		 *   do_exit()
		 *     coredump_task_exit()
		 */
		if (daemon->flags & PF_POSTCOREDUMP) {
			exit_msg = "PF_POSTCOREDUMP";
			cnt++;
			continue;
		}
	}

	if (cnt >= FUSE_WATCHDOG_MAX_WAIT)
		fuse_abort_conn(fc);

	ST_LOG("fuse-wd-- <%s>\n", exit_msg);

	return 0;
}

// TODO: Temp code. Need to change to mount option in the future.
static bool am_i_mp(void)
{
	struct task_struct *gl = get_task_struct(current->group_leader);
	bool ret = false;

	if (!strncmp(gl->comm, "rs.media.module", strlen("rs.media.module")))
		ret = true;

	put_task_struct(gl);

	return ret;
}

void fuse_watchdog_start(struct fuse_conn *fc)
{
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);
	struct task_struct *watchdog;

	if (!am_i_mp())
		return;

	WRITE_ONCE(sec_fc->wd.daemon, get_task_struct(current->group_leader));

	watchdog = kthread_run(watch_daemon, fc,
			"fuse-wd%u:%u", MAJOR(fc->dev), MINOR(fc->dev));
	if (IS_ERR(watchdog)) {
		ST_LOG("<%s> dev = %u:%u failed to start watchdog thread\n",
				__func__, MAJOR(fc->dev), MINOR(fc->dev));
		put_task_struct(sec_fc->wd.daemon);
		return;
	}

	sec_fc->wd.watchdog = get_task_struct(watchdog);
}

void fuse_watchdog_stop(struct fuse_conn *fc)
{
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);
	struct task_struct *watchdog = sec_fc->wd.watchdog;
	struct task_struct *daemon = sec_fc->wd.daemon;

	if (watchdog) {
		kthread_stop(watchdog);
		put_task_struct(watchdog);
		put_task_struct(daemon);
	}
}

#endif /* CONFIG_FUSE_WATCHDOG */

#ifdef CONFIG_FUSE_PERF

/* The opcode must be smaller than 64 to be stored in a single struct xa_node */
#define FUSE_PERF_FIELD_OPCODE GENMASK(5, 0)
#define FUSE_PERF_FIELD_UID GENMASK(63, 6)

/*
 * XArray can store intergers between 0 and LONG_MAX. So, fuse perf is turned on
 * only when BITS_PER_LONG is 64.
 */
#define FUSE_PERF_FILED_CNT GENMASK(15, 0)
#define FUSE_PERF_FILED_SUM GENMASK(47, 16)
#define FUSE_PERF_FILED_WORST GENMASK(62, 48)

#define FUSE_PERF_CNT_MAX ((unsigned long)U16_MAX)
#define FUSE_PERF_SUM_MAX ((unsigned long)U32_MAX)
#define FUSE_PERF_WORST_MAX ((unsigned long)S16_MAX)

#define FUSE_PERF_MAX_OPCODE 62
#define FUSE_PERF_OPCODE_CANONICAL_PATH 63

struct fuse_perf_xa {
	struct xarray xa;
	refcount_t refcount;
};

static struct fuse_perf_xa *__fuse_perf_xa_alloc(void)
{
	struct fuse_perf_xa *new = kzalloc(sizeof(struct fuse_perf_xa), GFP_KERNEL);

	if (new) {
		xa_init(&new->xa);
		refcount_set(&new->refcount, 1);
	}

	return new;
}

static void __fuse_perf_xa_destroy(struct fuse_perf_xa *perf_xa)
{
	if (perf_xa) {
		xa_destroy(&perf_xa->xa);
		kfree(perf_xa);
	}
}

void fuse_perf_check_last_read(struct fuse_conn *fc)
{
	long last_read;
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);
	struct fuse_perf_xa *perf_xa = NULL;
	struct fuse_perf_xa *perf_xa_to_read = NULL;

	last_read = atomic_long_read(&sec_fc->perf.last_read);
	if (time_is_after_jiffies(last_read + secs_to_jiffies(60)))
		return;

	spin_lock(&sec_fc->perf.spinlock);
	perf_xa = xchg(&sec_fc->perf.xa, NULL);
	spin_unlock(&sec_fc->perf.spinlock);

	if (mutex_trylock(&sec_fc->perf.lock)) {
		perf_xa_to_read = xchg(&sec_fc->perf.xa_to_read, NULL);
		mutex_unlock(&sec_fc->perf.lock);
	}

	if (perf_xa && refcount_dec_and_test(&perf_xa->refcount))
		__fuse_perf_xa_destroy(perf_xa);
	if (perf_xa_to_read && refcount_dec_and_test(&perf_xa_to_read->refcount))
		__fuse_perf_xa_destroy(perf_xa_to_read);

	atomic_long_set(&sec_fc->perf.last_read, LONG_MAX - secs_to_jiffies(60));
}

bool fuse_perf_proc_create(struct proc_dir_entry *parent)
{
	fuse_perf_proc_dir = proc_mkdir("perf", parent);
	return !!(fuse_perf_proc_dir);
}

void fuse_perf_proc_remove(void)
{
	proc_remove(fuse_perf_proc_dir);
}

static void *fuse_perf_seq_start(struct seq_file *s, loff_t *pos)
{
	struct inode *inode = file_inode(s->file);
	struct fuse_conn *fc = pde_data(inode);
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);
	struct xarray *xa;
	unsigned long xa_index = *pos;
	void *xa_entry;
	int err;

	mutex_lock(&sec_fc->perf.lock);

	spin_lock(&fc->lock);
	if (!fc->connected) {
		err = fc->aborted ? -ECONNABORTED : -ENODEV;
		spin_unlock(&fc->lock);
		return ERR_PTR(err);
	}
	spin_unlock(&fc->lock);

	if (*pos == 0 && !sec_fc->perf.xa_to_read) {
		struct fuse_perf_xa *new = __fuse_perf_xa_alloc();

		/* just store NULL even if memory allocation fails */
		spin_lock(&sec_fc->perf.spinlock);
		xchg(&sec_fc->perf.xa_to_read, sec_fc->perf.xa);
		xchg(&sec_fc->perf.xa, new);
		spin_unlock(&sec_fc->perf.spinlock);

		atomic_long_set(&sec_fc->perf.last_read, jiffies);
	}

	if (!sec_fc->perf.xa_to_read)
		return NULL;

	xa = &sec_fc->perf.xa_to_read->xa;
	xa_entry = xa_find(xa, &xa_index, ULONG_MAX, XA_PRESENT);
	if (!xa_entry) {
		*pos = ULONG_MAX;
		return NULL;
	}

	*pos = xa_index;
	return xa_entry;
}

static void fuse_perf_seq_stop(struct seq_file *s, void *v)
{
	struct inode *inode = file_inode(s->file);
	struct fuse_conn *fc = pde_data(inode);
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);

	if (IS_ERR(v))
		goto out;

	if (!v) {
		struct fuse_perf_xa *temp;

		temp = xchg(&sec_fc->perf.xa_to_read, NULL);
		if (!temp)
			goto out;

		if (refcount_dec_and_test(&temp->refcount))
			__fuse_perf_xa_destroy(temp);
	}

out:
	mutex_unlock(&sec_fc->perf.lock);
}

static void *fuse_perf_seq_next(struct seq_file *s, void *v, loff_t *pos)
{
	struct inode *inode = file_inode(s->file);
	struct fuse_conn *fc = pde_data(inode);
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);
	struct xarray *xa;
	unsigned long xa_index = *pos;
	void *xa_entry;

	xa = &sec_fc->perf.xa_to_read->xa;
	xa_entry = xa_find_after(xa, &xa_index, ULONG_MAX, XA_PRESENT);
	if (!xa_entry) {
		*pos = ULONG_MAX;
		return NULL;
	}

	*pos = xa_index;
	return xa_entry;
}

static int fuse_perf_seq_show(struct seq_file *s, void *v)
{
	unsigned long index = s->index;
	unsigned long val = xa_to_value(v);
	uint32_t uid, opcode;
	unsigned long sum, worst, cnt;

	uid = FIELD_GET(FUSE_PERF_FIELD_UID, index);
	opcode = FIELD_GET(FUSE_PERF_FIELD_OPCODE, index);

	sum = FIELD_GET(FUSE_PERF_FILED_SUM, val);
	cnt = FIELD_GET(FUSE_PERF_FILED_CNT, val);
	worst = FIELD_GET(FUSE_PERF_FILED_WORST, val);

	seq_printf(s, "uid: %u, opcode: %u, sum: %lu, cnt: %lu, worst: %lu\n",
			uid,
			opcode,
			sum,
			cnt,
			worst);
	return 0;
}

static const struct seq_operations fuse_perf_seq_ops = {
	.start = fuse_perf_seq_start,
	.stop = fuse_perf_seq_stop,
	.next = fuse_perf_seq_next,
	.show = fuse_perf_seq_show
};

static bool __fuse_perf_op(uint32_t opcode)
{
	if (opcode > FUSE_PERF_MAX_OPCODE && opcode != FUSE_CANONICAL_PATH)
		return false;
	return true;
}

/*
 * return: 0 if now allowed
 */
static unsigned long __fuse_perf_make_index(struct fuse_req *req)
{
	unsigned long index;
	uint32_t uid = req->in.h.uid;
	uint32_t opcode = req->in.h.opcode;

	if (!__fuse_perf_op(opcode))
		return 0;
	if (opcode == FUSE_CANONICAL_PATH)
		opcode = FUSE_PERF_OPCODE_CANONICAL_PATH;

	index = FIELD_PREP(FUSE_PERF_FIELD_UID, uid) |
		FIELD_PREP(FUSE_PERF_FIELD_OPCODE, opcode);
	return index;
}

static void __fuse_perf_update_data(struct fuse_perf_xa *perf_xa,
		unsigned long index,
		unsigned long duration)
{
	struct xarray *xa = &perf_xa->xa;
	XA_STATE(xas, xa, index);
	void *old, *new;
	unsigned long val, worst, sum, cnt;

	xas_lock(&xas);

	old = xas_load(&xas);
	if (!old)
		old = xa_mk_value(0);

	val = xa_to_value(old);

	worst = FIELD_GET(FUSE_PERF_FILED_WORST, val);
	worst = clamp(duration, worst, FUSE_PERF_WORST_MAX);

	sum = FIELD_GET(FUSE_PERF_FILED_SUM, val);
	sum = min(sum + duration, FUSE_PERF_SUM_MAX);

	cnt = FIELD_GET(FUSE_PERF_FILED_CNT, val);
	cnt = min(cnt + 1, FUSE_PERF_CNT_MAX);

	val = FIELD_PREP(FUSE_PERF_FILED_WORST, worst) |
		FIELD_PREP(FUSE_PERF_FILED_SUM, sum) |
		FIELD_PREP(FUSE_PERF_FILED_CNT, cnt);

	new = xa_mk_value(val);

	/* Don't retry because it's not important enough */
	xas_store(&xas, new);

	xas_unlock(&xas);
}

void fuse_perf_account_op_time(struct fuse_req *req)
{
	struct fuse_conn *fc = req->fm->fc;
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);
	struct fuse_perf_xa *perf_xa;
	unsigned long index;
	unsigned long duration;

	/* fast check */
	if (!READ_ONCE(sec_fc->perf.xa))
		return;

	index = __fuse_perf_make_index(req);
	if (index == 0)
		return;

	spin_lock(&sec_fc->perf.spinlock);
	perf_xa = sec_fc->perf.xa;
	if (!perf_xa) {
		spin_unlock(&sec_fc->perf.spinlock);
		return;
	}
	refcount_inc(&perf_xa->refcount);
	spin_unlock(&sec_fc->perf.spinlock);

	duration = jiffies_to_msecs(jiffies - req->create_time);
	__fuse_perf_update_data(perf_xa, index, duration);

	if (refcount_dec_and_test(&perf_xa->refcount))
		__fuse_perf_xa_destroy(perf_xa);
}

void fuse_perf_init(struct fuse_conn *fc, struct fuse_fs_context *ctx)
{
	char *node_name;
	struct fuse_sec_fs_context *sec_ctx = SEC_FUSE_FS_CONTEXT(ctx);
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);
	unsigned int fc_id = sec_fc->sec_fc_id;

	if (!fuse_perf_proc_dir)
		return;
	if (!sec_ctx->perf_node_name)
		return;

	node_name = kzalloc(sizeof(char) * NAME_MAX, GFP_KERNEL);
	if (!node_name)
		return;

	/*
	 * P251011-01749
	 *   The lifecycle of a super block and a fuse connection are separate.
	 *   So, a dev id alone cannot be used as a unique key.
	 *   To resolve this, a separate unique value is used.
	 */
	scnprintf(node_name, NAME_MAX, "%s-%i:%i-%u", sec_ctx->perf_node_name, MAJOR(fc->dev),
			MINOR(fc->dev), fc_id);
	mutex_init(&sec_fc->perf.lock);
	spin_lock_init(&sec_fc->perf.spinlock);

	sec_fc->perf.proc_entry = proc_create_seq_data(node_name,
			0,
			fuse_perf_proc_dir,
			&fuse_perf_seq_ops,
			fc);
	if (!sec_fc->perf.proc_entry)
		goto free_node_name;

	/* When reading the seq_file, it attempts to allocate perf_xa */
	sec_fc->perf.xa = __fuse_perf_xa_alloc();
	atomic_long_set(&sec_fc->perf.last_read, jiffies);

	kfree(node_name);
	return;

free_node_name:
	kfree(node_name);
}

void fuse_perf_destroy(struct fuse_conn *fc)
{
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);

	proc_remove(sec_fc->perf.proc_entry);
	__fuse_perf_xa_destroy(sec_fc->perf.xa);
	__fuse_perf_xa_destroy(sec_fc->perf.xa_to_read);
}

#endif /* CONFIG_FUSE_PERF */

#ifdef CONFIG_FUSE_INFLIGHT

#define FUSE_INFLIGHT_REQUEST_TIME_SECS 5

struct fuse_inflight_info {
	struct proc_dir_entry *node;

	struct mutex lock;

	pid_t cur_reader;

	struct ratelimit_state last_read;

	struct ratelimit_state cur_read;
};

static struct fuse_inflight_info *fuse_inflight_info_create(const char *proc_name,
		const struct seq_operations *proc_ops,
		void *proc_data)
{
	struct fuse_inflight_info *fi_info;

	fi_info = kzalloc(sizeof(*fi_info), GFP_KERNEL);
	if (!fi_info)
		return NULL;

	mutex_init(&fi_info->lock);
	ratelimit_state_init(&fi_info->last_read, 5 * HZ, 1);
	ratelimit_state_init(&fi_info->cur_read, 5 * HZ, 1);

	fi_info->node = proc_create_seq_data(proc_name,
			0444,
			fuse_inflight_proc_dir,
			proc_ops,
			proc_data);
	if (!fi_info->node)
		goto free_fi_info;

	return fi_info;

free_fi_info:
	kfree(fi_info);
	return NULL;
}

static void fuse_inflight_info_destroy(struct fuse_inflight_info *fi_info)
{
	if (fi_info) {
		proc_remove(fi_info->node);
		kfree(fi_info);
	}
}

static bool is_request_over_threshold(struct fuse_req *req)
{
	return time_after(jiffies,
			req->create_time + secs_to_jiffies(FUSE_INFLIGHT_REQUEST_TIME_SECS));
}

/*
 * Must not return an error
 */
static struct fuse_req *search_req(struct list_head *head)
{
	struct fuse_req *req;

	req = list_first_entry_or_null(head, struct fuse_req, list);
	if (!req)
		return NULL;
	if (!is_request_over_threshold(req))
		return NULL;
	return req;
}

/*
 * Must not return an error
 */
static struct fuse_req *search_next_req(struct fuse_req *prev, struct list_head *head)
{
	struct fuse_req *next;

	if (list_is_last(&prev->list, head))
		return NULL;

	next = list_next_entry(prev, list);
	if (!is_request_over_threshold(next))
		return NULL;
	return next;
}

static bool is_read_allowed(struct fuse_inflight_info *fi_info)
{
	pid_t cur_reader = current->pid;

	if (fi_info->cur_reader == 0) {
		if (__ratelimit(&fi_info->last_read)) {
			fi_info->cur_reader = current->pid;
			__ratelimit(&fi_info->cur_read);
			return true;
		}

		return false;
	}

	if (fi_info->cur_reader == cur_reader)
		return true;
	if (__ratelimit(&fi_info->cur_read)) {
		fi_info->cur_reader = current->pid;
		return true;
	}

	return false;
}

bool fuse_inflight_proc_create(struct proc_dir_entry *parent)
{
	fuse_inflight_proc_dir = proc_mkdir("inflight", parent);
	return !!(fuse_inflight_proc_dir);
}

void fuse_inflight_proc_remove(void)
{
	proc_remove(fuse_inflight_proc_dir);
}

static void *fuse_inflight_seq_pending_start(struct seq_file *m, loff_t *pos)
{
	struct inode *inode = file_inode(m->file);
	struct fuse_conn *fc = pde_data(inode);
	struct fuse_iqueue *fiq = &fc->iq;
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);
	struct fuse_inflight_info *fi_info = sec_fc->fi.pending_info;

	mutex_lock(&fi_info->lock);

	/* Must return error to distinguish spin-locked or not */
	if (!is_read_allowed(fi_info))
		return ERR_PTR(-EAGAIN);

	spin_lock(&fiq->lock);
	if (!fiq->connected)
		return NULL;
	if (*pos >= 1)
		return NULL;

	(*pos)++;

	return search_req(&fiq->pending);
}

static void fuse_inflight_seq_pending_stop(struct seq_file *m, void *v)
{
	struct inode *inode = file_inode(m->file);
	struct fuse_conn *fc = pde_data(inode);
	struct fuse_iqueue *fiq = &fc->iq;
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);
	struct fuse_inflight_info *fi_info = sec_fc->fi.pending_info;

	if (!IS_ERR(v)) {
		spin_unlock(&fiq->lock);
		if (!v)
			fi_info->cur_reader = 0;
	}

	mutex_unlock(&fi_info->lock);
}

/*
 * Must not return an error
 */
static void *fuse_inflight_seq_pending_next(struct seq_file *m, void *v, loff_t *pos)
{
	struct fuse_req *req = v;
	struct inode *inode = file_inode(m->file);
	struct fuse_conn *fc = pde_data(inode);
	struct fuse_iqueue *fiq = &fc->iq;

	if (!fiq->connected)
		return NULL;
	return search_next_req(req, &fiq->pending);
}

static int fuse_inflight_seq_show_common(struct seq_file *m, void *v)
{
	struct fuse_req *req = v;
	struct fuse_sec_req *sec_req = SEC_FUSE_REQ(req);

	seq_printf(m, "opcode: %u, unique: %llu, nodeid: %llu, uid: %u, pid: %u, elapsed_ms: %u processed_by: %d\n",
			req->in.h.opcode,
			req->in.h.unique,
			req->in.h.nodeid,
			req->in.h.uid,
			req->in.h.pid,
			jiffies_to_msecs(jiffies - req->create_time),
			sec_req->fi.processed_by);
	return 0;
}

static const struct seq_operations fuse_inflight_seq_pending_ops = {
	.start = fuse_inflight_seq_pending_start,
	.stop = fuse_inflight_seq_pending_stop,
	.next = fuse_inflight_seq_pending_next,
	.show = fuse_inflight_seq_show_common,
};

static void *fuse_inflight_seq_bg_start(struct seq_file *m, loff_t *pos)
{
	struct inode *inode = file_inode(m->file);
	struct fuse_conn *fc = pde_data(inode);
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);
	struct fuse_inflight_info *fi_info = sec_fc->fi.bg_info;

	mutex_lock(&fi_info->lock);

	/* Must return error to distinguish spin-locked or not */
	if (!is_read_allowed(fi_info))
		return ERR_PTR(-EAGAIN);

	spin_lock(&fc->bg_lock);
	if (!fc->connected)
		return NULL;
	if (*pos >= 1)
		return NULL;

	(*pos)++;

	return search_req(&fc->bg_queue);
}

static void fuse_inflight_seq_bg_stop(struct seq_file *m, void *v)
{
	struct inode *inode = file_inode(m->file);
	struct fuse_conn *fc = pde_data(inode);
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);
	struct fuse_inflight_info *fi_info = sec_fc->fi.bg_info;

	if (!IS_ERR(v)) {
		spin_unlock(&fc->bg_lock);
		if (!v)
			fi_info->cur_reader = 0;
	}

	mutex_unlock(&fi_info->lock);
}

/*
 * Must not return an error
 */
static void *fuse_inflight_seq_bg_next(struct seq_file *m, void *v, loff_t *pos)
{
	struct fuse_req *req = v;
	struct inode *inode = file_inode(m->file);
	struct fuse_conn *fc = pde_data(inode);

	if (!fc->connected)
		return NULL;
	return search_next_req(req, &fc->bg_queue);
}

static const struct seq_operations fuse_inflight_seq_bg_ops = {
	.start = fuse_inflight_seq_bg_start,
	.stop = fuse_inflight_seq_bg_stop,
	.next = fuse_inflight_seq_bg_next,
	.show = fuse_inflight_seq_show_common,
};

/*
 * Read as musch information as possible from each request in the processing queue
 *
 * @pos: slot index of the processing queue
 */
static void *fuse_inflight_seq_processing_start(struct seq_file *m, loff_t *pos)
{
	struct inode *inode = file_inode(m->file);
	struct fuse_dev *fud = pde_data(inode);
	struct fuse_sec_dev *sec_fud = SEC_FUSE_DEV(fud);
	struct fuse_pqueue *pq = &fud->pq;
	struct fuse_inflight_info *fi_info = sec_fud->fi.processing_info;
	struct fuse_req *req;

	mutex_lock(&fi_info->lock);

	/* Must return error to distinguish spin-locked or not */
	if (!is_read_allowed(fi_info))
		return ERR_PTR(-EAGAIN);

	spin_lock(&pq->lock);
	if (!pq->connected)
		return NULL;

	/* skip remaining of list */
	if (*pos != 0)
		(*pos)++;
	for (; *pos < FUSE_PQ_HASH_SIZE; (*pos)++) {
		req = search_req(&pq->processing[*pos]);
		if (req)
			return req;
	}

	return NULL;
}

static void fuse_inflight_seq_processing_stop(struct seq_file *m, void *v)
{
	struct inode *inode = file_inode(m->file);
	struct fuse_dev *fud = pde_data(inode);
	struct fuse_sec_dev *sec_fud = SEC_FUSE_DEV(fud);
	struct fuse_pqueue *pq = &fud->pq;
	struct fuse_inflight_info *fi_info = sec_fud->fi.processing_info;

	if (!IS_ERR(v)) {
		spin_unlock(&pq->lock);
		if (!v)
			fi_info->cur_reader = 0;
	}

	mutex_unlock(&fi_info->lock);
}

/*
 * Must not return an error
 */
static void *fuse_inflight_seq_processing_next(struct seq_file *m, void *v, loff_t *pos)
{
	struct fuse_req *req = v;
	struct inode *inode = file_inode(m->file);
	struct fuse_dev *fud = pde_data(inode);
	struct fuse_pqueue *pq = &fud->pq;

	if (!pq->connected)
		return NULL;

	req = search_next_req(req, &pq->processing[*pos]);
	if (req)
		return req;

	while (++(*pos) < FUSE_PQ_HASH_SIZE) {
		req = search_req(&pq->processing[*pos]);
		if (req)
			return req;
	}

	return NULL;
}

static const struct seq_operations fuse_inflight_seq_processing_ops = {
	.start = fuse_inflight_seq_processing_start,
	.stop = fuse_inflight_seq_processing_stop,
	.next = fuse_inflight_seq_processing_next,
	.show = fuse_inflight_seq_show_common,
};

void fuse_inflight_create_node_on_mount(struct fuse_conn *fc, struct fuse_dev *fud)
{
	char name[NAME_MAX] = {0};
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);
	struct fuse_sec_dev *sec_fud = SEC_FUSE_DEV(fud);
	unsigned int fc_id = sec_fc->sec_fc_id;
	unsigned int pq_id;

	atomic_set(&sec_fc->fi.pq_id, 0);

	if (!fuse_inflight_proc_dir)
		return;

	scnprintf(name, NAME_MAX, "%i:%i-%u-pending", MAJOR(fc->dev), MINOR(fc->dev), fc_id);
	sec_fc->fi.pending_info = fuse_inflight_info_create(name,
			&fuse_inflight_seq_pending_ops,
			fc);

	scnprintf(name, NAME_MAX, "%i:%i-%u-bg", MAJOR(fc->dev), MINOR(fc->dev), fc_id);
	sec_fc->fi.bg_info = fuse_inflight_info_create(name,
			&fuse_inflight_seq_bg_ops,
			fc);

	pq_id = atomic_inc_return(&sec_fc->fi.pq_id);
	scnprintf(name, NAME_MAX, "%i:%i-%u-processing%u",
			MAJOR(fc->dev), MINOR(fc->dev), fc_id, pq_id);
	sec_fud->fi.processing_info = fuse_inflight_info_create(name,
			&fuse_inflight_seq_processing_ops,
			fud);
}

void fuse_inflight_remove_node(struct fuse_conn *fc)
{
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);

	if (!fuse_inflight_proc_dir)
		return;

	fuse_inflight_info_destroy(sec_fc->fi.pending_info);
	fuse_inflight_info_destroy(sec_fc->fi.bg_info);
}

void fuse_inflight_create_processing_node_on_clone(struct fuse_dev *fud)
{
	struct fuse_conn *fc = fud->fc;
	struct fuse_sec_conn *sec_fc = SEC_FUSE_CONN(fc);
	struct fuse_sec_dev *sec_fud = SEC_FUSE_DEV(fud);
	char name[NAME_MAX] = {0};
	unsigned int fc_id = sec_fc->sec_fc_id;
	unsigned int pq_id;

	if (!fuse_inflight_proc_dir)
		return;

	pq_id = atomic_inc_return(&sec_fc->fi.pq_id);
	scnprintf(name, NAME_MAX - 1, "%i:%i-%u-processing%d",
			MAJOR(fc->dev),
			MINOR(fc->dev),
			fc_id,
			pq_id);
	sec_fud->fi.processing_info = fuse_inflight_info_create(name,
			&fuse_inflight_seq_processing_ops,
			fud);
}

void fuse_inflight_remove_processing_node(struct fuse_dev *fud)
{
	struct fuse_sec_dev *sec_fud = SEC_FUSE_DEV(fud);

	if (!fuse_inflight_proc_dir)
		return;

	fuse_inflight_info_destroy(sec_fud->fi.processing_info);
}

void fuse_inflight_req_set(struct fuse_req *req, pid_t pid)
{
	struct fuse_sec_req *sec_req = SEC_FUSE_REQ(req);

	sec_req->fi.processed_by = pid;
}

#endif /* CONFIG_FUSE_INFLIGHT */
