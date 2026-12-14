// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/sched.h>
#include <linux/types.h>
#include <linux/slab.h>
#include <linux/io.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <linux/of_address.h>
#include <linux/of_device.h>
#include <linux/cpufreq.h>
#include <uapi/asm-generic/errno-base.h>
#include <linux/kthread.h>
#include <linux/delay.h>
#include "thermal_interface.h"
#include "mcupm_ipi_id.h"
#include "mtk_tinysys_ipi.h"
#include "hal_trace.h"
#include "hal_sysfs.h"
#include "hal_cpu.h"
#include "hal_base.h"
#include "hal_usedext.h"

#define LUT_NR_TOTAL_TYPE	  GENMASK(7, 0)
#define LUT_NR_CPU_TYPE		  GENMASK(11, 8)
#define LUT_NR_DSU_TYPE		  GENMASK(15, 12)
#define MCUPM_MBOX_SLOT_SIZE      0x4
#define MAX_INIT_DURATION_SEC     3600
#define MAX_RECV_IRQ_RETRY_NUM    5
#define RECV_IRQ_INIT_GIVEUP(val) ((val) <= -MAX_RECV_IRQ_RETRY_NUM)
#define RECV_IRQ_INIT_DONE(val)   ((val) > 0)
#define DEFAULT_RECV_IRQ_ENABLE   1

static struct wl_info wl_info;
static struct cpuhvfs_info cpuhvfs_info;
static struct cpuqos_info cpuqos_info;
static struct kobject *hal_cpu_kobj;
static struct task_struct *recv_thermal_irq_tsk;
static struct task_struct *init_tsk;
static struct hal_cpu_data ext_data;
static struct hal_cpu_irq_data_s irq_data_s;
static int recv_thermal_irq_data[max_mcupm];
static bool platform_percore_thermal;
static bool platform_recv_irq_enable;

static void hal_cpu_trace(const char *fmt, ...)
{
	char log[LOG_BUFFER_SIZE];
	va_list args;
	int len;

	if (!trace_hal_cpu_trace_enabled())
		return;

	va_start(args, fmt);
	len = vsnprintf(log, sizeof(log), fmt, args);

	if (unlikely(len == LOG_BUFFER_SIZE))
		log[LOG_BUFFER_SIZE - 1] = '\0';
	va_end(args);
	trace_hal_cpu_trace(log);
}

static ssize_t addr_info_show(struct kobject *kobj,
		struct kobj_attribute *attr,
		char *buf)
{
	char *temp = NULL;
	int i;
	int pos = 0;
	int length = 0;
	int buffer_size = HAL_SYSFS_MAX_BUFF_SIZE;

	temp = kcalloc(buffer_size, sizeof(char), GFP_KERNEL);
	if (!temp)
		goto out;

	length = scnprintf(temp + pos, buffer_size - pos, "wl_info:\n");
	pos += length;
	length = scnprintf(temp + pos, buffer_size - pos, "\taddr: 0x%llx 0x%llx\n",
		(unsigned long long)wl_info.sram_base_addr, (unsigned long long)wl_info.tbl_base_addr);
	pos += length;
	length = scnprintf(temp + pos, buffer_size - pos, "\ttype: %u %u %u\n",
		wl_info.total_type, wl_info.nr_cpu_type, wl_info.nr_dsu_type);
	pos += length;
	for (i = 0; i < wl_info.total_type; i++) {
		length = scnprintf(temp + pos, buffer_size - pos, "\t\t%dth mapping: %u %u\n",
			i+1, wl_info.cpu_to_dsu_cpu_type[i], wl_info.cpu_to_dsu_dsu_type[i]);
		pos += length;
	}
	length = scnprintf(temp + pos, buffer_size - pos, "\n\n");
	pos += length;

	length = scnprintf(temp + pos, buffer_size - pos, "cpuhvfs_info:\n");
	pos += length;
	length = scnprintf(temp + pos, buffer_size - pos, "%d\n", cpuhvfs_info.curve_adj_support);
	pos += length;
	length = scnprintf(temp + pos, buffer_size - pos,
		"addr: 0x%llx 0x%llx 0x%llx\n",
		(unsigned long long)cpuhvfs_info.usram_base_addr,
		(unsigned long long)cpuhvfs_info.csram_base_addr,
		(unsigned long long)cpuhvfs_info.curve_adj_base_addr);
	pos += length;

	length = scnprintf(buf, PAGE_SIZE, "%s", temp);

out:
	kfree(temp);
	return length;
}
static KOBJ_ATTR_RO(addr_info);

static void set_recv_thermal_irq_enable(int val)
{
	atomic_set(&irq_data_s.thermal_irq_enable, !!val);
}
HAL_SYSFS_READ(recv_thermal_irq_enable, 1, atomic_read(&irq_data_s.thermal_irq_enable));
HAL_SYSFS_WRITE(recv_thermal_irq_enable, 0, 1, set_recv_thermal_irq_enable);
static KOBJ_ATTR_RW(recv_thermal_irq_enable);

static int get_cpu_ceiling_freq_eas(unsigned int cpu)
{
#if IS_ENABLED(CONFIG_MTK_THERMAL_INTERFACE)
	if (platform_percore_thermal)
		return get_cpu_ceiling_freq_by_core(cpu);
	return get_cpu_ceiling_freq(topology_cluster_id(cpu));
#endif /* CONFIG_MTK_THERMAL_INTERFACE */

	return 0;
}

int hal_cpu_get_thermal_info(int type, unsigned int cpu, unsigned long mask,
	struct cpu_thermal_info *info)
{
	if (!info || cpu >= nr_cpu_ids)
		return -EINVAL;

	info->cpu = type == HW_INFO_CPU ? cpu : 0;
	if (mask & BIT(THERMAL_HEADROOM))
		info->headroom = get_thermal_headroom(cpu);
	if (mask & BIT(THERMAL_FREQUENCY))
		info->frequency = type == HW_INFO_CPU ?
				get_cpu_ceiling_freq_eas(cpu) : get_dsu_ceiling_freq();
	if (mask & BIT(THERMAL_TEMPERATURE))
		info->temp = (type == HW_INFO_CPU ? get_cpu_temp(cpu) : get_dsu_temp()) / 1000;

	return 0;
}
EXPORT_SYMBOL(hal_cpu_get_thermal_info);

static unsigned int hal_cpu_get_wl(unsigned int wl_idx)
{
	unsigned int wl = 0;
	unsigned int offset;

	if (wl_info.sram_base_addr) {
		wl = ioread32(wl_info.sram_base_addr);
		offset = wl_idx * 0x8;
		wl = (wl >> offset) & 0xff;
	}

	return wl;
}

int hal_cpu_get_wl_info(unsigned long mask, struct cpu_wl_info *info)
{
	if (!info)
		return -EINVAL;

	if (!wl_info.support)
		return 0;

	if (mask & BIT(WLC_NR_TOTAL_TYPE))
		info->nr_total_type = wl_info.total_type;
	if (mask & BIT(WLC_NR_CPU_TYPE))
		info->nr_cpu_type = wl_info.nr_cpu_type;
	if (mask & BIT(WLC_NR_DSU_TYPE))
		info->nr_dsu_type = wl_info.nr_dsu_type;
	if (mask & BIT(WLC_CPU_TO_DSU_TYPE) && info->cpu_to_dsu_type_idx < wl_info.total_type) {
		info->cpu_to_dsu_cpu_type = wl_info.cpu_to_dsu_cpu_type[info->cpu_to_dsu_type_idx];
		info->cpu_to_dsu_dsu_type = wl_info.cpu_to_dsu_dsu_type[info->cpu_to_dsu_type_idx];
	}
	if (mask & BIT(WLC_CURR_TYPE))
		info->cur_wl_type = hal_cpu_get_wl(0);

	return 0;
}
EXPORT_SYMBOL(hal_cpu_get_wl_info);

int (*hal_cpu_get_em_table_info_fp)(int hw_type, int cpu, unsigned long in_mask,
	unsigned long out_mask, void *info);
EXPORT_SYMBOL(hal_cpu_get_em_table_info_fp);
int (*hal_cpu_get_dsu_info_fp)(unsigned long mask, void *info);
EXPORT_SYMBOL(hal_cpu_get_dsu_info_fp);

#define MAX_CB_LIST_NUM 1
static hal_cpu_recv_thermal_irq hal_cpu_thermal_irq_cb_list[MAX_CB_LIST_NUM];
static DEFINE_MUTEX(hal_cpu_thermal_irq_cb_lock);

int register_hal_cpu_recv_thermal_irq_cb(hal_cpu_recv_thermal_irq cb)
{
	int i;

	mutex_lock(&hal_cpu_thermal_irq_cb_lock);
	for (i = 0; i < MAX_CB_LIST_NUM; i++) {
		if (hal_cpu_thermal_irq_cb_list[i] == NULL) {
			hal_cpu_thermal_irq_cb_list[i] = cb;
			break;
		}
	}
	mutex_unlock(&hal_cpu_thermal_irq_cb_lock);

	if (i >= MAX_CB_LIST_NUM || i < 0)
		i = -ENOMEM;

	hal_printk("[HAL] %s idx=%d cb=%ps\n", __func__, i, cb);

	return i;
}
EXPORT_SYMBOL(register_hal_cpu_recv_thermal_irq_cb);

void unregister_hal_cpu_recv_thermal_irq_cb(hal_cpu_recv_thermal_irq cb)
{
	int i;

	mutex_lock(&hal_cpu_thermal_irq_cb_lock);
	for (i = 0; i < MAX_CB_LIST_NUM; i++) {
		if (hal_cpu_thermal_irq_cb_list[i] == cb) {
			hal_cpu_thermal_irq_cb_list[i] = NULL;
			hal_printk("[HAL] %s idx=%d cb=%ps\n", __func__, i, cb);
			break;
		}
	}
	mutex_unlock(&hal_cpu_thermal_irq_cb_lock);
}
EXPORT_SYMBOL(unregister_hal_cpu_recv_thermal_irq_cb);

void hal_cpu_notify_recv_thermal_irq_cb(int irq_id, struct cpu_thermal_irq *info)
{
	int i;

	mutex_lock(&hal_cpu_thermal_irq_cb_lock);
	for (i = 0; i < MAX_CB_LIST_NUM; i++) {
		if (hal_cpu_thermal_irq_cb_list[i]) {
			hal_cpu_trace("[HAL] recv irq id=%d cb=%ps src_cpu=%d dst_cpu=%d",
				irq_id, hal_cpu_thermal_irq_cb_list[i], info->src_cpu, info->dst_cpu);
			hal_cpu_thermal_irq_cb_list[i](info);
		}
	}
	mutex_unlock(&hal_cpu_thermal_irq_cb_lock);
}

static inline bool is_recv_irq_enable(void)
{
	return atomic_read(&irq_data_s.thermal_irq_enable);
}

static int hal_cpu_recv_thermal_irq_threadfn(void *data)
{
	int *init = NULL;
	int ret;
	int i;
	int inactive_cnt;
	u32 ipi_dev_num = 0;
	struct mtk_ipi_device *mcupm_ipidev = NULL;
	struct cpu_thermal_irq rotate_cpu = {0};

#if IS_ENABLED(CONFIG_MTK_TINYSYS_MCUPM_SUPPORT)
	ipi_dev_num = get_mcupms_ipidev_number();
#endif /* CONFIG_MTK_TINYSYS_MCUPM_SUPPORT */
	init = kcalloc(ipi_dev_num, sizeof(int), GFP_KERNEL);
	if (!init)
		return -ENOMEM;

	atomic_set(&irq_data_s.thermal_irq_enable, DEFAULT_RECV_IRQ_ENABLE);
	do {
		if (!is_recv_irq_enable()) {
			msleep_interruptible(60 * MSEC_PER_SEC);
			continue;
		}

		inactive_cnt = 0;
		for (i = 0; i < ipi_dev_num; i++) {
#if IS_ENABLED(CONFIG_MTK_TINYSYS_MCUPM_SUPPORT)
			mcupm_ipidev = GET_MCUPM_IPIDEV(i);
#endif /* CONFIG_MTK_TINYSYS_MCUPM_SUPPORT */
			recv_thermal_irq_data[i] = -1;
			if (!mcupm_ipidev) {
				hal_printk("[HAL] %s %dth mcupm_ipidev NULL\n", __func__, i+1);
				inactive_cnt++;
				continue;
			}
			if (RECV_IRQ_INIT_GIVEUP(init[i])) {
				inactive_cnt++;
				continue;
			}

			if (!RECV_IRQ_INIT_DONE(init[i])) {
				ret = mtk_ipi_send_compl(mcupm_ipidev, CHAN_S10, IPI_SEND_WAIT,
					&irq_data_s, sizeof(struct hal_cpu_irq_data_s) / MCUPM_MBOX_SLOT_SIZE,
					2 * MSEC_PER_SEC);
				hal_printk("[HAL] %s %dth mtk_ipi_send_compl ret=%d\n", __func__, i+1, ret);
				if (ret != IPI_ACTION_DONE) {
					init[i] = max(init[i] - 1, -MAX_RECV_IRQ_RETRY_NUM);
					continue;
				}
				init[i] = 1;
			}

			ret = mtk_ipi_recv(mcupm_ipidev, CHAN_S10);

			rotate_cpu.src_cpu = recv_thermal_irq_data[i] & 0xFFFF;
			rotate_cpu.dst_cpu = (recv_thermal_irq_data[i] >> 16) & 0xFFFF;
			if (rotate_cpu.src_cpu >= 0 && rotate_cpu.src_cpu < MAX_NR_CPUS &&
				rotate_cpu.dst_cpu >= 0 && rotate_cpu.dst_cpu < MAX_NR_CPUS)
				hal_cpu_notify_recv_thermal_irq_cb(CHAN_S10, &rotate_cpu);
			else
				hal_cpu_trace("[HAL] recv irq data error cpu%d->cpu%d",
					rotate_cpu.src_cpu, rotate_cpu.dst_cpu);
		}

		if (inactive_cnt >= ipi_dev_num)
			break;
	} while (!kthread_should_stop());

	kfree(init);

	return 0;
}

static int hal_cpu_get_cluster_num(void)
{
	int cpu, cluster_id, cluster_num = 0;

	for_each_possible_cpu(cpu) {
		cluster_id = topology_cluster_id(cpu);
		if (cluster_num < cluster_id)
			cluster_num = cluster_id;
	}
	cluster_num++;

	return cluster_num;
}

static int init_wl_sram_addr(void)
{
	struct device_node *dev_node;
	struct platform_device *pdev_temp;
	struct resource *sram_res1, *sram_res2;

	dev_node = of_find_node_by_name(NULL, "wl-info");
	if (!dev_node) {
		hal_printk("failed to find wl-info node\n");
		return -ENODEV;
	}

	if (of_property_read_u32(dev_node, "wl-support", &wl_info.support)) {
		hal_printk("failed to read wl-support\n");
		return -EINVAL;
	}

	if (wl_info.support == 0)
		goto out;

	pdev_temp = of_find_device_by_node(dev_node);
	if (!pdev_temp) {
		hal_printk("failed to find wl-info pdev\n");
		return -ENODEV;
	}

	sram_res1 = platform_get_resource(pdev_temp, IORESOURCE_MEM, 0);
	if (!sram_res1) {
		hal_printk("failed to get wl-info resource 0\n");
		return -ENOENT;
	}
	wl_info.sram_base_addr = ioremap(sram_res1->start, resource_size(sram_res1));
	if (!wl_info.sram_base_addr) {
		hal_printk("failed to ioremap wl-info resource 0\n");
		return -ENXIO;
	}

	sram_res2 = platform_get_resource(pdev_temp, IORESOURCE_MEM, 1);
	if (!sram_res2) {
		hal_printk("failed to get wl-info resource 1\n");
		return -ENOENT;
	}
	wl_info.tbl_base_addr = ioremap(sram_res2->start, resource_size(sram_res2));
	if (!wl_info.tbl_base_addr) {
		hal_printk("failed to ioremap wl-info resource 1\n");
		return -ENXIO;
	}

out:
	hal_printk("wl support %d\n", wl_info.support);
	return 0;
}

static int init_cpu_wl_info(void)
{
	int i;
	u32 data;
	unsigned long offset = 0;

	if (wl_info.support == 0)
		return 0;

	data = readl_relaxed(wl_info.tbl_base_addr);
	wl_info.total_type = FIELD_GET(LUT_NR_TOTAL_TYPE, data);
	wl_info.nr_cpu_type = FIELD_GET(LUT_NR_CPU_TYPE, data);
	wl_info.nr_dsu_type = FIELD_GET(LUT_NR_DSU_TYPE, data);

	wl_info.cpu_to_dsu_cpu_type = kcalloc(wl_info.total_type, sizeof(unsigned int), GFP_KERNEL);
	wl_info.cpu_to_dsu_dsu_type = kcalloc(wl_info.total_type, sizeof(unsigned int), GFP_KERNEL);
	if (!wl_info.cpu_to_dsu_cpu_type || !wl_info.cpu_to_dsu_dsu_type)
		return -ENOMEM;

	offset += 0x4;
	for (i = 0; i < wl_info.total_type; i++) {
		wl_info.cpu_to_dsu_cpu_type[i] = ioread8(wl_info.tbl_base_addr + offset);
		offset += 0x1;
		wl_info.cpu_to_dsu_dsu_type[i] = ioread8(wl_info.tbl_base_addr + offset);
		offset += 0x1;
	}

	return 0;
}

static int init_cpuhvfs_sram_addr(void)
{
	struct device_node *dev_node;
	struct device_node *curve_adj_node;
	struct platform_device *pdev_temp;
	struct resource *usram_res, *csram_res;

	dev_node = of_find_node_by_name(NULL, "cpuhvfs");
	if (!dev_node) {
		hal_printk("failed to find cpuhvfs node\n");
		return -ENODEV;
	}

	pdev_temp = of_find_device_by_node(dev_node);
	if (!pdev_temp) {
		hal_printk("failed to find cpuhvfs pdev\n");
		return -ENODEV;
	}

	usram_res = platform_get_resource(pdev_temp, IORESOURCE_MEM, 0);
	if (!usram_res) {
		hal_printk("failed to get cpuhvfs resource 0\n");
		return -ENOENT;
	}
	cpuhvfs_info.usram_base_addr = ioremap(usram_res->start, resource_size(usram_res));
	if (!cpuhvfs_info.usram_base_addr) {
		hal_printk("failed to ioremap cpuhvfs resource 0\n");
		return -ENXIO;
	}

	csram_res = platform_get_resource(pdev_temp, IORESOURCE_MEM, 1);
	if (!csram_res) {
		hal_printk("failed to get cpuhvfs resource 1\n");
		return -ENOENT;
	}
	cpuhvfs_info.csram_base_addr = ioremap(csram_res->start, resource_size(csram_res));
	if (!cpuhvfs_info.csram_base_addr) {
		hal_printk("failed to ioremap cpuhvfs resource 1\n");
		return -ENXIO;
	}

	curve_adj_node = of_parse_phandle(dev_node, "curve-adj-base", 0);
	if (curve_adj_node) {
		cpuhvfs_info.curve_adj_base_addr = of_iomap(curve_adj_node, 0);
		if (!cpuhvfs_info.curve_adj_base_addr) {
			cpuhvfs_info.curve_adj_support = 0;
			return -ENXIO;
		}

		cpuhvfs_info.curve_adj_support = 1;
	} else
		cpuhvfs_info.curve_adj_support = 0;
	hal_printk("curve_adj_support=%d\n", cpuhvfs_info.curve_adj_support);

	return 0;
}

static int init_cpuqos_sram_addr(void)
{
	struct device_node *dev_node;
	struct platform_device *pdev_temp;
	struct resource *sram_res;

	dev_node = of_find_node_by_name(NULL, "cpuqos-v3");
	if (!dev_node) {
		hal_printk("failed to find cpuqos-v3 node\n");
		return -ENODEV;
	}

	pdev_temp = of_find_device_by_node(dev_node);
	if (!pdev_temp) {
		hal_printk("failed to find cpuqos-v3 pdev\n");
		return -ENODEV;
	}

	sram_res = platform_get_resource(pdev_temp, IORESOURCE_MEM, 0);
	if (!sram_res) {
		hal_printk("failed to get cpuqos-v3 resource 0\n");
		return -ENOENT;
	}
	cpuqos_info.l3ctl_base_addr = ioremap(sram_res->start, resource_size(sram_res));
	if (!cpuqos_info.l3ctl_base_addr) {
		hal_printk("failed to ioremap cpuqos-v3 resource 0\n");
		return -ENXIO;
	}

	return 0;
}

static int init_hal_platform_setting(void)
{
	u32 hal_setting = 0;
	struct device_node *dev_node;

	dev_node = of_find_node_by_name(NULL, "eas-info");
	if (!dev_node) {
		hal_printk("failed to find eas-info node\n");
		return -ENODEV;
	}

	if (of_property_read_u32(dev_node, "hal-setting", &hal_setting)) {
		hal_printk("failed to read hal-setting\n");
		return -EINVAL;
	}

	platform_percore_thermal = !!(hal_setting & BIT(PER_CORE_THERMAL));
	platform_recv_irq_enable = !!(hal_setting & BIT(RECV_IRQ));

	hal_printk("[HAL] hal_setting=0x%x platform_percore_thermal=%d platform_recv_irq_enable=%d\n",
		hal_setting, platform_percore_thermal, platform_recv_irq_enable);

	return 0;
}

static int init_recv_irq(int irq_id, int *ack_data, struct task_struct **tsk, int (*func)(void *data))
{
#if IS_ENABLED(CONFIG_MTK_TINYSYS_MCUPM_SUPPORT)
	int ret = 0;
	int i, j;
	u32 ipi_dev_num = 0;
	struct mtk_ipi_device *mcupm_ipidev = NULL;
	struct task_struct *p = NULL;

	if (!platform_recv_irq_enable)
		goto out;

	ipi_dev_num = get_mcupms_ipidev_number();
	for (i = 0; i < ipi_dev_num; i++) {
		mcupm_ipidev = GET_MCUPM_IPIDEV(i);
		if (!mcupm_ipidev) {
			ret = -ENOMEM;
			hal_printk("[HAL] %s GET_MCUPM_IPIDEV(%d) return NULL\n", __func__, i);
			goto ipi_err;
		}
		ret = mtk_ipi_register(mcupm_ipidev, irq_id, NULL, NULL, (void *)(&ack_data[i]));
		if (ret != IPI_ACTION_DONE) {
			hal_printk("[HAL] %s mtk_ipi_register %d return %d\n", __func__, i, ret);
			goto ipi_err;
		}
	}
	hal_printk("[HAL] %s mtk_ipi_register id=%d dev_num=%d done\n",
		__func__, irq_id, ipi_dev_num);
	if (!ipi_dev_num)
		goto out;

	p = kthread_run(func, NULL, "hal_recv_irq");
	if (IS_ERR(p)) {
		ret = PTR_ERR(p);
		hal_printk("[HAL] %s kthread create fail due to %d\n", __func__, ret);
		goto out;
	}
	*tsk = p;
	hal_printk("[HAL] %s hal_recv_irq kthread create done ...\n", __func__);

out:
	return ret;

ipi_err:
	for (j = i - 1; j >= 0; j--) {
		mcupm_ipidev = GET_MCUPM_IPIDEV(j);
		if (mcupm_ipidev)
			mtk_ipi_unregister(mcupm_ipidev, irq_id);
	}
	return 0;

#else /* CONFIG_MTK_TINYSYS_MCUPM_SUPPORT */
	return 0;
#endif /* CONFIG_MTK_TINYSYS_MCUPM_SUPPORT */
}

static void remove_recv_irq(int irq_id, struct task_struct **tsk)
{
#if IS_ENABLED(CONFIG_MTK_TINYSYS_MCUPM_SUPPORT)
	int i;
	u32 ipi_dev_num = 0;
	struct mtk_ipi_device *mcupm_ipidev = NULL;

	ipi_dev_num = get_mcupms_ipidev_number();
	for (i = 0; i < ipi_dev_num; i++) {
		mcupm_ipidev = GET_MCUPM_IPIDEV(i);
		if (mcupm_ipidev)
			mtk_ipi_unregister(mcupm_ipidev, irq_id);
	}

	if (*tsk) {
		kthread_stop(*tsk);
		*tsk = NULL;
	}
#endif /* CONFIG_MTK_TINYSYS_MCUPM_SUPPORT */
}

int (*hal_cpu_init_fp)(void *data);
EXPORT_SYMBOL(hal_cpu_init_fp);
static int hal_cpu_init_fn(void *data)
{
	bool inited = false;
	int ret = 0;
	int cnt = 0;

	do {
		msleep_interruptible(MSEC_PER_SEC);
		if (++cnt >= MAX_INIT_DURATION_SEC)
			break;

		if (hal_cpu_init_fp) {
			int i;

			ext_data.cpu_num = MAX_NR_CPUS;
			ext_data.cluster_num = hal_cpu_get_cluster_num();
			ext_data.nr_type[WL_CPU_TYPE] = wl_info.nr_cpu_type;
			ext_data.nr_type[WL_DSU_TYPE] = wl_info.nr_dsu_type;
			ext_data.addr[USRAM_ADDR] = cpuhvfs_info.usram_base_addr;
			ext_data.addr[CSRAM_ADDR] = cpuhvfs_info.csram_base_addr;
			ext_data.addr[CURVE_ADJ_ADDR] = cpuhvfs_info.curve_adj_base_addr;
			ext_data.addr[WL_TBL_ADDR] = wl_info.tbl_base_addr;
			ext_data.addr[DSU_CTRL_ADDR] = cpuqos_info.l3ctl_base_addr;
			for (i = 0; i < MAX_NR_CPUS; i++)
				ext_data.cpu2cluster_id[i] = topology_cluster_id(i);

			ret = hal_cpu_init_fp(&ext_data);
			if (ret)
				hal_printk("[HAL] hal_cpu_init_fp return %d\n", ret);

			inited = true;
			hal_printk("[HAL] %ds init done\n", cnt);
		}
	} while (!inited);

	return 0;
}

static inline int hal_cpu_dts_init(int (*func)(void), bool stop, int line)
{
	int ret = 0;

	ret = func();
	if (ret) {
		hal_printk("[HAL] %ps %d err=%d\n", func, line, ret);
		if (!stop)
			ret = 0;
	}

	return ret;
}

int __init hal_cpu_init(void)
{
	int ret = 0;

	if (!hal_sysfs_create_dir(NULL, "hal_cpu", &hal_cpu_kobj)) {
		hal_sysfs_create_file(hal_cpu_kobj, &kobj_attr_addr_info);
		hal_sysfs_create_file(hal_cpu_kobj, &kobj_attr_recv_thermal_irq_enable);
	}

	if (hal_cpu_dts_init(init_wl_sram_addr, false, __LINE__) ||
		hal_cpu_dts_init(init_cpu_wl_info, true, __LINE__) ||
		hal_cpu_dts_init(init_cpuhvfs_sram_addr, false, __LINE__) ||
		hal_cpu_dts_init(init_cpuqos_sram_addr, false, __LINE__) ||
		hal_cpu_dts_init(init_hal_platform_setting, false, __LINE__))
		return -EINVAL;

	ret = init_recv_irq(CHAN_S10, recv_thermal_irq_data, &recv_thermal_irq_tsk,
		hal_cpu_recv_thermal_irq_threadfn);
	if (ret) {
		hal_printk("%s %d fail\n", __func__, __LINE__);
		goto out;
	}

	/* This section must be the last step in this module init flow */
	init_tsk = kthread_run(hal_cpu_init_fn, NULL, "hal_cpu_init");
	if (IS_ERR(init_tsk)) {
		ret = PTR_ERR(init_tsk);
		hal_printk("[HAL] %s init_tsk create fail due to %d\n", __func__, ret);
	}

out:
	return ret;
}

void __exit hal_cpu_exit(void)
{
	kfree(wl_info.cpu_to_dsu_cpu_type);
	kfree(wl_info.cpu_to_dsu_dsu_type);
	iounmap(wl_info.sram_base_addr);
	iounmap(wl_info.tbl_base_addr);

	iounmap(cpuhvfs_info.usram_base_addr);
	iounmap(cpuhvfs_info.csram_base_addr);

	hal_sysfs_remove_file(hal_cpu_kobj, &kobj_attr_recv_thermal_irq_enable);
	hal_sysfs_remove_file(hal_cpu_kobj, &kobj_attr_addr_info);
	hal_sysfs_remove_dir(&hal_cpu_kobj);

	remove_recv_irq(CHAN_S10, &recv_thermal_irq_tsk);
}
