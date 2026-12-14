/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef _EMI_QOS_SETTING_H
#define _EMI_QOS_SETTING_H

#include <linux/ioctl.h>

/*
 * EMI QoS Setting IOCTL commands
 * Pass 0 for default values, 1 for suggested values
 */

/* IOCTL command definitions - using 'e' as magic number for EMI */
#define EMI_IOC_MAGIC  'e'

/* Set QoS settings */
#define EMI_IOC_SET_GPU_BW_LIMITER      _IOW(EMI_IOC_MAGIC, 1, unsigned int)
#define EMI_IOC_SET_CPU_EXPIRE          _IOW(EMI_IOC_MAGIC, 2, unsigned int)
#define EMI_IOC_SET_CPU_DYNAMIC_ULTRA   _IOW(EMI_IOC_MAGIC, 3, unsigned int)
#define EMI_IOC_SET_RSV_BUF             _IOW(EMI_IOC_MAGIC, 4, unsigned int)

#endif /* _EMI_QOS_SETTING_H */
