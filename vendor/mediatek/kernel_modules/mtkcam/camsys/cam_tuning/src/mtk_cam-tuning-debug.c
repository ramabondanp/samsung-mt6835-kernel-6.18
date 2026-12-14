// SPDX-License-Identifier: GPL-2.0
//
// Copyright (c) 2025 MediaTek Inc.

#include <linux/types.h>
#include <linux/string.h>
#include <linux/errno.h>
#include <linux/atomic.h>
#include <linux/vmalloc.h>

#include "mtk_cam-tuning-debug.h"
#include "mtk_cam-tuning-util.h"

#define TUNING_MAX_SENSOR_ID 5

#define MAX_DUMP_BUFFER_NUM 20
struct dump_buffer {
	struct list_head list;

	void *addr;
	size_t size;

	int64_t frame_id;
};

struct dump_ctrl {
	int id;

	struct tuning_normal_dump *dump;

	struct dentry *dir_entry;
	struct dentry *ctrl_entry;
	struct dentry *data_entry;

	struct mutex op_lock;
	spinlock_t lock;
	int buffer_cnt;
	struct list_head buf_pool;
	struct list_head dump_list;

	struct dump_buffer *cur_read;
};

static struct dump_buffer *alloc_dump_buffer(size_t size)
{
	struct dump_buffer *buf;
	void *addr;

	addr = vmalloc(sizeof(*buf) + size);
	if (WARN_ON(!addr))
		return NULL;

	buf = addr;

	INIT_LIST_HEAD(&buf->list);
	buf->addr = addr + sizeof(*buf);
	buf->size = size;
	buf->frame_id = 0;

	return buf;
}

static bool enough_buf_size(struct dump_buffer *buf, void *arg)
{
	return buf->size >= *(size_t *)arg;
}

static bool match_frame_id(struct dump_buffer *buf, void *arg)
{
	return buf->frame_id == *(int64_t *)arg;
}

static bool first_entry(struct dump_buffer *buf, void *arg)
{
	return 1;
}

static struct dump_buffer *find_buffer_from_locked(struct list_head *list_head,
	bool (*func)(struct dump_buffer *buf, void *arg),
	void *arg)
{
	struct dump_buffer *buf;
	bool found;

	list_for_each_entry(buf, list_head, list) {
		found = func(buf, arg);
		if (found) {
			list_del(&buf->list);
			return buf;
		}
	}
	return NULL;
}

static struct dump_buffer *tuning_acquire_dump_buffer(struct dump_ctrl *ctrl,
					       size_t size)
{
	struct dump_buffer *release = NULL;
	struct dump_buffer *buf;
	int cnt;
	bool print_release = false;

	spin_lock(&ctrl->lock);

	buf = find_buffer_from_locked(&ctrl->buf_pool, enough_buf_size, &size);
	if (buf) {
		spin_unlock(&ctrl->lock);
		return buf;
	}

	if (ctrl->buffer_cnt < MAX_DUMP_BUFFER_NUM)
		goto SKIP_SEARCH;

	buf = find_buffer_from_locked(&ctrl->dump_list, enough_buf_size, &size);
	if (buf) {
		spin_unlock(&ctrl->lock);
		pr_info("%s: tuning recycle f %lld\n", __func__, buf->frame_id);
		return buf;
	}

	/* failed to find buffer w. enough size, realloc */
	release = find_buffer_from_locked(&ctrl->buf_pool,
					  first_entry, NULL);
	if (!release) {
		release = find_buffer_from_locked(&ctrl->dump_list,
						  first_entry, NULL);
		print_release = true;
	}

	if (release)
		--ctrl->buffer_cnt;

SKIP_SEARCH:
	spin_unlock(&ctrl->lock);

	if (release) {
		if (print_release)
			pr_info("%s: tuning recycle f %lld and release\n",
			__func__, release->frame_id);
		vfree(release);
	}

	buf = alloc_dump_buffer(size);
	if (WARN_ON(!buf))
		return NULL;

	spin_lock(&ctrl->lock);
	cnt = ++ctrl->buffer_cnt;
	spin_unlock(&ctrl->lock);

	pr_info("%s: tuning alloc num %d\n", __func__, cnt);
	return buf;
}

static void tuning_dump_ctrl_reset_cur_read(struct dump_ctrl *ctrl,
				    struct dump_buffer *buf,
				    spinlock_t *lock)
{
	if (lock)
		spin_lock(lock);

	if (ctrl->cur_read)
		list_add_tail(&ctrl->cur_read->list, &ctrl->buf_pool);

	ctrl->cur_read = buf;

	if (buf)
		pr_info("%s: tuning cur f %lld\n", __func__, buf->frame_id);

	if (lock)
		spin_unlock(lock);
}

static int tuning_dump_ctrl_set_cur_read(struct dump_ctrl *ctrl,
						int64_t frame_id)
{
	struct dump_buffer *buf;
	int ret;

	spin_lock(&ctrl->lock);

	buf = find_buffer_from_locked(&ctrl->dump_list,
					match_frame_id, &frame_id);
	tuning_dump_ctrl_reset_cur_read(ctrl, buf, NULL);

	ret = ctrl->cur_read ? 0 : -1;

	spin_unlock(&ctrl->lock);

	if (ret)
		pr_info("%s: warn. seq %lld not found.\n", __func__, frame_id);

	return ret;
}

static int tuning_dump_ctrl_set_cur_read_first(struct dump_ctrl *ctrl)
{
	struct dump_buffer *buf;
	int ret;

	spin_lock(&ctrl->lock);

	buf = list_first_entry_or_null(&ctrl->dump_list,
				       struct dump_buffer, list);
	if (buf)
		list_del(&buf->list);

	tuning_dump_ctrl_reset_cur_read(ctrl, buf, NULL);

	ret = ctrl->cur_read ? 0 : -1;

	spin_unlock(&ctrl->lock);

	if (ret)
		pr_info("%s: warn. not found.\n", __func__);

	return ret;
}

static int tuning_dump_ctrl_reset_buffers(struct dump_ctrl *ctrl, int release)
{
	struct dump_buffer *buf, *buf_prev;
	struct list_head release_list;

	INIT_LIST_HEAD(&release_list);

	spin_lock(&ctrl->lock);

	// move all buffers to pool
	tuning_dump_ctrl_reset_cur_read(ctrl, NULL, NULL);
	list_splice_init(&ctrl->dump_list, &ctrl->buf_pool);

	if (release) {
		list_splice_init(&ctrl->buf_pool, &release_list);
		ctrl->buffer_cnt = 0;
	}

	spin_unlock(&ctrl->lock);

	list_for_each_entry_safe(buf, buf_prev, &release_list, list) {

		list_del(&buf->list);

		vfree(buf);
	}

	return 0;
}

static void dump_ctrl_set_dump_status(struct dump_ctrl *ctrl, int enable)
{
	struct tuning_normal_dump *d = ctrl->dump;
	long bit = BIT(ctrl->id);

	if (enable)
		atomic_long_or(bit, &d->enabled);
	else
		atomic_long_andnot(bit, &d->enabled);
}

static int tuning_dbg_ctrl_open(struct inode *inode, struct file *file)
{
	struct dump_ctrl *ctrl = inode->i_private;

	if (WARN_ON(!ctrl))
		return -EFAULT;

	file->private_data = ctrl;
	return 0;
}

static ssize_t tuning_dbg_ctrl_write(struct file *file, const char __user *data,
			      size_t count, loff_t *ppos)
{
	struct dump_ctrl *ctrl;
	char str[16];
	char *parse_str;
	char *cmd_str;
	char *param_str_0;
	char *param_str_1;
	char cmd = 0;
	char sub_cmd = 0;
	unsigned long long frame_id = 0;

	ctrl = file->private_data;
	if (WARN_ON(!ctrl))
		return 0;

	if (count > sizeof(str) - 1) {
		pr_info("%s: tuning pipe %d: invalid cmd size %zu\n",
			__func__, ctrl->id, count);
		return -EINVAL;
	}

	memset(str, 0, sizeof(str));
	if (copy_from_user(str, data, count)) {
		pr_info("%s: tuning copy_from_user failed: pipe %d count %zu\n",
			__func__, ctrl->id, count);
		return -EINVAL;
	}

	parse_str = str;
	cmd_str = strsep(&parse_str, ":");
	if (!cmd_str)
		goto PROCESS_CMD_FAILED;

	param_str_0 = strsep(&parse_str, ":");
	if (!param_str_0)
		goto PROCESS_CMD_FAILED;

	cmd = cmd_str[0];
	sub_cmd = param_str_0[0];

	if (cmd == 'r') {

		if (sub_cmd == 'a') {
			if (tuning_dump_ctrl_set_cur_read_first(ctrl))
				goto PROCESS_CMD_FAILED;
			else
				goto PROCESS_CMD_DONE;
		}

		param_str_1 = strsep(&parse_str, ":");
		if (!param_str_1)
			goto PROCESS_CMD_FAILED;

		if (kstrtoull(param_str_1, 10, &frame_id))
			goto PROCESS_CMD_FAILED;

		if (sub_cmd == 's') {
			if (tuning_dump_ctrl_set_cur_read(ctrl,
							(int64_t)frame_id))
				goto PROCESS_CMD_FAILED;
		} else if (sub_cmd == 'e') {
			tuning_dump_ctrl_reset_cur_read(ctrl, NULL,
							&ctrl->lock);
		} else
			goto PROCESS_CMD_FAILED;

	} else if (cmd == 'd') {
		if (sub_cmd == 's' || sub_cmd == 'r') {

			mutex_lock(&ctrl->op_lock);
			tuning_dump_ctrl_reset_buffers(ctrl, 0);
			dump_ctrl_set_dump_status(ctrl, 1);
			mutex_unlock(&ctrl->op_lock);
		} else if (sub_cmd == 'e') {

			mutex_lock(&ctrl->op_lock);
			dump_ctrl_set_dump_status(ctrl, 0);
			tuning_dump_ctrl_reset_buffers(ctrl, 1);
			mutex_unlock(&ctrl->op_lock);
		} else
			goto PROCESS_CMD_FAILED;
	}

PROCESS_CMD_DONE:
	return count;

PROCESS_CMD_FAILED:
	pr_info("%s: tuning failed. pipe %d cmd = %c sub_cmd = %c\n",
		__func__, ctrl->id, cmd, sub_cmd);
	return -EINVAL;
}

static int tuning_dbg_data_open(struct inode *inode, struct file *file)
{
	struct dump_ctrl *ctrl = inode->i_private;

	if (WARN_ON(!ctrl))
		return -EFAULT;

	file->private_data = ctrl;

	return 0;
}

static ssize_t tuning_dbg_data_read(struct file *file, char __user *user_buf,
			     size_t count, loff_t *ppos)
{
	struct dump_ctrl *ctrl = file->private_data;
	struct dump_buffer *cur;
	ssize_t read_count;

	if (WARN_ON(!ctrl))
		return 0;

	cur = ctrl->cur_read;
	if (!cur) {
		pr_info("%s: not set cur_read yet\n", __func__);
		return 0;
	}

	read_count = simple_read_from_buffer(user_buf, count, ppos,
					     cur->addr, cur->size);
	return read_count;
}

static const struct file_operations dbg_ctrl_fops = {
	.owner = THIS_MODULE,
	.open = tuning_dbg_ctrl_open,
	.write = tuning_dbg_ctrl_write,
};

static const struct file_operations dbg_data_fops = {
	.owner = THIS_MODULE,
	.open = tuning_dbg_data_open,
	.read = tuning_dbg_data_read,
	.llseek = default_llseek,
};

static int dump_ctrl_init(struct dump_ctrl *ctrl,
				 struct tuning_normal_dump *dump,
				 int id)
{
	char name[4];

	if (snprintf(name, 4, "%d", id) < 0)
		return -ENOMEM;

	ctrl->id = id;
	ctrl->dump = dump;

	mutex_init(&ctrl->op_lock);
	spin_lock_init(&ctrl->lock);
	INIT_LIST_HEAD(&ctrl->buf_pool);
	INIT_LIST_HEAD(&ctrl->dump_list);

	ctrl->dir_entry = debugfs_create_dir(name, dump->dbg_entry);
	if (!ctrl->dir_entry) {
		pr_err("tuning failed to mkdir for %d\n", id);
		return -ENOMEM;
	}

	ctrl->ctrl_entry = debugfs_create_file("ctrl", 0660,
						ctrl->dir_entry,
						ctrl,
						&dbg_ctrl_fops);
	if (!ctrl->ctrl_entry) {
		pr_err("tuning failed to create ctrl file for %d\n", id);
		return -ENOMEM;
	}

	ctrl->data_entry = debugfs_create_file("data", 0440,
						ctrl->dir_entry,
						ctrl,
						&dbg_data_fops);
	if (!ctrl->data_entry) {
		pr_err("tuning failed to create data file for %d\n", id);
		return -ENOMEM;
	}
	return 0;
}

static int tuning_normal_dump_init(struct tuning_normal_dump *dump)
{
	int i;
	int ret;

	memset(dump, 0, sizeof(*dump));

	atomic_long_set(&dump->enabled, 0);

	dump->dbg_entry = debugfs_create_dir("mtk_cam_tuning_dbg", NULL);
	if (!dump->dbg_entry) {
		pr_err("tuning can't create debugfs\n");
		return -ENOMEM;
	}

	dump->num_ctrls = TUNING_MAX_SENSOR_ID;
	if (dump->num_ctrls <= 0)
		return 0;

	dump->ctrls = vzalloc(dump->num_ctrls * sizeof(*dump->ctrls));
	if (!dump->ctrls)
		return -ENOMEM;

	ret = 0;
	for (i = 0; i < dump->num_ctrls; i++)
		ret = ret || dump_ctrl_init(&dump->ctrls[i],
						dump, i);
	return ret;
}

int tuning_debug_init(struct tuning_debug *dbg)
{
	int ret;

	memset(dbg, 0, sizeof(*dbg));

	ret = tuning_normal_dump_init(&dbg->dump);
	return ret;
}

static inline bool tuning_normal_dump_enabled(struct tuning_normal_dump *d,
						int sensor_idx)
{
	long enabled = atomic_long_read(&d->enabled);

	return !!(enabled & BIT(sensor_idx));
}

bool tuning_debug_dump_enabled(struct tuning_debug *dbg, int sensor_idx)
{
	return tuning_normal_dump_enabled(&dbg->dump, sensor_idx);
}

static size_t required_buffer_size(struct tuning_dump_param *p)
{
	return sizeof(struct tuning_dump_header) +
		sizeof(struct ois_ring_buffer);
}

static int tuning_write_header(struct tuning_dump_param *p,
				struct tuning_dump_header *hdr,
				size_t buf_size)
{
	hdr->header_size = sizeof(*hdr);
	hdr->header_version = TUNING_DEBUG_HDR_VER;
	hdr->seq_num = p->p_cam_tuning->seq_num;
	hdr->frame_id = p->frame_id;
	hdr->ois_x = p->ois_x;
	hdr->ois_y = p->ois_y;
	hdr->avaliable_data = p->avaliable_data;
	hdr->exp_time_ns = p->p_cam_tuning->exp_time_ns;
	hdr->readout_time_ns = p->p_cam_tuning->readout_ns;
	hdr->sof_boottime_ns = p->p_cam_tuning->sof_boottime_ns;
	hdr->ois_buffer_offset = hdr->header_size;
	hdr->ois_buffer_size = sizeof(struct ois_ring_buffer);
	hdr->ois_buffer_data_offset = hdr->header_size +
				      offsetof(struct ois_ring_buffer, data);
	hdr->ois_buffer_data_size = sizeof(p->p_ois_buf->data);
	if (hdr->header_size + hdr->ois_buffer_size > buf_size) {
		pr_err("[%s] buf is not enough\n", __func__);
		return -1;
	}
	return 0;
}

static int tuning_dump_content_to_buf(void *buf, size_t buf_size,
				       void *src, size_t size,
				       size_t offset)
{
	if (!size)
		return 0;

	if (!buf || offset + size > buf_size) {
		pr_err("buf(%p) buf_size(%zu) offset(%zu) size(%zu)",
			buf, buf_size, offset, size);
		return -1;
	}

	memcpy(buf + offset, src, size);
	return 0;
}

static int tuning_dump_to_buf(struct tuning_dump_param *p,
			       void *buf, size_t buf_size)
{
	struct tuning_dump_header *hdr;
	int ret = 0;

	if (buf_size < sizeof(*hdr))
		return -1;

	hdr = (struct tuning_dump_header *)buf;
	memset(hdr, 0, sizeof(*hdr));

	if (tuning_write_header(p, hdr, buf_size))
		return -1;

	ret = tuning_dump_content_to_buf(buf, buf_size,
					p->p_ois_buf, hdr->ois_buffer_size,
					hdr->ois_buffer_offset);
	return ret;
}

int tuning_debug_dump(struct tuning_debug *dbg,
		       int sensor_idx, struct tuning_dump_param *p)
{
	struct tuning_normal_dump *dump;
	struct dump_ctrl *ctrl;
	size_t size;
	struct dump_buffer *buf;
	int ret = -1;

	dump = &dbg->dump;

	if (sensor_idx < 0 || sensor_idx >= dump->num_ctrls)
		return -1;

	ctrl = &dump->ctrls[sensor_idx];

	size  = required_buffer_size(p);

	mutex_lock(&ctrl->op_lock);

	/* check again within op_lock */
	if (!tuning_normal_dump_enabled(dump, sensor_idx))
		goto EXIT;

	buf = tuning_acquire_dump_buffer(ctrl, size);
	if (!buf) {
		pr_err("%s: tuningno buf to dump, size %zu\n", __func__, size);
		goto EXIT;
	}
	ret = tuning_dump_to_buf(p, buf->addr, buf->size);
	if (ret) {
		spin_lock(&ctrl->lock);
		list_add_tail(&buf->list, &ctrl->buf_pool);
		spin_unlock(&ctrl->lock);
		goto EXIT;
	}

	buf->frame_id = p->frame_id;

	spin_lock(&ctrl->lock);
	list_add_tail(&buf->list, &ctrl->dump_list);
	spin_unlock(&ctrl->lock);

EXIT:
	mutex_unlock(&ctrl->op_lock);
	pr_info("%s: tuning ctx %d f %lld, buf_size %zu ret = %d\n",
		 __func__,
		 sensor_idx, p->frame_id, size, ret);
	return 0;
}

static void tuning_dump_ctrl_deinit(struct dump_ctrl *ctrl)
{
	debugfs_remove(ctrl->data_entry);
	debugfs_remove(ctrl->ctrl_entry);
	debugfs_remove(ctrl->dir_entry);
	tuning_dump_ctrl_reset_buffers(ctrl, 1);
}

static void tuning_normal_dump_deinit(struct tuning_normal_dump *dump)
{
	int i;

	for (i = 0; i < dump->num_ctrls; i++)
		tuning_dump_ctrl_deinit(&dump->ctrls[i]);

	debugfs_remove(dump->dbg_entry);
}

void tuning_debug_deinit(struct tuning_debug *dbg)
{
	tuning_normal_dump_deinit(&dbg->dump);
}
