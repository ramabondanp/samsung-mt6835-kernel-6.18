// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#include <linux/interconnect.h>
#include <linux/io.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/notifier.h>
#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/platform_device.h>
#include <linux/hrtimer.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/thermal.h>
#include <linux/sysfs.h>
#include <linux/types.h>
#include <linux/errno.h>
#include <linux/mutex.h>
#include "dvfsrc-exp.h"
#include "thermal_interface.h"

/*==================================================
 * Global Variables
 *==================================================
 */

static void __iomem *thermal_sram_addr;
static void __iomem *thermal_cputcm_addr;

struct icc_path *icc_thermal;

static struct timer_list thrmal_hint_timer;
static struct workqueue_struct *thrmal_hint_wq;
struct work_struct thermal_hint_work;

static DEFINE_MUTEX(thermal_hint_lock);

static BLOCKING_NOTIFIER_HEAD(thermal_hint_notifier_list);

struct therm_hint_info {
	unsigned int thermal_hint;
	unsigned int init_done;
};

struct therm_hint_info hint_data;

static struct TzInfo *vcore_sensor;
static int vcore_sensor_cnt;

void (*cm_thermal_hint)(int) = NULL;

#define MAX_EXT_THERMAL_HINT_CALLBACKS 16

struct ext_thermal_hint_node {
	const char *module_name;
	ThermalHintFuncPtr callback;
	int registered;
};

static struct ext_thermal_hint_node ext_thermal_hint_list[MAX_EXT_THERMAL_HINT_CALLBACKS];
static DEFINE_MUTEX(ext_thermal_hint_lock);

#define TASK_INIT_DURATION       2000
#define HINT_DURATION_LONG       3000
#define HINT_DURATION_SHORT       500
#define DEFAULT_HINT_SOC_TEMP  100000
#define KERNEL_HINT_EN_C_FREQ  650000
#define KERNEL_HINT_DIS_C_FREQ 800000
#define SOC_TEMP_TOLARANCE       3000
#define KERNEL_HINT_CNT             2

/*==================================================
 * Global functions
 *==================================================
 */
int mtk_thermal_hint_notify_register(const char *source, struct notifier_block *nb)
{
	if (!source)
		return -EINVAL;

	return blocking_notifier_chain_register(&thermal_hint_notifier_list, nb);
}
EXPORT_SYMBOL_GPL(mtk_thermal_hint_notify_register);

int mtk_thermal_hint_notify_unregister(const char *source, struct notifier_block *nb)
{
	return blocking_notifier_chain_unregister(&thermal_hint_notifier_list, nb);
}
EXPORT_SYMBOL_GPL(mtk_thermal_hint_notify_unregister);

void cm_thermal_hint_register(ThermalHintFuncPtr func)
{
	cm_thermal_hint = func;
}
EXPORT_SYMBOL(cm_thermal_hint_register);

void cm_thermal_hint_unregister(void)
{
	cm_thermal_hint = NULL;
}
EXPORT_SYMBOL(cm_thermal_hint_unregister);

int ext_thermal_hint_register(const char *module_name, ThermalHintFuncPtr func)
{
	int i, ret = -ENOMEM;

	if (!module_name || !func)
		return -EINVAL;

	mutex_lock(&ext_thermal_hint_lock);

	for (i = 0; i < MAX_EXT_THERMAL_HINT_CALLBACKS; i++) {
		if (ext_thermal_hint_list[i].registered &&
		    ext_thermal_hint_list[i].module_name &&
		    strcmp(ext_thermal_hint_list[i].module_name, module_name) == 0) {
			pr_info("%s: Module '%s' already registered\n", __func__, module_name);
			ret = -EEXIST;
			goto out;
		}
	}

	/* Find an empty slot */
	for (i = 0; i < MAX_EXT_THERMAL_HINT_CALLBACKS; i++) {
		if (!ext_thermal_hint_list[i].registered) {
			ext_thermal_hint_list[i].module_name = module_name;
			ext_thermal_hint_list[i].callback = func;
			ext_thermal_hint_list[i].registered = 1;
			ret = 0;
			break;
		}
	}

	if (ret == -ENOMEM)
		pr_info("%s: No available slots for module '%s'\n", __func__, module_name);

out:
	mutex_unlock(&ext_thermal_hint_lock);
	return ret;
}
EXPORT_SYMBOL(ext_thermal_hint_register);

int ext_thermal_hint_unregister(const char *module_name)
{
	int i, ret = -EINVAL;

	if (!module_name)
		return -EINVAL;

	mutex_lock(&ext_thermal_hint_lock);

	for (i = 0; i < MAX_EXT_THERMAL_HINT_CALLBACKS; i++) {
		if (ext_thermal_hint_list[i].registered &&
		    ext_thermal_hint_list[i].module_name &&
		    strcmp(ext_thermal_hint_list[i].module_name, module_name) == 0) {
			ext_thermal_hint_list[i].module_name = NULL;
			ext_thermal_hint_list[i].callback = NULL;
			ext_thermal_hint_list[i].registered = 0;
			ret = 0;
			break;
		}
	}

	if (ret == -EINVAL)
		pr_warn("%s: Module '%s' not found\n", __func__, module_name);

	mutex_unlock(&ext_thermal_hint_lock);
	return ret;
}
EXPORT_SYMBOL(ext_thermal_hint_unregister);

int get_thermal_hint(int *hint)
{
	mutex_lock(&thermal_hint_lock);
	*hint = hint_data.thermal_hint;
	mutex_unlock(&thermal_hint_lock);

	return 0;
}
EXPORT_SYMBOL(get_thermal_hint);

/*==================================================
 * Local functions
 *==================================================
 */

static void thermal_hint_callback(unsigned long val)
{
	blocking_notifier_call_chain(&thermal_hint_notifier_list, val, NULL);
}

static int therm_hint_read_csram_s32(int offset)
{
	void __iomem *addr = thermal_sram_addr + offset;

	return (!(thermal_sram_addr) ? -1 : sign_extend32(readl(addr), 31));
}

static int therm_hint_read_csram(int offset)
{
	void __iomem *addr = thermal_sram_addr + offset;

	return (!(thermal_sram_addr) ? -1 : readl(addr));
}


static int therm_hint_read_cputcm_s32(int offset)
{
	void __iomem *addr_cputcm = thermal_cputcm_addr + offset;

	return (!(thermal_cputcm_addr) ? -1 : sign_extend32(readl(addr_cputcm), 31));
}

static int therm_hint_read_cputcm(int offset)
{
	void __iomem *addr_cputcm = thermal_cputcm_addr + offset;

	return (!(thermal_cputcm_addr) ? -1 : readl(addr_cputcm));
}

/*==================================================
 * platform data and platform driver callbacks
 *==================================================
 */

void thermal_hint_notify(unsigned int source, unsigned int enable)
{
	static int a_cmd, cm_cmd, icc_cmd, dvfs_cmd;
	int hint, i;

	if (!hint_data.init_done) {
		pr_info("%s: thermal hint not init_done, return\n", __func__);
		return;
	}

	mutex_lock(&thermal_hint_lock);
	hint = hint_data.thermal_hint;
	if (enable)
		hint |= 0x1 << source;
	else
		hint &= ~(0x1 << source);

	hint_data.thermal_hint = hint;

	if (cm_cmd != hint) {
		if (cm_thermal_hint) {
			cm_thermal_hint(hint);
			pr_info("%s: cm %d\n", __func__, hint);
		}

		mutex_lock(&ext_thermal_hint_lock);
		for (i = 0; i < MAX_EXT_THERMAL_HINT_CALLBACKS; i++) {
			if (ext_thermal_hint_list[i].registered &&
			    ext_thermal_hint_list[i].callback) {
				ext_thermal_hint_list[i].callback(hint);
				pr_info("%s: ext_th[%d](%s) %d\n", __func__, i,
					ext_thermal_hint_list[i].module_name ?
					ext_thermal_hint_list[i].module_name : "unknown", hint);
			}
		}
		mutex_unlock(&ext_thermal_hint_lock);

		cm_cmd = hint;
	}

	if (hint != 0)
		hint = 1;

	if (hint != a_cmd) {
		thermal_hint_callback(hint);
		a_cmd = hint;
		pr_info("%s: thcb %d\n", __func__, a_cmd);
	}

	if ((icc_thermal) && icc_cmd != hint) {
		if (hint)
			icc_set_bw(icc_thermal, 0, 0xFFFFFFFF);
		else
			icc_set_bw(icc_thermal, 0, 0x0);

		icc_cmd = hint;
		pr_info("%s: icc %d\n", __func__, icc_cmd);
	}

	if (source == 1 && hint != dvfs_cmd) {
		mtk_dvfsrc_thernal_notify(hint);
		dvfs_cmd = hint;
		pr_info("%s: dvfsrc(powerhal) %d\n", __func__, dvfs_cmd);
	}
	mutex_unlock(&thermal_hint_lock);
}
EXPORT_SYMBOL_GPL(thermal_hint_notify);

static void __used kernel_thermal_hint(unsigned int *next_polling_duration)
{
	int max_temp, hint_temp, val1, i, print = 0;
	int ret, temp, max_vcore_temp = THERMAL_TEMP_INVALID, catm_cpu_ttj;
	int max_val = 0, min_val = 0, cl[3], cc[3];
	static int th_rasing_cnt, th_falling_cnt, thermal_hint;
	struct thermal_zone_device *tz;

	*next_polling_duration = HINT_DURATION_LONG;
	max_temp = THERMAL_TEMP_INVALID;

	for (i = 0; i < 8; i++) {
		if (thermal_cputcm_addr)
			val1 = therm_hint_read_cputcm_s32(CPU_TEMP_TCM_OFFSET + 4 * i);
		else
			val1 = therm_hint_read_csram_s32(CPU_TEMP_OFFSET + 4 * i);

		if (val1 < 0 || val1 > 150000)
			continue;

		if (max_temp == THERMAL_TEMP_INVALID)
			max_temp = val1;

		if (val1 > max_temp)
			max_temp = val1;
	}

	if (max_temp == THERMAL_TEMP_INVALID)
		return;

	for (i = 0; i < 3; i++) {
		if (thermal_cputcm_addr) {
			cl[i] = therm_hint_read_cputcm(CPU_LIMIT_FREQ_TCM_OFFSET + 4 * i);
			cc[i] = therm_hint_read_cputcm(CPU_CUR_FREQ_TCM_OFFSET + 4 * i);
		} else {
			cl[i] = therm_hint_read_csram(CPU_LIMIT_FREQ_OFFSET + 4 * i);
			cc[i] = therm_hint_read_csram(CPU_CUR_FREQ_OFFSET + 4 * i);
		}

		if (cl[i] < 1 || cc[i] < 1 || cl[i] > 5000000 || cc[i] > 5000000)
			continue;

		if (max_val == 0)
			max_val = cl[i];
		if (min_val == 0)
			min_val = cl[i];

		if (cl[i] > max_val)
			max_val = cl[i];
		if (cl[i] < min_val)
			min_val = cl[i];
	}

	for (i = 0; i < vcore_sensor_cnt; i++) {
		tz = thermal_zone_get_zone_by_name(vcore_sensor[i].name);
		if(IS_ERR_OR_NULL(tz)) {
			pr_info("%s: get %s thermal zone error\n", __func__, vcore_sensor[i].name);
			continue;
		}

		ret = thermal_zone_get_temp(tz, &temp);
		if(ret) {
			pr_info("%s: get %s temp error, ret %d\n", __func__, vcore_sensor[i].name, ret);
			continue;
		}

		if (temp > max_vcore_temp)
			max_vcore_temp = temp;
	}

	if (thermal_cputcm_addr)
		catm_cpu_ttj = therm_hint_read_cputcm_s32(TTJ_TCM_OFFSET);
	else
		catm_cpu_ttj = therm_hint_read_csram(TTJ_OFFSET);

	if (catm_cpu_ttj <= 300000 && catm_cpu_ttj > DEFAULT_HINT_SOC_TEMP)
		hint_temp = catm_cpu_ttj;
	else
		hint_temp = DEFAULT_HINT_SOC_TEMP;

	if (!thermal_hint) {
		if ((max_temp > hint_temp + SOC_TEMP_TOLARANCE && max_val < KERNEL_HINT_EN_C_FREQ && max_val != 0)
			|| (max_vcore_temp > hint_temp + SOC_TEMP_TOLARANCE) ) {
			print = 1;
			th_rasing_cnt ++;
			if (th_rasing_cnt >= KERNEL_HINT_CNT) {
				thermal_hint = 1;
				th_rasing_cnt = 0;
				thermal_hint_notify(1, 1);
			}
		} else if (th_rasing_cnt) {
			print = 1;
			th_rasing_cnt = 0;
		}
	} else {
		if (((max_temp < hint_temp - SOC_TEMP_TOLARANCE && min_val >= KERNEL_HINT_DIS_C_FREQ) ||
			(max_temp < hint_temp - SOC_TEMP_TOLARANCE * 2)) &&
			(max_vcore_temp < hint_temp - SOC_TEMP_TOLARANCE * 2)) {
			th_falling_cnt ++;
			if (th_falling_cnt >= KERNEL_HINT_CNT) {
				print = 1;
				thermal_hint = 0;
				th_falling_cnt = 0;
				thermal_hint_notify(1, 0);
			}
		} else
			th_falling_cnt = 0;

		if (thermal_hint)
			thermal_hint_notify(1, 1);
	}

	if ((max_temp > hint_temp) || (max_vcore_temp > hint_temp) || thermal_hint)
		print = 1;

	if ((max_temp > (hint_temp - SOC_TEMP_TOLARANCE)) || (max_vcore_temp > hint_temp) || thermal_hint)
		*next_polling_duration = HINT_DURATION_SHORT;

	if (print)
		pr_info("[T(C/V/h)=%d/%d/%d][(CL)(CC)(Mm)=(%d/%d/%d)(%d/%d/%d)(%d/%d)][kTH=%d r/f=%d/%d][d:%d]\n",
			max_temp, max_vcore_temp, hint_temp, cl[0]/1000, cl[1]/1000, cl[2]/1000,
			cc[0]/1000, cc[1]/1000, cc[2]/1000, max_val/1000, min_val/1000,
			thermal_hint, th_rasing_cnt, th_falling_cnt, *next_polling_duration);
}

static void __used thermal_hint_task(struct work_struct *work)
{
	static int hint_remain = TASK_INIT_DURATION, next_duration = TASK_INIT_DURATION;

	hint_remain = hint_remain - next_duration;

	if (hint_remain <= 0)
		kernel_thermal_hint(&hint_remain);

	next_duration = hint_remain;
	mod_timer(&thrmal_hint_timer, jiffies + msecs_to_jiffies(next_duration));
}

static void thermal_hint_task_handler(struct timer_list *t)
{
	int ret = 0;

	ret = queue_work(thrmal_hint_wq, &thermal_hint_work);
	if (!ret)
		pr_notice("Error: %s (%d)\n", __func__, ret);
}

static int thermal_hint_parse_vcore_sensors(struct platform_device *pdev)
{
	const char *sensor_name;
	int i, ret;

	vcore_sensor_cnt = of_property_count_strings(pdev->dev.of_node, "vcore-sensor-names");
	if (vcore_sensor_cnt <= 0) {
		pr_info("%s: No vcore sensor names found\n", __func__);
		return -ENOMEM;
	}

	vcore_sensor = devm_kcalloc(&pdev->dev, vcore_sensor_cnt,
					sizeof(struct TzInfo), GFP_KERNEL);
	if (!vcore_sensor)
		return -ENOMEM;

	for (i = 0; i < vcore_sensor_cnt; i++) {
		ret = of_property_read_string_index(pdev->dev.of_node,
								"vcore-sensor-names", i,
								&sensor_name);
		if (ret) {
			pr_info("%s: Failed to read vcore sensor name %d\n", __func__, i);
			vcore_sensor_cnt = i;
			break;
		}
		vcore_sensor[i].name = sensor_name;
		vcore_sensor[i].tz = NULL;
		vcore_sensor[i].temp = -274000;
	}
	pr_info("%s: Loaded %d vcore sensors from DT\n", __func__, vcore_sensor_cnt);

	return 0;
}

static int thermal_hint_probe(struct platform_device *pdev)
{
	struct device_node *node = NULL;
	u64 reg_data[4];

	node = of_find_compatible_node(NULL, NULL, "mediatek,therm_intf");
	if (!node) {
		pr_info("%s: get therm_intf from dts fail\n", __func__);
		return -ENODEV;
	}

	if (!of_property_read_u64_array(node, "reg", reg_data, 4)) {
		pr_info("%s: get from therm_intf dts: reg=0x%llx 0x%llx 0x%llx 0x%llx\n", __func__,
			reg_data[0], reg_data[1], reg_data[2], reg_data[3]);
	} else {
		pr_info("%s: get therm_intf dts reg val fail\n", __func__);
		return -ENODEV;
	}

	thermal_sram_addr = ioremap(reg_data[0], reg_data[1]);
	thermal_cputcm_addr = ioremap(reg_data[2], reg_data[3]);
	if (!thermal_sram_addr) {
		pr_info("%s: Fail to get thermal sram addr: sram=%p\n", __func__, thermal_sram_addr);
		return -ENOMEM;
	}
	if (!thermal_sram_addr)
		pr_info("%s: Fail to get thermal cputcm addr: cputcm=%p\n", __func__, thermal_cputcm_addr);

	/* Parse vcore sensor names from device tree */
	if (thermal_hint_parse_vcore_sensors(pdev)) {
		pr_info("%s: Failed to parse vcore sensors\n", __func__);
		return -ENOMEM;
	}

	thrmal_hint_wq = create_singlethread_workqueue("thermal_hint_task");
	if (!thrmal_hint_wq) {
		pr_info("Failed to create workqueue\n");
		return -ENOMEM;
	}

	icc_thermal = devm_of_icc_get(&pdev->dev, "icc-thermal");
	if (IS_ERR(icc_thermal)) {
		pr_info("%s: Failed to get icc-thermal\n", __func__);
		icc_thermal = NULL;
	}

	INIT_WORK(&thermal_hint_work, thermal_hint_task);
	timer_setup(&thrmal_hint_timer, thermal_hint_task_handler, 0);
	mod_timer(&thrmal_hint_timer, jiffies + msecs_to_jiffies(TASK_INIT_DURATION));

	hint_data.init_done = true;

	return 0;
}

static void thermal_hint_remove(struct platform_device *pdev)
{
	hint_data.init_done = false;
	timer_delete_sync(&thrmal_hint_timer);
	if (thrmal_hint_wq){
		flush_workqueue(thrmal_hint_wq);
		destroy_workqueue(thrmal_hint_wq);
	}

	if (icc_thermal)
		icc_set_bw(icc_thermal, 0, 0x0);

	vcore_sensor = NULL;
	vcore_sensor_cnt = 0;
}

static const struct of_device_id thermal_hint_of_match[] = {
	{ .compatible = "mediatek,thermal-hint", },
	{},
};
MODULE_DEVICE_TABLE(of, thermal_hint_of_match);

static struct platform_driver thermal_hint_driver = {
	.probe = thermal_hint_probe,
	.remove = thermal_hint_remove,
	.driver = {
		.name = "mtk-thermal-hint",
		.of_match_table = thermal_hint_of_match,
	},
};
module_platform_driver(thermal_hint_driver);

MODULE_AUTHOR("Samuel Hsieh <samuel.hsieh@mediatek.com>");
MODULE_DESCRIPTION("Mediatek thermal hint notify");
MODULE_LICENSE("GPL v2");
