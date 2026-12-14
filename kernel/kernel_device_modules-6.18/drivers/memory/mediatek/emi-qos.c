// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 * Copyright (c) 2025 Daniel Chang <yu-shuo.chang@mediatek.com>
 */

#include <linux/device.h>
#include <linux/fs.h>
#include <linux/arm-smccc.h>
#include <linux/soc/mediatek/mtk_sip_svc.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/miscdevice.h>
#include <linux/uaccess.h>
#include <soc/mediatek/emi.h>
#include <soc/mediatek/emi_qos.h>

/*
 * QoS Setting IOCTL handlers
 * These functions set EMI QoS registers to default or suggested values
 */

/* Helper function for GPU BW Limiter */
static void emi_ioctl_gpu_bw_limiter(unsigned int val)
{
	struct arm_smccc_res smc_res;

	pr_info("%s: setting GPU BW Limiter to %u\n",
		__func__, val);

	/* SMC call: TF-A automatically applies to all EMI banks
	 * a0: MTK_SIP_EMIMPU_CONTROL
	 * a1: MTK_EMI_GPU_BW_LIMITER (operation type)
	 * a2: val (by user)
	 */
	arm_smccc_smc(MTK_SIP_EMIMPU_CONTROL,
		      MTK_EMI_GPU_BW_LIMITER,
		      val,
		      0, 0, 0, 0, 0,
		      &smc_res);
}

/* Helper function for CPU Expire */
static void emi_ioctl_cpu_expire(unsigned int val)
{
	struct arm_smccc_res smc_res;

	pr_info("%s: setting CPU Expire to %s\n",
		__func__, val == 1? "default" : "suggested");

	/* SMC call: TF-A automatically applies to all CHN_EMI banks
	 * a0: MTK_SIP_EMIMPU_CONTROL
	 * a1: MTK_EMI_CPU_EXPIRE (operation type)
	 * a2: val (by user)
	 */
	arm_smccc_smc(MTK_SIP_EMIMPU_CONTROL,
		      MTK_EMI_CPU_EXPIRE,
		      val,
		      0, 0, 0, 0, 0,
		      &smc_res);
}

/* Helper function for CPU Dynamic Ultra */
static void emi_ioctl_cpu_dynamic_ultra(unsigned int val)
{
	struct arm_smccc_res smc_res;

	pr_info("%s: setting CPU Dynamic Ultra to %s\n",
		__func__, val ? "suggested" : "default");

	/* SMC call: TF-A automatically applies to all CHN_EMI and EMI 2nd
	 * Sets: chn_emi + 0x210[5:1] and [11:6]
	 *       chn_emi + 0x20C[2:1] and [8:3]
	 *       cen_emi_2nd + 0xB0C and 0xB14[25:16]
	 * a0: MTK_SIP_EMIMPU_CONTROL
	 * a1: MTK_EMI_CPU_DYNAMIC_ULTRA (operation type)
	 * a2: val (0=default values, 1=suggested values)
	 */
	arm_smccc_smc(MTK_SIP_EMIMPU_CONTROL,
		      MTK_EMI_CPU_DYNAMIC_ULTRA,
		      val,
		      0, 0, 0, 0, 0,
		      &smc_res);
}

/* Helper function for RSV BUF */
static void emi_ioctl_rsv_buf(unsigned int val)
{
	struct arm_smccc_res smc_res;

	pr_info("%s: setting RSV BUF to %s\n",
		__func__, val ? "suggested" : "default");

	/* SMC call: TF-A automatically applies to all EMI banks
	 * Sets: cen_emi + 0x078, 0xDF0, 0x7F0, 0x814
	 * Default values are read and saved on first call in TF-A
	 * a0: MTK_SIP_EMIMPU_CONTROL
	 * a1: MTK_EMI_RSV_BUF (operation type)
	 * a2: val (0=saved default values, 1=suggested values)
	 */
	arm_smccc_smc(MTK_SIP_EMIMPU_CONTROL,
		      MTK_EMI_RSV_BUF,
		      val,
		      0, 0, 0, 0, 0,
		      &smc_res);
}

/* Main IOCTL handler */
static long emi_qos_setting_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
	unsigned int val;

	/* Get parameter from user: val=0 for default, val=1 for suggested */
	if (copy_from_user(&val, (void __user *)arg, sizeof(val)))
		return -EFAULT;

	if ((cmd != EMI_IOC_SET_GPU_BW_LIMITER) && (cmd != EMI_IOC_SET_CPU_EXPIRE)) {
		/* Validate parameter: must be 0 or 1 */
		if (val > 1) {
			pr_err("%s: invalid parameter %u (must be 0 or 1)\n", __func__, val);
			return -EINVAL;
		}
	}

	switch (cmd) {
	case EMI_IOC_SET_GPU_BW_LIMITER:
		emi_ioctl_gpu_bw_limiter(val);
		break;
	case EMI_IOC_SET_CPU_EXPIRE:
		emi_ioctl_cpu_expire(val);
		break;
	case EMI_IOC_SET_CPU_DYNAMIC_ULTRA:
		emi_ioctl_cpu_dynamic_ultra(val);
		break;
	case EMI_IOC_SET_RSV_BUF:
		emi_ioctl_rsv_buf(val);
		break;
	default:
		pr_err("%s: Unknown ioctl command 0x%x\n", __func__, cmd);
		return -ENOTTY;
	}

	return 0;
}

/* File operations for character device */
static const struct file_operations emi_qos_setting_fops = {
	.owner = THIS_MODULE,
	.unlocked_ioctl = emi_qos_setting_ioctl,
	.compat_ioctl = emi_qos_setting_ioctl,
};

/* Misc device structure */
static struct miscdevice emi_qos_setting_dev = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = "emi_qos_setting",
	.fops = &emi_qos_setting_fops,
};

static int __init emi_qos_setting_init(void)
{
	int ret;

	ret = misc_register(&emi_qos_setting_dev);
	if (ret) {
		pr_err("emi qos setting: failed to register misc device: %d\n", ret);
		return ret;
	}

	pr_info("emi qos setting loaded\n");
	return 0;
}

static void __exit emi_qos_setting_exit(void)
{
	misc_deregister(&emi_qos_setting_dev);
	pr_info("emi qos setting unloaded\n");
}

module_init(emi_qos_setting_init);
module_exit(emi_qos_setting_exit);

MODULE_DESCRIPTION("MediaTek EMI QoS Setting Driver");
MODULE_LICENSE("GPL");
