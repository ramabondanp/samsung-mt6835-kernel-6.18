// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */
#include <linux/proc_fs.h>
#include <linux/dma-mapping.h>
#include <linux/seq_file.h>
#include <linux/delay.h>
#include <linux/spinlock.h>
#include <linux/poll.h>
#include <linux/device.h>
#include <linux/random.h>
#include <linux/io.h>
#include <linux/types.h>
#include <linux/slab.h>

#include "hw_logger.h"

#include "logger_v2_ipi.h"
#include "logger_v2_procfs.h"
#include "logger_v2.h"
#include "logger_v2_addr.h"
#include "logger_v2_ipi.h"


#include "logger_v2_smmu_ut.h"
#include "logger_v2_smmu_ut_logger_init.h"
#include <apummu_tbl.h>

static int _echo_mode;
static unsigned int _echo_size;

static u32 _echo_addr;
static int _prev_mode;

static int _smmu_check = -100;

static u32 hw_log_addr;
static u32 hw_log_h_addr;
static u32 lbc_size;
static u32 hw_log_size;
static u32 log_line_max_lens = HWLOG_LINE_SIZE;
static char *hw_log_va;
static u32 apu_logtop_addr;

static u32 ctrl_reg;
static u32 rvboot;

static struct proc_dir_entry *proc_root;
static struct proc_dir_entry *proc_smmu_ut;

static void logger_v2_set_hw_logger_st_addr(u32 hi, u32 lo)
{
	iowrite32(hi << LGR_APU_LOG_BUF_ST_ADDR_EXTEND_SHIFT &\
	LGR_APU_LOG_BUF_ST_ADDR_EXTEND_MASK, LGR_APU_LOG_BUF_ST_ADDR_EXTEND);

	if (_echo_mode == 3)
		iowrite32(_echo_addr, LGR_APU_LOG_BUF_ST_ADDR);
	else if (_echo_mode == 4)
		iowrite32(0x1fff00, LGR_APU_LOG_BUF_ST_ADDR);
	else
		iowrite32(lo, LGR_APU_LOG_BUF_ST_ADDR);

}

static void logger_v2_init_user_id(void)
{
	iowrite32(LGR_APU_LOG_MST_ID0_VAL, LGR_APU_LOG_MST_UPP_ID0);
	iowrite32(LGR_APU_LOG_MST_ID1_VAL, LGR_APU_LOG_MST_UPP_ID1);
	iowrite32(LGR_APU_LOG_MST_ID2_VAL, LGR_APU_LOG_MST_UPP_ID2);
	iowrite32(LGR_APU_LOG_MST_ID3_VAL, LGR_APU_LOG_MST_UPP_ID3);
	iowrite32(LGR_APU_LOG_MST_ID4_VAL, LGR_APU_LOG_MST_UPP_ID4);
	iowrite32(LGR_APU_LOG_MST_ID5_VAL, LGR_APU_LOG_MST_UPP_ID5);
	iowrite32(LGR_APU_LOG_MST_ID6_VAL, LGR_APU_LOG_MST_UPP_ID6);
	iowrite32(LGR_APU_LOG_MST_ID7_VAL, LGR_APU_LOG_MST_UPP_ID7);
	iowrite32(LGR_APU_LOG_MST_ID8_VAL, LGR_APU_LOG_MST_UPP_ID8);
	iowrite32(LGR_APU_LOG_MST_ID9_VAL, LGR_APU_LOG_MST_UPP_ID9);
	iowrite32(LGR_APU_LOG_MST_ID10_VAL, LGR_APU_LOG_MST_UPP_ID10);
	iowrite32(LGR_APU_LOG_MST_ID11_VAL, LGR_APU_LOG_MST_UPP_ID11);

	iowrite32(LGR_APU_LOG_MST_ID0_VAL, LGR_APU_LOG_MST_LOW_ID0);
	iowrite32(LGR_APU_LOG_MST_ID1_VAL, LGR_APU_LOG_MST_LOW_ID1);
	iowrite32(LGR_APU_LOG_MST_ID2_VAL, LGR_APU_LOG_MST_LOW_ID2);
	iowrite32(LGR_APU_LOG_MST_ID3_VAL, LGR_APU_LOG_MST_LOW_ID3);
	iowrite32(LGR_APU_LOG_MST_ID4_VAL, LGR_APU_LOG_MST_LOW_ID4);
	iowrite32(LGR_APU_LOG_MST_ID5_VAL, LGR_APU_LOG_MST_LOW_ID5);
	iowrite32(LGR_APU_LOG_MST_ID6_VAL, LGR_APU_LOG_MST_LOW_ID6);
	iowrite32(LGR_APU_LOG_MST_ID7_VAL, LGR_APU_LOG_MST_LOW_ID7);
	iowrite32(LGR_APU_LOG_MST_ID8_VAL, LGR_APU_LOG_MST_LOW_ID8);
	iowrite32(LGR_APU_LOG_MST_ID9_VAL, LGR_APU_LOG_MST_LOW_ID9);
	iowrite32(LGR_APU_LOG_MST_ID10_VAL, LGR_APU_LOG_MST_LOW_ID10);
	iowrite32(LGR_APU_LOG_MST_ID11_VAL, LGR_APU_LOG_MST_LOW_ID11);
}

static int logger_v2_rv_hw_logger_init(void)
{

	HWLOGR_INFO("kernel rv logger init started for smmu ut tool\n");
	iowrite32(0x0, LGR_APU_LOG_MST_ENA);



	iowrite32(LGR_APU_LOG_SB_VAL, LGR_APU_LOG_SB);

	logger_v2_set_hw_logger_st_addr(hw_log_h_addr, hw_log_addr);

	if(_echo_mode != 4)
		iowrite32(hw_log_size, LGR_APU_LOG_BUF_T_SIZE);
	else
		iowrite32(0x100000, LGR_APU_LOG_BUF_T_SIZE);

	/* Set lbc size */
	if (lbc_size > 0) {
		ctrl_reg = (LGR_APU_LOGTOP_CON_OVRWR_IRQ_EN_MASK |
			LGR_APU_LOGTOP_CON_LBC_ERR_IRQ_EN_MASK |
			LGR_APU_LOGTOP_CON_LBC_FULL_IRQ_EN_MASK |
			LGR_APU_LOGTOP_CON_LBC_FUNC_EN_MASK |
		LGR_APU_LOGTOP_CON_W_ST_IRQ_EN_MASK);

		iowrite32(lbc_size, LGR_APU_LOG_LBC_SIZE);
	} else {
		ctrl_reg = 0;
	}
	/* Set 64 or 128 bytes pre line */
	if (log_line_max_lens != 64)
		ctrl_reg |= LGR_APU_LOGTOP_CON_128_BURST_LEN_MASK;


	if (_echo_mode == 3) {
		iowrite32(_echo_addr / 16, LGR_APU_LOG_BUF_R_PTR);
		iowrite32(_echo_addr / 16, LGR_APU_LOG_BUF_ST_W_PTR);
	} else if (_echo_mode == 4) {
		iowrite32(((hw_log_h_addr & 0xF) << 28) | (hw_log_addr >> 4), \
			LGR_APU_LOG_BUF_R_PTR);
		iowrite32(0x1ffe00 >> 4, LGR_APU_LOG_BUF_ST_W_PTR);
	}else {
		iowrite32(((hw_log_h_addr & 0xF) << 28) | (hw_log_addr >> 4), \
			LGR_APU_LOG_BUF_R_PTR);
		iowrite32(((hw_log_h_addr & 0xF) << 28) | (hw_log_addr >> 4), \
			LGR_APU_LOG_BUF_ST_W_PTR);
	}

	/* Let hw load ST_ADDR & T_SIZE */
	iowrite32(0x3, LGR_APU_LOG_BUF_ADDR_INI);

	if(_echo_mode != 4)
		iowrite32(ioread32(LGR_APU_LOGTOP_CON) | ctrl_reg, LGR_APU_LOGTOP_CON);
	else
		iowrite32(0x1 << 6, LGR_APU_LOGTOP_CON);

	/* Configure each user ID range */
	logger_v2_init_user_id();

	/* Set enable bit */
	if(_echo_mode != 4)
		iowrite32(LGR_APU_LOG_MST_ENA_VAL, LGR_APU_LOG_MST_ENA);
	else
		iowrite32(0xffffffff, LGR_APU_LOG_MST_ENA);
	return 0;
}

static ssize_t logger_v2_proc_smmu_ut_write(struct file *flip,
	const char __user *buffer, size_t count, loff_t *f_pos)
{
	int ret = 0;

	if (apu_boot_flag == 1) {
		_echo_mode = -1;
		HWLOGR_INFO("NPU bring up success!! smmu ut tool disabled\n");
		return count;
	};

	if (count + 1 >= PROC_WRITE_BUFSIZE)
		return -ENOMEM;

	char *meta_buf = kzalloc(count+1, GFP_KERNEL);

	ret = copy_from_user(meta_buf, buffer, count);

	if (ret) {
		kfree(meta_buf);
		HWLOGR_ERR("copy_from_user failed (%d)\n", ret);
		goto out;
	}

	meta_buf[count] = '\0';
	HWLOGR_INFO("cmd = %s\n", meta_buf);

	_echo_mode = 0;
	_echo_size = 0;
	char *meta_next = strchr(meta_buf, ' ');

	if (meta_next == NULL) {
		kfree(meta_buf);
		HWLOGR_ERR("can't find next element in smmu ut command\n");
		goto out;
	};
	*meta_next = '\0';

	ret = kstrtouint(meta_buf, 0, &_echo_mode);
	if (ret) {
		kfree(meta_buf);
		HWLOGR_ERR("kstrtouint get mode failed (%d)\n", ret);
		goto out;
	};

	meta_next++;

	if (_echo_mode < 3)
		ret = kstrtouint(meta_next, 0, &_echo_size);
	else {
		ret = kstrtouint(meta_next, 0, &_echo_addr);
		_echo_size = 1024;
	};
	if (ret) {
		kfree(meta_buf);
		HWLOGR_ERR("kstrtouint get size (or addr) failed (%d)\n", ret);
		goto out;
	};

	HWLOGR_INFO("input mode = %u | input size = %u | input addr = 0x%x\n", \
		_echo_mode, _echo_size, _echo_addr);


	if (rvboot == 0 || _prev_mode > 2 || _echo_mode > 2) {
		_prev_mode = _echo_mode;
		logger_v2_rv_hw_logger_init();
		if (rvboot == 0) {
			rv_boot(0, 0, hw_log_addr, eAPUMMU_PAGE_LEN_4MB, \
			apu_logtop_addr, eAPUMMU_PAGE_LEN_512KB);
		}
		rvboot = 1;

		HWLOGR_INFO("logger st addr = 0x%x\n", ioread32(LGR_APU_LOG_BUF_ST_ADDR_EXTEND));
		HWLOGR_INFO("logger hi st addr = 0x%x\n", ioread32(LGR_APU_LOG_BUF_ST_ADDR));
		HWLOGR_INFO("logger read pointer = 0x%x\n", ioread32(LGR_APU_LOG_BUF_R_PTR));
		HWLOGR_INFO("logger write pointer = 0x%x\n", ioread32(LGR_APU_LOG_BUF_ST_W_PTR));
	} else {
		iowrite32(((hw_log_h_addr & 0xF) << 28) | (hw_log_addr >> 4), \
			LGR_APU_LOG_BUF_R_PTR);

		iowrite32(((hw_log_h_addr & 0xF) << 28) | (hw_log_addr >> 4), \
			LGR_APU_LOG_BUF_ST_W_PTR);

		iowrite32(0x3, LGR_APU_LOG_BUF_ADDR_INI);
	}


	if (_echo_mode > 0 && _echo_size % 4 == 0 && _echo_size < hw_log_size) {
		u32 *local_ans;
		if (_echo_mode != 3) {
		local_ans = kzalloc(_echo_size + 4, GFP_KERNEL);

		local_ans[_echo_size / 4] = 0x0; //set \0 at the end for printing kernel log
		}

		u32 smmu_rand;
		char chr_rand;

		for (unsigned int _wi = 0; _wi * 4 < _echo_size; _wi++) {
			// generate sth random and write to logger
			get_random_bytes(&smmu_rand, sizeof(smmu_rand));
			for (unsigned int _rchrid = 0;  _rchrid < 4; _rchrid++) {
				get_random_bytes(&chr_rand, sizeof(chr_rand));

				// make the output readable
				chr_rand = 32 + (chr_rand % (126 - 32 + 1));

				smmu_rand *= 0x100;
				smmu_rand += chr_rand;
			}
			iowrite32(smmu_rand, LOGGER_DATA_PORT);

			if (_echo_mode != 3)
				local_ans[_wi] = smmu_rand;
			if (_wi % 16 == 15)
				iowrite32(0x01, APU_LOG_DATA_FLUSH);
		};
		iowrite32(0x01, APU_LOG_DATA_FLUSH);
		hw_log_va[_echo_size] = 0x0;

		logger_v2_buf_invalidate(LOG_BUFF_NP);
		HWLOGR_INFO("APU_LOG_MST_ENA = 0x%x\n", ioread32(LGR_APU_LOG_MST_ENA));
		HWLOGR_INFO("APU_LOGTOP_CON = 0x%x\n",ioread32(LGR_APU_LOGTOP_CON));
		HWLOGR_INFO("APU_LOG_BUF_ST_ADDR_EXTEND = 0x%x\n",ioread32(LGR_APU_LOG_BUF_ST_ADDR_EXTEND));
		HWLOGR_INFO("APU_LOG_BUF_ST_ADDR = 0x%x\n",ioread32(LGR_APU_LOG_BUF_ST_ADDR));
		HWLOGR_INFO("APU_LOG_BUF_ST_W_PTR = 0x%x\n",ioread32(LGR_APU_LOG_BUF_ST_W_PTR));
		HWLOGR_INFO("APU_LOG_BUF_T_SIZE = 0x%x\n",ioread32(LGR_APU_LOG_BUF_T_SIZE));
		HWLOGR_INFO("Logger buffer content = %s\n", hw_log_va);

		if (_echo_mode < 3) {
		HWLOGR_INFO("Kernel Answer content = %s\n", (char *)local_ans);
		_smmu_check = memcmp(local_ans, (u32 *)hw_log_va, _echo_size);
		HWLOGR_INFO("memcpy result for smmu ut tool = %d | (0 means pass)\n", \
			_smmu_check);
		kfree(local_ans);
		};

	} else {
		HWLOGR_INFO("input size must satisfy the following conditions:\n");
		HWLOGR_INFO("input > 0, input %% 4 == 0, input < buffer size\n");
		HWLOGR_INFO("current input = %d\n", _echo_size);
	};
out:
	return count;
}

static int logger_v2_proc_smmu_ut_seq_show(struct seq_file *s, void *v)
{
	if (_echo_mode == -1) {
		seq_printf(s, "APU bring up success!! smmu ut tool disabled\n");
	} else if (_echo_mode == 1) {
		seq_printf(s, "input mode = %d\ninput size=%u\nCheck Result=%d\n", \
			_echo_mode, _echo_size, _smmu_check);
		seq_printf(s, "(check success only if Check Result=0)\n");

	} else if (_echo_mode == 2) {
		if (_smmu_check == 0)
			seq_printf(s, "SMMU check passed!\n");
		else
			seq_printf(s, "SMMU check failed!\n");
	} else if (_echo_mode == 3) {
		seq_printf(s, "irq validation mode, see kernel log for result\n\
		(pass if the logger write behavior triggers translation fault)");
	}
	return 0;
}

static int logger_v2_proc_smmu_ut_sqopen(struct inode *inode, struct file *file)
{
	return single_open(file, logger_v2_proc_smmu_ut_seq_show, NULL);
}

static const struct proc_ops proc_smmu_ut_ops = {
	.proc_open		= logger_v2_proc_smmu_ut_sqopen,
	.proc_write		= logger_v2_proc_smmu_ut_write,
	.proc_read		= seq_read,
	.proc_lseek		= seq_lseek,
	.proc_release	= single_release
};

int logger_v2_smmu_ut_create_procfs(struct platform_device *pdev, struct hw_logger_v2_platdata ut_platdata)
{
	int ret = 0;

	hw_log_addr = lower_32_bits(ut_platdata.log_buf_info_ptr->iova);
	hw_log_h_addr = upper_32_bits(ut_platdata.log_buf_info_ptr->iova);
	lbc_size = *ut_platdata.lbc_size_ptr;
	hw_log_size = ut_platdata.log_buf_info_ptr->size;
	hw_log_va = ut_platdata.log_buf_info_ptr->va;
	apu_logtop_addr = ut_platdata.data_port_va;

	proc_root = proc_mkdir(SMMU_UT_HWLOGR_DIR, NULL);
	ret = IS_ERR_OR_NULL(proc_root);
	if (ret) {
		HWLOGR_ERR("create dir fail (%d)\n", ret);
		goto out;
	}

	proc_smmu_ut = proc_create("smmu_ut_log", 0440,  proc_root, &proc_smmu_ut_ops);
	ret = IS_ERR_OR_NULL(proc_smmu_ut);
	if (ret) {
		HWLOGR_ERR("create ut test log fail (%d)\n", ret);
		goto out;
	}

out:
	return ret;
}

int logger_v2_smmu_ut_remove_procfs(struct platform_device *pdev)
{

	remove_proc_entry("smmu_ut_log", proc_root);
	remove_proc_entry(SMMU_UT_HWLOGR_DIR, NULL);
	return 0;
}
