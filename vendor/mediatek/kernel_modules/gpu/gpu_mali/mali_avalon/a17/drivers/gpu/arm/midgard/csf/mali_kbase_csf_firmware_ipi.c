#if IS_ENABLED(CONFIG_MALI_MTK_NEURAL_COMPUTE)

#include <mali_kbase.h>
#include <linux/pm_wakeup.h>
#include <linux/delay.h>
#include <platform/mtk_platform_common/mtk_platform_debug_vknc.h>

#include "mali_kbase_csf_firmware_ipi.h"
#include "mali_kbase_csf_firmware_log.h"
#include "mali_kbase_csf_kcpu.h"


static u32 kbase_mbox15_read(struct kbase_device *kbdev, u32 offset)
{
	u32 val = 0;
	if (offset < kbdev->gpu_mbox.reg_size) {
		val = ioread32(kbdev->gpu_mbox.reg + offset);
		MTK_VKNC_KLOGI(kbdev, "MBOX15 read: base(%p), offset(%u), address(%p), value(%u)",
			kbdev->gpu_mbox.reg, offset, kbdev->gpu_mbox.reg + offset, val);
	}
	return val;
}

static void kbase_mbox15_write(struct kbase_device *kbdev, u32 offset, u32 value)
{
	if (offset < kbdev->gpu_mbox.reg_size) {
		MTK_VKNC_KLOGI(kbdev, "MBOX15 write: base(%p), offset(%u), address(%p), value(%u)",
			kbdev->gpu_mbox.reg, offset, kbdev->gpu_mbox.reg + offset, value);
		iowrite32(value, kbdev->gpu_mbox.reg + offset);
	}
}

/*
 * APU_SEMA_CTRL0
 *
 * usr_bit: subsys_id
 * ctl:
 *	  0x1 - acquire hw semaphore
 *	  0x0 - release hw semaphore
 */
static int kbase_apu_hw_sema_ctl_per_mbox(struct kbase_device *kbdev, u8 usr_bit, u8 ctl, u32 timeout)
{
	u32 timeout_cnt = timeout;
	u8 ctl_bit = 0;

	if (ctl == 0x1) {
		// acquire is set
		ctl_bit = 0x1;
	} else if (ctl == 0x0) {
		// release is clear
		ctl_bit = 0x2;
	} else {
		return -EINVAL;
	}

	/* On the case of ctl == 0 (release semaphore), return fail if the semaphore currently not held by this user */
	u32 sema_sta = kbase_mbox15_read(kbdev, APU_MBOX_SEMA0_STA);
	if (ctl == 0 && (sema_sta & BIT(usr_bit)) == 0) {
		MTK_VKNC_KLOGE(kbdev, "release the mbox semaphore whicy is not hold by the user: user_bit:%d SEMA)_STA = 0x%08x",
						usr_bit, sema_sta);
		return -EINVAL;
	}

	kbase_mbox15_write(kbdev, APU_MBOX_SEMA0_CTRL, ctl_bit);

	/* On the case of ctl == 1, retry to make sure the semaphre is successfully acquired*/
	if (ctl == 1)
	{
		while ((kbase_mbox15_read(kbdev, APU_MBOX_SEMA0_STA) & BIT(usr_bit)) != BIT(usr_bit)) {
			if (timeout_cnt-- == 0) {
				/* timeout == 0 denotes trylock, no need to print error log */
				if (timeout > 0)
					MTK_VKNC_KLOGI(kbdev, "fail to acqurie mbox semaphore(usr_bit:%d, timeout_budget:%d), retry...",
									usr_bit, timeout_cnt);
				return -EBUSY;
			}

			udelay(1);
			kbase_mbox15_write(kbdev, APU_MBOX_SEMA0_CTRL, ctl_bit);
		}
	}

	return 0;
}

int kbase_apusys_rv_pwr_ctrl_guard(struct kbase_device *kbdev, u32 op)
{
	int ret = 0;
	int power_ref_count;

	MTK_VKNC_KLOGI(kbdev, "npu power ctrl guard: op:%u", op);

	unsigned long flags;
	spin_lock_irqsave(&kbdev->gpu_mbox.pwr_ref_count_lock, flags);

	power_ref_count = atomic_read(&kbdev->gpu_mbox.pwr_ref_count);
	if (op == 1) {
		if (power_ref_count > 0) {
			MTK_VKNC_KLOGI(kbdev,"current power_ref_count %d, op = 1", power_ref_count);
			atomic_inc(&kbdev->gpu_mbox.pwr_ref_count);
			goto end;
		}
		else if (power_ref_count < 0) {
			MTK_VKNC_KLOGE(kbdev,"invalid power_ref_count %d for op = 1!", power_ref_count);
			ret = -EINVAL;
			goto end;
		}
	}
	else if (op == 0) {
		if (power_ref_count > 1) {
			MTK_VKNC_KLOGI(kbdev,"current power_ref_count %d, op = 0", power_ref_count);
			atomic_dec(&kbdev->gpu_mbox.pwr_ref_count);
			goto end;
		}
		else if (power_ref_count <= 0) {
			MTK_VKNC_KLOGE(kbdev,"invalid power_ref_count %d for op = 0!", power_ref_count);
			ret = -EINVAL;
			goto end;
		}
	}

	ret = kbase_apu_hw_sema_ctl_per_mbox(kbdev, APU_HW_SEM_SYS_GPU_LINUX, 1, HW_SEM_TIMEOUT);
	if (ret) {
		MTK_VKNC_KLOGE(kbdev, "timeout on acquring the mbox semaphore");
		goto end;
	}

	/* Vote for power on / off */
	if (op == 0) {
		/* set wkup bit to 0 (use mbox15 for GPU linux power ctrl) */
		kbase_mbox15_write(kbdev, MBOX_WKUP_CFG, 0);

		__pm_relax(kbdev->npu_wakelock);
	} else if (op == 1) {
		__pm_stay_awake(kbdev->npu_wakelock);

		/* set wkup bit to 1 (use mbox15 for GPU linux power ctrl) */
		kbase_mbox15_write(kbdev, MBOX_WKUP_CFG, 1);
	}

	ret = kbase_apu_hw_sema_ctl_per_mbox(kbdev, APU_HW_SEM_SYS_GPU_LINUX, 0, HW_SEM_TIMEOUT);

	if (op == 1) {
		atomic_inc(&kbdev->gpu_mbox.pwr_ref_count);
	}
	else if (op == 0) {
		atomic_dec(&kbdev->gpu_mbox.pwr_ref_count);
	}


end:
	MTK_VKNC_KLOGI(kbdev, "final power_ref_count %d, op = %u\n", atomic_read(&kbdev->gpu_mbox.pwr_ref_count), op);
	spin_unlock_irqrestore(&kbdev->gpu_mbox.pwr_ref_count_lock, flags);

	return ret;
}

int kbase_apusys_rv_pwr_ctrl(struct kbase_device *kbdev, u32 tgid, u32 op)
{
	vknc_trace_write("B|%u|%s\n", tgid, __FUNCTION__);
	int ret = 0;
	int power_ref_count;

	MTK_VKNC_KLOGI(kbdev, "npu power ctrl: pid: %u, op:%u", tgid, op);

	unsigned long flags;
	spin_lock_irqsave(&kbdev->gpu_mbox.pwr_ref_count_lock, flags);

	power_ref_count = atomic_read(&kbdev->gpu_mbox.pwr_ref_count);
	if (op == 1) {
		if (power_ref_count > 0) {
			MTK_VKNC_KLOGI(kbdev,"current power_ref_count %d, op = 1", power_ref_count);
			atomic_inc(&kbdev->gpu_mbox.pwr_ref_count);
			goto end;
		}
		else if (power_ref_count < 0) {
			MTK_VKNC_KLOGE(kbdev,"invalid power_ref_count %d for op = 1!", power_ref_count);
			ret = -EINVAL;
			goto end;
		}
	}
	else if (op == 0) {
		if (power_ref_count > 1) {
			MTK_VKNC_KLOGI(kbdev,"current power_ref_count %d, op = 0", power_ref_count);
			atomic_dec(&kbdev->gpu_mbox.pwr_ref_count);
			goto end;
		}
		else if (power_ref_count <= 0) {
			MTK_VKNC_KLOGE(kbdev,"invalid power_ref_count %d for op = 0!", power_ref_count);
			ret = -EINVAL;
			goto end;
		}
	}

	ret = kbase_apu_hw_sema_ctl_per_mbox(kbdev, APU_HW_SEM_SYS_GPU_LINUX, 1, HW_SEM_TIMEOUT);
	if (ret) {
		MTK_VKNC_KLOGE(kbdev, "timeout on acquring the mbox semaphore");
		goto end;
	}

	/* Vote for power on / off */
	if (op == 0) {
		/* set wkup bit to 0 (use mbox15 for GPU linux power ctrl) */
		kbase_mbox15_write(kbdev, MBOX_WKUP_CFG, 0);

		__pm_relax(kbdev->npu_wakelock);
	} else if (op == 1) {
		__pm_stay_awake(kbdev->npu_wakelock);

		/* set wkup bit to 1 (use mbox15 for GPU linux power ctrl) */
		kbase_mbox15_write(kbdev, MBOX_WKUP_CFG, 1);
	}

	ret = kbase_apu_hw_sema_ctl_per_mbox(kbdev, APU_HW_SEM_SYS_GPU_LINUX, 0, HW_SEM_TIMEOUT);

	if (op == 1) {
		atomic_inc(&kbdev->gpu_mbox.pwr_ref_count);
	}
	else if (op == 0) {
		atomic_dec(&kbdev->gpu_mbox.pwr_ref_count);
	}


end:
	MTK_VKNC_KLOGI(kbdev, "final power_ref_count %d, op = %u\n", atomic_read(&kbdev->gpu_mbox.pwr_ref_count), op);
	spin_unlock_irqrestore(&kbdev->gpu_mbox.pwr_ref_count_lock, flags);

	vknc_trace_write("E|%u\n", tgid);
	return ret;
}

static void kbase_apu_mbox15_ack_outbox(struct kbase_device *kbdev)
{
	u32 irq_value = kbase_mbox15_read(kbdev, APU_OUTBOX_IRQ);
	kbase_mbox15_write(kbdev, APU_OUTBOX_IRQ, irq_value);
}

static void kbase_apu_mbox15_read_outbox(struct kbase_device *kbdev, struct apu_mbox_hdr *hdr)
{
	u32 i, val;

	for (i = 0; i < APU_MBOX_HDR_SLOTS; i++) {
		val = kbase_mbox15_read(kbdev, APU_OUTBOX + i * APU_MBOX_SLOT_SIZE);
		((u32 *)hdr)[i] = val;
	}
}

static void kbase_apu_mbox15_read_inbox(struct kbase_device *kbdev, struct apu_mbox_hdr *hdr)
{
	unsigned int i, val;

	for (i = 0; i < APU_MBOX_HDR_SLOTS; i++) {
		val = kbase_mbox15_read(kbdev, APU_INBOX + i * APU_MBOX_SLOT_SIZE);
		((u32 *)hdr)[i] = val;
	}
}

int kbase_apu_mbox15_wait_inbox(struct kbase_device *kbdev)
{
	unsigned long timeout;
	unsigned char irq, mask;
	struct apu_mbox_hdr hdr;

	timeout = jiffies + msecs_to_jiffies(WAIT_INBOX_TMO_MS);
	do {
		irq = kbase_mbox15_read(kbdev, APU_INBOX_IRQ);
		mask = kbase_mbox15_read(kbdev, APU_INBOX_IRQ_MASK);
		if (!(irq & ~mask)) {
			return 0;
		}

		if (time_after(jiffies, timeout))
			break;
	} while (irq & ~mask);

	/* second chance */
	irq = kbase_mbox15_read(kbdev, APU_INBOX_IRQ);
	mask = kbase_mbox15_read(kbdev, APU_INBOX_IRQ_MASK);
	if (!(irq & ~mask))
		return 0;

	kbase_apu_mbox15_read_inbox(kbdev, &hdr);

	MTK_VKNC_KLOGW(kbdev, "timeout on waiting mbox inbox. irq = 0x%x, mask = 0x%x, id = %u, len = %u, serial_no = %u, csum = 0x%x",
					irq, mask, hdr.id, hdr.len, hdr.serial_no, hdr.csum);
	return -EBUSY;
}

void kbase_apu_mbox15_write_inbox(struct kbase_device *kbdev, struct apu_mbox_hdr *hdr)
{
	unsigned int i, val;

	for (i = 0; i < APU_MBOX_HDR_SLOTS; i++) {
		val = ((unsigned int *)hdr)[i];
		kbase_mbox15_write(kbdev, APU_INBOX + i * APU_MBOX_SLOT_SIZE, val);
	}
}

void kbase_apu_mbox15_inbox_init(struct kbase_device *kbdev)
{
	kbase_mbox15_write(kbdev, APU_INBOX_IRQ_MASK, ~(1 << (APU_MBOX_HDR_SLOTS - 1)));
}

void kbase_apu_mbox15_hw_init(struct kbase_device *kbdev)
{
	kbase_apu_mbox15_inbox_init(kbdev);

	/* clear outbox IRQ */
	kbase_apu_mbox15_ack_outbox(kbdev);
}

void kbase_apu_mbox15_hw_exit(struct kbase_device *kbdev)
{
	/* mask inbox IRQ */
	kbase_mbox15_write(kbdev, APU_INBOX_IRQ_MASK, 0xff);
}

static inline void kbase_dump_msg_buf(struct kbase_device *kbdev, void *data, uint32_t len)
{
	if (likely(kbdev->vknc_debug_mode < VKNC_LOG_LEVEL_ALL)) {
		return;
	}

	struct device *dev = kbdev->dev;
	uint32_t i;
	int size = 64, num;
	uint8_t buf[64], *ptr = buf;
	int ret;

    struct mdw_gpu_ipi_msg *send_data = (struct mdw_gpu_ipi_msg *)data;
	MTK_VKNC_KLOGI(kbdev, "check ipi buffer. cmd_id=%llu, pid=%d, start_ts=%llu, softlimit=%d, boost_value=%d, target_time=%llu",
					send_data->enq_cmd_id, send_data->pid, send_data->start_ts_ns, send_data->softlimit,
					send_data->boost_value, send_data->dvfs_target_time);
	MTK_VKNC_KLOGI(kbdev, "================== dump message ==================");
	for (i = 0; i < len; i++) {
		num = snprintf(ptr, size, "%02x ", ((u8 *)data)[i]);
		if (num <= 0) {
			MTK_VKNC_KLOGW(kbdev, "snprintf return error(num = %d)", num);
			return;
		}
		size -= num;
		ptr += num;

		if ((i + 1) % 4 == 0) {
			ret = snprintf(ptr++, size--, " ");
			if (ret <= 0) {
				MTK_VKNC_KLOGW(kbdev, "snprintf return error(ret = %d)", ret);
				return;
			}
		}

		if ((i + 1) % 16 == 0 || (i + 1) >= len) {
			MTK_VKNC_KLOGI(kbdev, "%s", buf);
			size = 64;
			ptr = buf;
		}
	}
	MTK_VKNC_KLOGI(kbdev, "==================================================");
}

uint32_t calculate_csum(void *data, u32 len)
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

static int kbase_gpu_ipi_register(struct kbase_device *kbdev, u32 id,
		ipi_handler_t handler, void *priv)
{

	if (!kbdev || id <= GPU_IPI_MIN || id >= GPU_IPI_MAX ||
		WARN_ON(!handler)) {
		if (kbdev)
			MTK_VKNC_KLOGE(kbdev, "failed on registering gpu ipi. kbdev=%p, id=%d, handler=%p",
							kbdev, id, handler);
		return -EINVAL;
	}

	MTK_VKNC_KLOGI(kbdev, "register gpu ipi. kbdev=%p, id=%d, handler=%p, priv=%p",
					kbdev, id, handler, priv);

	kbdev->gpu_mbox.ipi_desc.handler = handler;
	kbdev->gpu_mbox.ipi_desc.priv = priv;

	return 0;
}

void gpu_ipi_unregister(struct kbase_device *kbdev, u32 id)
{
	if (!kbdev || id <= GPU_IPI_MIN || id >= GPU_IPI_MAX) {
		if (kbdev)
			MTK_VKNC_KLOGE(kbdev, "failed on unregistering gpu ipi. id=%d", id);
		return;
	}

	kbdev->gpu_mbox.ipi_desc.handler = NULL;
	kbdev->gpu_mbox.ipi_desc.priv = NULL;
}

static irqreturn_t top_half_kbase_gpu_ipi_handler(int irq, void *priv)
{
	struct kbase_device *kbdev = priv;
	MTK_VKNC_KLOGI(kbdev, "call into top half gpu ipi handler");
	MTK_VKNC_KLOGW(kbdev, "<perf> end nn");

	return IRQ_WAKE_THREAD;
}

static unsigned int temp_buf15[APU_SHARE_BUFFER_SIZE / 4];
static irqreturn_t kbase_gpu_ipi_handler(int irq, void *priv)
{
	struct kbase_device *kbdev = priv;
	ipi_handler_t handler;
	u32 id, len, calc_csum;
	struct apu_mbox_hdr hdr;
	bool finish = false;

	kbase_apu_mbox15_read_outbox(kbdev, &hdr);
	id = hdr.id;
	len = hdr.len;
	MTK_VKNC_KLOGI(kbdev, "call into gpu ipi handler. kbdev=%p, id=%u len=%u", kbdev, id, len);

	if (id <= GPU_IPI_MIN || id >= GPU_IPI_MAX) {
		MTK_VKNC_KLOGW(kbdev,"no such IPI id = %d", id);
		finish = true;
	}

	if (len > APU_SHARE_BUFFER_SIZE) {
		MTK_VKNC_KLOGW(kbdev, "ipi message too long(len=%d, max=%d)\n",
						len, APU_SHARE_BUFFER_SIZE);
		finish = true;
	}

	if (hdr.serial_no != kbdev->gpu_mbox.rx_serial_no15) {
		MTK_VKNC_KLOGW(kbdev, "unmatched serial_no: curr=%u, recv=%u",
						kbdev->gpu_mbox.rx_serial_no15, hdr.serial_no);
		/* correct the serial no. */
		kbdev->gpu_mbox.rx_serial_no15 = hdr.serial_no;
	}
	kbdev->gpu_mbox.rx_serial_no15++;

	if (!finish) {
		do {
			memcpy_fromio(temp_buf15, kbdev->gpu_mbox.recv_buf15, len);

			handler = kbdev->gpu_mbox.ipi_desc.handler;
			if (!handler) {
				MTK_VKNC_KLOGW(kbdev, "gpu ipi handler is not registered. id=%d", id);
			}
			else {
				handler(temp_buf15, len, kbdev->gpu_mbox.ipi_desc.priv);
			}

			calc_csum = calculate_csum(temp_buf15, len);
			if (calc_csum != hdr.csum) {
				MTK_VKNC_KLOGW(kbdev, "csum error: recv=0x%08x, calc=0x%08x. skip",
								hdr.csum, calc_csum);
				/* drop the message, since data cannot be trusted */
				break;
			}

			/* decrease pwr refcont on recieving irq */
			kbase_apusys_rv_pwr_ctrl_guard(kbdev, 0);

			/* find the ipi sending meta and process the corresponding vknc kcpu queue */
			unsigned long flags;
			spin_lock_irqsave(&kbdev->ipi_sending_meta_list_lock, flags);

			struct ipi_sending_meta *meta;
			bool find = false;
			list_for_each_entry(meta, &kbdev->ipi_sending_meta_list, link) {
				if (meta->sending_ipi_timestamp == ((struct mdw_gpu_ipi_msg *)temp_buf15)->start_ts_ns) {
					find = true;
					break;
				}
			}

			if (!find) {
				MTK_VKNC_KLOGE(kbdev, "cannot find the ipi sending meta. timestamp=%llu", ((struct mdw_gpu_ipi_msg *)temp_buf15)->start_ts_ns);
			} else {
				meta->is_sending_ipi_ack = true;
				meta->is_sending_ipi_timeout = false;
				MTK_VKNC_KLOGI(kbdev, "successfully handle the ipi irq, id=0x%x, len=%d, csum=0x%x, serial_no=%d",
								id, len, hdr.csum, hdr.serial_no);

				queue_work(meta->vknc_kcpu_queue->kctx->csf.kcpu_queues.kcpu_wq, &meta->vknc_kcpu_queue->work);
			}

			spin_unlock_irqrestore(&kbdev->ipi_sending_meta_list_lock, flags);
		} while(false);
	}

	kbase_apu_mbox15_ack_outbox(kbdev);
	return IRQ_HANDLED;
}

static void gpu_ut_ipi_handler(void *data, unsigned int len, void *priv)
{
	struct kbase_device *kbdev = priv;
	kbase_dump_msg_buf(kbdev, data, len);
}

static enum hrtimer_restart ipi_timeout_handler(struct hrtimer *timer)
{
	struct ipi_sending_meta *meta = container_of(timer, struct ipi_sending_meta, vknc_ipi_timeout_timer);
	struct kbase_device *kbdev = meta->vknc_kcpu_queue->kctx->kbdev;

	MTK_VKNC_KLOGE(kbdev, "ipi timeout");

	unsigned long flags;
	spin_lock_irqsave(&kbdev->ipi_sending_meta_list_lock, flags);

	meta->is_sending_ipi_timeout = true;
	queue_work(meta->vknc_kcpu_queue->kctx->csf.kcpu_queues.kcpu_wq, &meta->vknc_kcpu_queue->work);

	spin_unlock_irqrestore(&kbdev->ipi_sending_meta_list_lock, flags);

	return HRTIMER_NORESTART;
}

int kbase_csf_firmware_mbox_init(struct kbase_device *kbdev)
{
	static bool initialized = false;
	if (initialized)
	{
		return 0;
	}

	struct device_node *npusys_mbox_mem_node;
	dma_addr_t dma_addr;
	int ret = -EINVAL;

	/* mbox ipi shared buffer */
	npusys_mbox_mem_node = of_find_compatible_node(NULL, NULL, "mediatek,npu_npusys-ctrl_mem");
	if (!npusys_mbox_mem_node) {
			MTK_VKNC_KLOGE(kbdev, "dts,mediatek,npu_npusys-ctrl_mem not found!");
	} else {
		u64 npusys_mboxs_mem_start, npusys_mboxs_mem_size;
		of_property_read_u64_index(npusys_mbox_mem_node, "reg", 0, &npusys_mboxs_mem_start);
		of_property_read_u64_index(npusys_mbox_mem_node, "reg", 1, &npusys_mboxs_mem_size);
		MTK_VKNC_KLOGI(kbdev, "mbox buffer start=0x%llx, size=0x%llx",
						npusys_mboxs_mem_start,
						npusys_mboxs_mem_size);

		kbdev->csf.npusys_mbox15_mem_start = npusys_mboxs_mem_start + NPU_MEM_CTRL15_OFFSET;
		kbdev->csf.npusys_mbox15_mem_size = NPU_MEM_CTRL_SZ;

		void __iomem *npusys_mbox15_mem_base = memremap(kbdev->csf.npusys_mbox15_mem_start,
								kbdev->csf.npusys_mbox15_mem_size, MEMREMAP_WC);
		MTK_VKNC_KLOGI(kbdev, "mbox15 base va=0x%llx", (uint64_t)npusys_mbox15_mem_base);

		kbdev->gpu_mbox.recv_buf15 = (struct mtk_share_obj *)npusys_mbox15_mem_base;
		kbdev->gpu_mbox.send_buf15 = (struct mtk_share_obj *)(npusys_mbox15_mem_base + sizeof(struct mtk_share_obj));
		MTK_VKNC_KLOGI(kbdev, "mbox15_recv=0x%llx, mbox15_send=0x%llx",
						(uint64_t)kbdev->gpu_mbox.recv_buf15, (uint64_t)kbdev->gpu_mbox.send_buf15);
		memset_io(kbdev->gpu_mbox.recv_buf15, 0, 2*sizeof(struct mtk_share_obj));

		mutex_init(&kbdev->gpu_mbox.send_lock15);
		kbdev->gpu_mbox.tx_serial_no15 = 0;
		kbdev->gpu_mbox.rx_serial_no15 = 0;

		spin_lock_init(&kbdev->gpu_mbox.pwr_ref_count_lock);

		ret = 0;
	}

	if (!ret)
	{
		kbdev->npu_wakelock = wakeup_source_register(NULL, "npu_wakelock");

		if (!kbdev->npu_wakelock)
		{
			MTK_VKNC_KLOGE(kbdev, "failed to register wakelock");
			ret = -EINVAL;
		}
		else
		{
			MTK_VKNC_KLOGI(kbdev, "register wakelock success");
		}
	}

	if (!ret)
	{
		ret = devm_request_threaded_irq(kbdev->dev, kbdev->gpu_mbox.irq,
						top_half_kbase_gpu_ipi_handler, kbase_gpu_ipi_handler, IRQF_ONESHOT,
						"VKNC", kbdev);
		if (ret) {
			MTK_VKNC_KLOGE(kbdev, "failed to request irq=%d, ret=%d", kbdev->gpu_mbox.irq, ret);

			/* unregister registered wakelock */
			wakeup_source_unregister(kbdev->npu_wakelock);
		}
		else {
			MTK_VKNC_KLOGI(kbdev, "register mbox irq(%d) success", kbdev->gpu_mbox.irq);
		}
	}

	if (!ret)
	{
		kbase_apu_mbox15_hw_init(kbdev);

		kbase_gpu_ipi_register(kbdev, GPU_IPI_UT, gpu_ut_ipi_handler, kbdev);

		initialized = true;
	}

	return ret;
}

int setup_vknc_sending_meta(struct kbase_device *kbdev, struct kbase_kcpu_command_queue *kcpu_queue, u64 sending_ipi_timestamp)
{
	unsigned long flags;
	spin_lock_irqsave(&kbdev->ipi_sending_meta_list_lock, flags);

	struct ipi_sending_meta *meta;
	bool find = false;
	list_for_each_entry(meta, &kbdev->ipi_sending_meta_list, link) {
		if (meta->vknc_kcpu_queue == kcpu_queue) {
			find = true;
			meta->sending_ipi_timestamp = sending_ipi_timestamp;
			meta->is_sending_ipi_ack = false;
			meta->is_sending_ipi_timeout = false;
			hrtimer_start(&meta->vknc_ipi_timeout_timer, ktime_set(0, IPI_TIMEOUT), HRTIMER_MODE_REL);

			break;
		}
	}

	spin_unlock_irqrestore(&kbdev->ipi_sending_meta_list_lock, flags);

	if (!find) {
		meta = kzalloc(sizeof(struct ipi_sending_meta), GFP_KERNEL);
		if (!meta) {
			MTK_VKNC_KLOGE(kbdev, "fail to allocate memory for ipi sending meta ");
			return -ENOMEM;
		}
		meta->vknc_kcpu_queue = kcpu_queue;
		meta->vknc_kcpu_queue->is_vknc_kcpu_queue = true;
#if (KERNEL_VERSION(6, 15, 0) > LINUX_VERSION_CODE)
		hrtimer_init(&meta->vknc_ipi_timeout_timer, CLOCK_MONOTONIC, HRTIMER_MODE_REL);
		meta->vknc_ipi_timeout_timer.function = ipi_timeout_handler;
#else
		hrtimer_setup(&meta->vknc_ipi_timeout_timer, ipi_timeout_handler,
						CLOCK_MONOTONIC, HRTIMER_MODE_REL);
#endif

		spin_lock_irqsave(&kbdev->ipi_sending_meta_list_lock, flags);

		list_add(&meta->link, &kbdev->ipi_sending_meta_list);
		meta->sending_ipi_timestamp = sending_ipi_timestamp;
		meta->is_sending_ipi_ack = false;
		meta->is_sending_ipi_timeout = false;
		hrtimer_start(&meta->vknc_ipi_timeout_timer, ktime_set(0, IPI_TIMEOUT), HRTIMER_MODE_REL);

		spin_unlock_irqrestore(&kbdev->ipi_sending_meta_list_lock, flags);

		MTK_VKNC_KLOGI(kbdev, "the first time to send ipi via this vknc kcpu queue(%p). setup ipi sending meta for this queue",
						kcpu_queue);
	}

	return 0;
}

bool is_vknc_kcpu_queue(struct kbase_kcpu_command_queue *kcpu_queue)
{
	return kcpu_queue->is_vknc_kcpu_queue;
}

#endif  /* CONFIG_MALI_MTK_NEURAL_COMPUTE */
