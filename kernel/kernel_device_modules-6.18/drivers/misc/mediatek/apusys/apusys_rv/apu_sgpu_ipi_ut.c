// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#include <linux/dma-mapping.h>
#include <linux/interrupt.h>
#include <linux/irq.h>
#include <linux/wait.h>
#include <linux/lockdep.h>
#include <linux/time64.h>
#include <linux/kernel.h>
#include <linux/ratelimit.h>
#include <linux/rpmsg.h>
#include <linux/delay.h>
#include <linux/random.h>

#include "apusys_rv_trace.h"

#if IS_ENABLED(CONFIG_DEBUG_FS)
#include <linux/debugfs.h>
#include <linux/proc_fs.h>
#endif

#include <mt-plat/aee.h>

#include "mtk_apu_rpmsg.h"
#include "apu.h"
#include "apu_mbox.h"
#include "apu_ipi_config.h"
#include "apu_excep.h"

#define APU_HW_SEM_SYS_SGPU_LINUX (15UL)
#define SGPU_MBOX_ID (15)
#define HW_SEM_TIMEOUT (300) /* 300 us */

/* APU MBOX */
#define MBOX_WKUP_CFG (0x80)
#define MBOX_WKUP_MASK (0x84)
#define MBOX_FUNC_CFG (0xb0)
#define MBOX_DOMAIN_CFG (0xe0)

/* mbox15 base address */
#define APU_MBOX_SGPU (g_gpu.apu_mbox15)

#define APU_MBOX(i)		\
		(APU_MBOX_##i)
#define APU_MBOX_FUNC_CFG(i) \
		(APU_MBOX_##i + MBOX_FUNC_CFG)
#define APU_MBOX_DOMAIN_CFG(i) \
		(APU_MBOX_##i + MBOX_DOMAIN_CFG)
#define APU_MBOX_WKUP_CFG(i) \
		(APU_MBOX_##i + MBOX_WKUP_CFG)

/* apu_mbox register definition for mbox addr change*/
#define APU_MBOX_SEMA0_CTRL (0x090)
#define APU_MBOX_SEMA0_RST  (0x094)
#define APU_MBOX_SEMA0_STA  (0x098)
#define APU_MBOX_SEMA1_CTRL (0x0A0)
#define APU_MBOX_SEMA1_RST  (0x0A4)
#define APU_MBOX_SEMA1_STA  (0x0A8)
#define APU_MBOX_DUMMY      (0x040)
#define APU_MBOX_OFFSET(i)	(0x10000 * i)

#define GET_IPI_SUBID_FROM_ENUM(X) ((X)&0xFF)
#define GET_MBOX_ID_FROM_ENUM(X) (((X)>>8)&0xFF)
#define GET_ENUM_FROM_MBOX_IPI_ID(x, y) ((((unsigned int)X)<<8)|(y))

#define _INBOX15(_m)		(_m->apu_mbox15 + 0x0)
#define _OUTBOX15(_m)		(_m->apu_mbox15 + 0x20)
#define _DUMMY15(_m)		(_m->apu_mbox15 + 0x40)
#define _INBOX15_IRQ(_m)		(_m->apu_mbox15 + 0xc0)
#define _OUTBOX15_IRQ(_m)		(_m->apu_mbox15 + 0xc4)
#define _INBOX15_IRQ_MASK(_m)	(_m->apu_mbox15 + 0xd0)
#define _OUTBOX15_IRQ_MASK(_m)	(_m->apu_mbox15 + 0xd8)

#define WAIT_INBOX_TMO_MS	3000

enum {
	SGPU_IPI_MIN  = (SGPU_MBOX_ID<<8) | 0,
	SGPU_IPI_MIDDLEWARE,
	SGPU_IPI_UT,
	SGPU_IPI_MAX,
};
#define GPU_IPI_NUMBER (GET_IPI_SUBID_FROM_ENUM(SGPU_IPI_MAX))


struct mtk_gpu {
	struct device *dev;

	void *apu_mbox15; /* mbox15 base */
	int apu_mbox15_irq_number;

	u32 ipi_id;
	bool ipi_id_ack[GPU_IPI_NUMBER]; /* per-ipi ack */
	struct apu_ipi_desc ipi_desc[GPU_IPI_NUMBER];
	wait_queue_head_t ack_wq; /* for waiting for ipi ack */

	unsigned int tx_serial_no15;
	unsigned int rx_serial_no15;

	struct mutex send_lock15;

	struct mtk_share_obj *recv_buf15;
	struct mtk_share_obj *send_buf15;
};

static struct mtk_gpu g_gpu;

static unsigned int temp_buf15[APU_SHARE_BUFFER_SIZE / 4];

/////////////////////////////////////////////////////////////////////////////////////

/*
 * APU_SEMA_CTRL0
 *
 * usr_bit: subsys_id
 * ctl:
 *      0x1 - acquire hw semaphore
 *      0x0 - release hw semaphore
 */
static int apu_hw_sema_ctl_per_mbox(void *sem_ctrl_addr, void *sem_sta_addr,
		uint8_t usr_bit, uint8_t ctl, uint32_t timeout, uint8_t bypass)
{
	uint32_t timeout_cnt = timeout;
	uint8_t ctl_bit = 0;

	if (ctl == 0x1) {
		// acquire is set
		ctl_bit = 0x1;
	} else if (ctl == 0x0) {
		// release is clear
		ctl_bit = 0x2;
	} else {
		return -EINVAL;
	}

	/* return fail if semaphore currently not held by this user */
	if (ctl == 0 && ((ioread32(sem_sta_addr) & BIT(usr_bit)) == 0) && !bypass) {
		pr_info("%s: release error: usr_bit:%d ctl:%d (sem_addr(0x%llx) = 0x%08x)\n",
			__func__, usr_bit, ctl,	(u64)sem_sta_addr, ioread32(sem_sta_addr));
		return -EINVAL;
	}

	iowrite32(ctl_bit, sem_ctrl_addr);

	/* no need to check register value for semaphore release
	 * need to consider other host may acquire hw sem right after release
	 * -> register check may be fail but actually no error occurred
	 */
	if (ctl == 0)
		goto end;

	while ((ioread32(sem_sta_addr) & BIT(usr_bit))
			!= BIT(usr_bit)) {

		if (timeout_cnt-- == 0) {
			/* timeout == 0 denotes trylock, no need to print error log */
			if (timeout > 0)
				pr_info("%s: timeout usr_bit:%d ctl:%d tmo:%d (addr(0x%llx) = 0x%08x)\n",
					__func__, usr_bit, ctl, timeout,
					(u64)sem_sta_addr, ioread32(sem_sta_addr));
			return -EBUSY;
		}

		udelay(1);
		iowrite32(ctl_bit, sem_ctrl_addr);
	}

end:

	return 0;
}

static int apusys_rv_pwr_ctrl(uint32_t op)
{
	int ret = 0;

	pr_info("%s: op(%d)\n", __func__, op);

	ret = apu_hw_sema_ctl_per_mbox(APU_MBOX(SGPU) + APU_MBOX_SEMA0_CTRL,
		APU_MBOX(SGPU) + APU_MBOX_SEMA0_STA, APU_HW_SEM_SYS_SGPU_LINUX, 1,
		HW_SEM_TIMEOUT, 0);
	if (ret) {
		pr_info("%s(%d): sem acquire timeout\n", __func__, op);
		return ret;
	}

	/* Vote for power on / off */
	if (op == 0) {
		/* set wkup bit to 0 (use mbox15 for GPU linux power ctrl) */
		iowrite32(0, APU_MBOX_WKUP_CFG(SGPU));
	} else if (op == 1) {
		/* set wkup bit to 1 (use mbox15 for GPU linux power ctrl) */
		iowrite32(1, APU_MBOX_WKUP_CFG(SGPU));
	}

	ret = apu_hw_sema_ctl_per_mbox(APU_MBOX(SGPU) + APU_MBOX_SEMA0_CTRL,
		APU_MBOX(SGPU) + APU_MBOX_SEMA0_STA,
		APU_HW_SEM_SYS_SGPU_LINUX, 0, HW_SEM_TIMEOUT, 0);
	if (ret)
		pr_info("%s(%d): sem release timeout\n", __func__, op);

	return ret;
}

/////////////////////////////////////////////////////////////////////////////////////

static void apu_mbox15_ack_outbox(struct mtk_gpu *gpu)
{
	iowrite32(ioread32(_OUTBOX15_IRQ(gpu)),
		  _OUTBOX15_IRQ(gpu));
}

static void apu_mbox15_read_outbox(struct mtk_gpu *gpu, struct apu_mbox_hdr *hdr)
{
	unsigned int i, val;

	for (i = 0; i < APU_MBOX_HDR_SLOTS; i++) {
		val = ioread32(_OUTBOX15(gpu) + i * APU_MBOX_SLOT_SIZE);
		((u32 *)hdr)[i] = val;
	}
}

static void apu_mbox15_read_inbox(struct mtk_gpu *gpu, struct apu_mbox_hdr *hdr)
{
	unsigned int i, val;

	for (i = 0; i < APU_MBOX_HDR_SLOTS; i++) {
		val = ioread32(_INBOX15(gpu) + i * APU_MBOX_SLOT_SIZE);
		((u32 *)hdr)[i] = val;
	}
}

static int apu_mbox15_wait_inbox(struct mtk_gpu *gpu)
{
	unsigned long timeout;
	unsigned char irq, mask;
	struct apu_mbox_hdr hdr;

	timeout = jiffies + msecs_to_jiffies(WAIT_INBOX_TMO_MS);
	do {
		irq = ioread32(_INBOX15_IRQ(gpu));
		mask = ioread32(_INBOX15_IRQ_MASK(gpu));
		if (!(irq & ~mask))
			return 0;

		if (time_after(jiffies, timeout))
			break;
	} while (irq & ~mask);

	/* second chance */
	irq = ioread32(_INBOX15_IRQ(gpu));
	mask = ioread32(_INBOX15_IRQ_MASK(gpu));
	if (!(irq & ~mask))
		return 0;

	apu_mbox15_read_inbox(gpu, &hdr);

	dev_info(gpu->dev,
		"%s: timeout. irq = 0x%x, mask = 0x%x, id = %u, len = %u, serial_no = %u, csum = 0x%x\n",
		__func__, irq, mask, hdr.id, hdr.len, hdr.serial_no, hdr.csum);
	return -EBUSY;
}

static void apu_mbox15_write_inbox(struct mtk_gpu *gpu, struct apu_mbox_hdr *hdr)
{
	unsigned int i, val;

	for (i = 0; i < APU_MBOX_HDR_SLOTS; i++) {
		val = ((unsigned int *)hdr)[i];
		iowrite32(val, _INBOX15(gpu) +  i * APU_MBOX_SLOT_SIZE);
	}
}

static void apu_mbox15_inbox_init(struct mtk_gpu *gpu)
{
	iowrite32(~(1 << (APU_MBOX_HDR_SLOTS - 1)),
		  _INBOX15_IRQ_MASK(gpu));
}

static void apu_mbox15_hw_init(struct mtk_gpu *gpu)
{
	apu_mbox15_inbox_init(gpu);

	/* clear outbox IRQ */
	apu_mbox15_ack_outbox(gpu);
}

static void apu_mbox15_hw_exit(struct mtk_gpu *gpu)
{
	/* mask inbox IRQ */
	iowrite32(0xff, _INBOX15_IRQ_MASK(gpu));
}

static inline void dump_msg_buf(struct mtk_gpu *gpu, void *data, uint32_t len)
{
	struct device *dev = gpu->dev;
	uint32_t i;
	int size = 64, num;
	uint8_t buf[64], *ptr = buf;
	int ret;

	dev_info(dev, "===== dump message =====\n");
	for (i = 0; i < len; i++) {
		num = snprintf(ptr, size, "%02x ", ((u8 *)data)[i]);
		if (num <= 0) {
			dev_info(dev, "%s: snprintf return error(num = %d)\n",
				__func__, num);
			return;
		}
		size -= num;
		ptr += num;

		if ((i + 1) % 4 == 0) {
			ret = snprintf(ptr++, size--, " ");
			if (ret <= 0) {
				dev_info(dev, "%s: snprintf return error(ret = %d)\n",
					__func__, ret);
				return;
			}
		}

		if ((i + 1) % 16 == 0 || (i + 1) >= len) {
			dev_info(dev, "%s\n", buf);
			size = 64;
			ptr = buf;
		}
	}
	dev_info(dev, "========================\n");
}

static uint32_t calculate_csum(void *data, u32 len)
{
	u32 csum = 0, res = 0, i;
	u8 *ptr;

	for (i = 0; i < (len / sizeof(csum)); i++)
		csum += *(((u32 *)data) + i);

	ptr = (u8 *)data + len / sizeof(csum) * sizeof(csum);
	for (i = 0; i < (len % sizeof(csum)); i++)
		res |= *(ptr + i) << i * 8;

	csum += res;

	return csum;
}

static int sgpu_ipi_register(struct mtk_gpu *gpu, u32 id,
		ipi_handler_t handler, void *priv)
{
	u32 subid = GET_IPI_SUBID_FROM_ENUM(id);

	if (!gpu || id <= SGPU_IPI_MIN || id >= SGPU_IPI_MAX ||
		WARN_ON(!handler)) {
		if (gpu)
			dev_info(gpu->dev,
				"%s failed. gpu=%p, id=%d, handler=%p, priv=%p\n",
				__func__, gpu, id, handler, priv);
		return -EINVAL;
	}

	dev_info(gpu->dev, "%s: gpu=%p, ipi=%d, handler=%p, priv=%p",
		 __func__, gpu, id, handler, priv);

	mutex_lock(&gpu->ipi_desc[subid].lock);
	gpu->ipi_desc[subid].handler = handler;
	gpu->ipi_desc[subid].priv = priv;
	mutex_unlock(&gpu->ipi_desc[subid].lock);

	return 0;
}

static void sgpu_ipi_unregister(struct mtk_gpu *gpu, u32 id)
{
	u32 subid = GET_IPI_SUBID_FROM_ENUM(id);

	if (!gpu || id <= SGPU_IPI_MIN || id >= SGPU_IPI_MAX) {
		if (gpu)
			dev_info(gpu->dev, "%s: invalid id=%d\n", __func__, id);
		return;
	}

	mutex_lock(&gpu->ipi_desc[subid].lock);
	gpu->ipi_desc[subid].handler = NULL;
	gpu->ipi_desc[subid].priv = NULL;
	mutex_unlock(&gpu->ipi_desc[subid].lock);
}

static int sgpu_ipi_send(struct mtk_gpu *gpu, u32 id, void *data, u32 len,
		u32 wait_ms)
{
	struct device *dev;
	struct apu_mbox_hdr hdr;
	unsigned long timeout;
	int ret = 0;
	u32 subid;

	pr_info("%s: id = 0x%x, len = %d in\n", __func__, id, len);

	if ((!gpu) || (id <= SGPU_IPI_MIN) ||
	    (id >= SGPU_IPI_MAX) ||
	    (len > APU_SHARE_BUFFER_SIZE) || (!data))
		return -EINVAL;

	dev = gpu->dev;
	subid = GET_IPI_SUBID_FROM_ENUM(id);

	mutex_lock(&gpu->send_lock15);

	/* re-init inbox mask everytime for aoc */
	apu_mbox15_inbox_init(gpu);

	ret = apu_mbox15_wait_inbox(gpu);
	if (ret) {
		dev_info(dev, "wait inbox fail, ret=%d\n", ret);
		goto unlock_mutex;
	}

	/* copy message payload to share buffer, need to do cache flush if
	 * the buffer is cacheable. currently not
	 */
	memcpy_toio(gpu->send_buf15, data, len);

	hdr.id = id;
	hdr.len = len;
	hdr.csum = calculate_csum(data, len);
	hdr.serial_no = gpu->tx_serial_no15++;

	/* set ack to false first before write inbox */
	gpu->ipi_id = id;
	gpu->ipi_id_ack[subid] = false;

	apu_mbox15_write_inbox(gpu, &hdr);

	/* poll ack from remote processor if wait_ms specified */
	if (wait_ms) {
		timeout = msecs_to_jiffies(wait_ms);
		ret = wait_event_timeout(gpu->ack_wq,
					 gpu->ipi_id_ack[subid],
					 timeout);

		if (!gpu->ipi_id_ack[subid] &&
			WARN(!ret, "apu ipi %d ack timeout!\n", id)) {
			ret = -ETIME;
		} else {
			ret = 0;
		}
		gpu->ipi_id_ack[subid] = false;
	}

unlock_mutex:
	mutex_unlock(&gpu->send_lock15);

	dev_info(dev,
		 "%s: ipi_id=0x%x, len=%d, csum=%x, serial_no=%d\n",
		 __func__, id, len, hdr.csum, hdr.serial_no);

	return ret;
}

static irqreturn_t sgpu_ipi_handler(int irq, void *priv)
{
	struct mtk_gpu *gpu = priv;
	struct device *dev = gpu->dev;
	ipi_handler_t handler;
	u32 id, subid, len, calc_csum;
	struct apu_mbox_hdr hdr;
	bool finish = false;

	apu_mbox15_read_outbox(gpu, &hdr);
	id = hdr.id;
	len = hdr.len;
	subid = GET_IPI_SUBID_FROM_ENUM(id);

	if (id <= SGPU_IPI_MIN || id >= SGPU_IPI_MAX) {
		dev_info(dev, "no such IPI id = %d\n", id);
		finish = true;
	}

	if (len > APU_SHARE_BUFFER_SIZE) {
		dev_info(dev, "IPI message too long(len %d, max %d)\n",
			len, APU_SHARE_BUFFER_SIZE);
		finish = true;
	}

	if (hdr.serial_no != gpu->rx_serial_no15) {
		dev_info(dev, "unmatched serial_no: curr=%u, recv=%u\n",
			gpu->rx_serial_no15, hdr.serial_no);
		/* correct the serial no. */
		gpu->rx_serial_no15 = hdr.serial_no;
	}
	gpu->rx_serial_no15++;

	if (finish)
		goto done;

	memcpy_fromio(temp_buf15, gpu->recv_buf15, len);

	/* ack after data copied */
	apu_mbox15_ack_outbox(gpu);

	calc_csum = calculate_csum(temp_buf15, len);
	if (calc_csum != hdr.csum) {
		dev_info(dev, "csum error: recv=0x%08x, calc=0x%08x, skip\n",
			hdr.csum, calc_csum);
		dump_msg_buf(gpu, temp_buf15, hdr.len);
		/* drop the message, since data cannot be trusted */
		return IRQ_HANDLED;
	}

	mutex_lock(&gpu->ipi_desc[subid].lock);

	handler = gpu->ipi_desc[subid].handler;
	if (!handler) {
		dev_info(dev, "IPI id=%d is not registered", id);
		mutex_unlock(&gpu->ipi_desc[subid].lock);
		goto out;
	}

	handler(temp_buf15, len, gpu->ipi_desc[subid].priv);

	mutex_unlock(&gpu->ipi_desc[subid].lock);

	gpu->ipi_id_ack[subid] = true;

	wake_up(&gpu->ack_wq);

out:
	dev_info(dev, "%s: ipi_id=0x%x, len=%d, csum=0x%x, serial_no=%d\n",
		__func__, id, len, hdr.csum, hdr.serial_no);

	return IRQ_HANDLED;

done:
	apu_mbox15_ack_outbox(gpu);

	return IRQ_HANDLED;
}

/////////////////////////////////////////////////////////////////////////////////////
static char cmp_data[128];

static int sgpu_ipi_ut(uint64_t loop)
{
	int ret, i, fail = 0;
	char send_data[128];
	char *string = "Hello world!!!";

	pr_info("%s: in\n", __func__);

	ret = apusys_rv_pwr_ctrl(1);

	for (i = 0; i < loop; i++) {
		pr_info("%s: (%d/%llu)\n", __func__, i + 1, loop);

		/* prepare data */
		if (snprintf(send_data, sizeof(send_data), "%s %d", string, i + 1) == 0) {
			fail++;
			ret = -1;
			continue;
		}

		pr_info("%s: send_data: %s\n", __func__, send_data);

		/* send data */
		sgpu_ipi_send(&g_gpu, SGPU_IPI_UT, send_data, strlen(send_data) + 1, 1000);

		/* check data */
		if (!memcmp(cmp_data, send_data, strlen(send_data) + 1)) {
			pr_info("%s: (%d/%llu) PASS\n", __func__, i + 1, loop);
		} else {
			pr_info("%s: (%d/%llu) FAIL\n", __func__, i + 1, loop);
			fail++;
			ret = -1;
		}
	}

	apusys_rv_pwr_ctrl(0);

	if (ret == 0)
		pr_info("%s: TEST PASS total loop %llu\n", __func__, loop);
	else
		pr_info("%s: TEST FAIL total loop %llu, fail %d\n", __func__, loop, fail);

	return ret;
}

struct mdw_gpu_ipi_msg {
	uint32_t version;          // version of the message
	uint64_t enq_cmd_id;       // enq cmd id (msut)
	uint32_t pid;              // pid  (must)
	uint32_t ret;              // results  0:sucess other:fail
	uint64_t start_ts_ns;      // start submit cmd time stamp
	uint32_t softlimit;        // preemption
	uint32_t boost_value;      // boost value
	uint64_t dvfs_target_time; // target time for dvfs
	uint64_t npu_start_ts_ns;  // start inference time stamp
	uint64_t npu_end_ts_ns;    // end inference time stamp
} __packed;

static struct mdw_gpu_ipi_msg gpu_msg;
static struct mdw_gpu_ipi_msg gpu_msg_h;

static int sgpu_ipi_submit_ut(uint64_t enq_id, uint64_t pid, uint64_t loop)
{
	int ret = 0, i, fail = 0;;

	pr_info("%s: in\n", __func__);

	ret = apusys_rv_pwr_ctrl(1);

	for (i = 0; i < loop; i++) {
		pr_info("%s: (%d/%llu)\n", __func__, i + 1, loop);

		/* prepare data */
		memset(&gpu_msg, 0, sizeof(gpu_msg));
		memset(&gpu_msg_h, 0, sizeof(gpu_msg_h));
		gpu_msg.enq_cmd_id = enq_id;
		gpu_msg.pid = (uint32_t)pid;

		pr_info("%s: enq_id(0x%llx) pid(%u)\n", __func__, gpu_msg.enq_cmd_id, gpu_msg.pid);
		/* send data */
		sgpu_ipi_send(&g_gpu, SGPU_IPI_MIDDLEWARE, &gpu_msg, sizeof(gpu_msg), 1000);
		//sgpu_ipi_send(&g_gpu, SGPU_IPI_UT, send_data, strlen(send_data) + 1, 1000);

		/* check data */
		if (!gpu_msg_h.ret) {
			pr_info("%s: (%d/%llu) PASS\n", __func__, i + 1, loop);
		} else {
			pr_info("%s: (%d/%llu) FAIL\n", __func__, i + 1, loop);
			fail++;
			ret = -1;
		}
	}

	apusys_rv_pwr_ctrl(0);

	if (ret == 0)
		pr_info("%s: TEST PASS total loop %llu\n", __func__, loop);
	else
		pr_info("%s: TEST FAIL total loop %llu, fail %d\n", __func__, loop, fail);

	return ret;
}

static void gpu_ut_ipi_handler(void *data, unsigned int len, void *priv)
{
	struct mtk_gpu *gpu = priv;

	dump_msg_buf(gpu, data, len);
	memcpy(cmp_data, data, len);

	dev_info(gpu->dev, "%s: recv_data: %s\n", __func__,  cmp_data);
}

static void gpu_submit_handler(void *data, unsigned int len, void *priv)
{
	struct mtk_gpu *gpu = priv;

//	dump_msg_buf(gpu, data, len);
	memcpy(&gpu_msg_h, data, len);

	dev_info(gpu->dev, "%s: recv_data_len: %d\n", __func__,  len);
}


/////////////////////////////////////////////////////////////////////////////////////

static int sgpu_ipi_dbg_show(struct seq_file *s, void *unused)
{
	return 0;
}

static int sgpu_ipi_dbg_open(struct inode *inode, struct file *file)
{
	return single_open(file, sgpu_ipi_dbg_show, inode->i_private);
}

#define IPI_DBG_MAX_ARGS	(5)

enum {
	GPU_IPI_RESERVED,
	GPU_IPI_CMD_UT,
	GPU_IPI_CMD_SUBMIT_UT,
	GPU_IPI_CMD_MAX
};
static ssize_t sgpu_ipi_dbg_write(struct file *flip, const char __user *buffer,
				 size_t count, loff_t *f_pos)
{
	char *tmp, *ptr, *token;
	uint64_t args[IPI_DBG_MAX_ARGS];
	int cmd = 0;
	int ret, i;

	/* to prevent integer overflow leading to undefined behavior */
	if (count == UINT_MAX) {
		pr_info("%s: invalid count = %lu\n", __func__, count);
		return -EINVAL;
	}

	tmp = kzalloc(count + 1, GFP_KERNEL);
	if (!tmp)
		return -ENOMEM;

	ret = copy_from_user(tmp, buffer, count);
	if (ret) {
		pr_info("%s: failed to copy user data, ret=%d\n",
			__func__, ret);
		goto out;
	}

	tmp[count] = '\0';
	ptr = tmp;

	token = strsep(&ptr, " ");
	if (strcmp(token, "ut") == 0) {
		cmd = GPU_IPI_CMD_UT;
	} else if (strcmp(token, "submit") == 0) {
		cmd = GPU_IPI_CMD_SUBMIT_UT;
		pr_info("%s: gpu submit test\n", __func__);
	} else {
		ret = -EINVAL;
		pr_info("%s: unknown ipi dbg cmd: %s\n", __func__, token);
		goto out;
	}

	for (i = 0; i < IPI_DBG_MAX_ARGS && (token = strsep(&ptr, " ")); i++) {
		ret = kstrtoull(token, 10, &args[i]);
		if (ret) {
			pr_info("%s: invalid parameter i=%d, p=%s\n",
				__func__, i, token);
			goto out;
		}
	}

	if (cmd == GPU_IPI_CMD_UT) {
		pr_info("%s: sgpu_ipi_ut test loop %llu\n", __func__, args[0]);
		sgpu_ipi_ut(args[0]);
	} else if (cmd == GPU_IPI_CMD_SUBMIT_UT) {
		pr_info("%s: gpu submit cmd test enq_id(0x%llx) pid(%llu) loop(%llu)\n", __func__,
			 args[0], args[1], args[2]);
		sgpu_ipi_submit_ut(args[0], args[1], args[2]);
	} else {
		pr_info("%s: unknown ipi dbg cmd: %d\n", __func__, cmd);
	}

	if (!ret)
		ret = count;

out:
	kfree(tmp);

	pr_info("%s: ret = %d\n", __func__, ret);

	return ret;
}

#define SGPU_IPI_DNAME	"sgpu_npu_ipi"
#define SGPU_IPI_FNAME	"ipi_dbg"
static struct dentry *ipi_dbg_root, *ipi_dbg_file;
static const struct file_operations sgpu_ipi_dbg_fops = {
	.open = sgpu_ipi_dbg_open,
	.read = seq_read,
	.llseek = seq_lseek,
	.release = single_release,
	.write = sgpu_ipi_dbg_write,
};

static int sgpu_ipi_dbg_init(void)
{
	ipi_dbg_root = debugfs_create_dir(SGPU_IPI_DNAME, NULL);
	if (IS_ERR_OR_NULL(ipi_dbg_root)) {
		pr_info("%s: failed to create debug dir %s\n",
			__func__, SGPU_IPI_DNAME);
		return -EINVAL;
	}

	ipi_dbg_file = debugfs_create_file(SGPU_IPI_FNAME, (0644), ipi_dbg_root,
					   NULL, &sgpu_ipi_dbg_fops);
	if (IS_ERR_OR_NULL(ipi_dbg_file)) {
		pr_info("%s: failed to create debug file %s\n",
			__func__, SGPU_IPI_FNAME);
		debugfs_remove_recursive(ipi_dbg_root);
		return -EINVAL;
	}

	return 0;
}

static void sgpu_ipi_dbg_exit(void)
{
	debugfs_remove(ipi_dbg_file);
	debugfs_remove_recursive(ipi_dbg_root);
}

/////////////////////////////////////////////////////////////////////////////////////

int apu_sgpu_ipi_ut_init(struct platform_device *pdev, struct mtk_apu *apu)
{
	struct device *dev = apu->dev;
	int i, ret = 0;
	struct mtk_gpu *gpu = &g_gpu;

	gpu->dev = dev;

	/* mbox is map as 0x100000 size, which is overlap mbox15*/
	// gpu->apu_mbox0 = apu->apu_mbox;
	gpu->apu_mbox15 = apu->apu_mbox + APU_MBOX_OFFSET(15);

	/* register mailbox IRQ */
	gpu->apu_mbox15_irq_number = platform_get_irq_byname(pdev, "mbox15_irq");
	dev_info(&pdev->dev, "%s: mbox15_irq = %d\n", __func__,
		 gpu->apu_mbox15_irq_number);

	gpu->tx_serial_no15 = 0;
	gpu->rx_serial_no15 = 0;
	gpu->recv_buf15 = apu->recv_buf15;
	gpu->send_buf15 = apu->send_buf15;

	mutex_init(&gpu->send_lock15);
	init_waitqueue_head(&gpu->ack_wq);

	for (i = 0; i < GPU_IPI_NUMBER; i++) {
		mutex_init(&gpu->ipi_desc[i].lock);
	}

	ret = devm_request_threaded_irq(&pdev->dev, gpu->apu_mbox15_irq_number,
				NULL, sgpu_ipi_handler, IRQF_ONESHOT,
				"gpu_ipi", gpu);
	if (ret < 0) {
		dev_info(&pdev->dev, "%s: failed to request irq %d, ret=%d\n",
			__func__, gpu->apu_mbox15_irq_number, ret);
		goto out;
	}

	apu_mbox15_hw_init(gpu);

	sgpu_ipi_dbg_init();

	/* UT handler */
	sgpu_ipi_register(gpu, SGPU_IPI_UT, gpu_ut_ipi_handler, gpu);

	/* GPU submit handler */
	sgpu_ipi_register(gpu, SGPU_IPI_MIDDLEWARE, gpu_submit_handler, gpu);

	return 0;

out:

	return ret;
}

void apu_sgpu_ipi_ut_remove(void)
{
	sgpu_ipi_unregister(&g_gpu, SGPU_IPI_UT);
	sgpu_ipi_unregister(&g_gpu, SGPU_IPI_MIDDLEWARE);

	sgpu_ipi_dbg_exit();
	apu_mbox15_hw_exit(&g_gpu);
}