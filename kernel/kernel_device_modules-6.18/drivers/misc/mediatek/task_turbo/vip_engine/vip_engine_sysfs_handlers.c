// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/string.h>
#include "vip_engine/vip_engine_main.h"
#include "vip_engine_sysfs.h"

/* Command handlers implementation */

/*
 * handle_set_tgd - Set tgd to vip for debug
 * @cmd: the command string containing the tgd value
 *
 * Return: 0 on success, negative error code on failure
 */
int handle_set_tgd(const char *cmd)
{
	int tgd;

	if (kstrtoint(cmd, 0, &tgd))
		return -EINVAL;

	return set_tgd_func(tgd);
}

/*
 * handle_unset_tgd - Unset tgd to vip for debug
 * @cmd: the command string containing the tgd value
 *
 * Return: 0 on success, negative error code on failure
 */
int handle_unset_tgd(const char *cmd)
{
	int tgd;

	if (kstrtoint(cmd, 0, &tgd))
		return -EINVAL;

	return unset_tgd_func(tgd);
}

/*
 * handle_set_vctd - Set vctd parameters
 * @cmd: the command string containing pid, vip_prio and optional throttle_time
 *       and module_id
 *
 * Only three conversions are required, so module_id must be initialised or the
 * three-argument form passes an uninitialised value to set_vctd_func().
 *
 * Return: 0 on success, negative error code on failure
 */
int handle_set_vctd(const char *cmd)
{
	int pid, vip_prio, module_id = VIPE_DEBUG_NODE;
	unsigned int throttle_time = 0;

	// Parse pid, vip_prio, throttle_time, module_id
	if (sscanf(cmd, "%9d %9d %9u %9d", &pid, &vip_prio, &throttle_time, &module_id) < 3)
		return -EINVAL;

	return set_vctd_func(pid, vip_prio, throttle_time, module_id);
}

/*
 * handle_unset_vctd - Unset vctd parameters
 * @cmd: the command string containing pid and vip_prio
 *
 * Return: 0 on success, negative error code on failure
 */
int handle_unset_vctd(const char *cmd)
{
	int pid, vip_prio, module_id;

	// Parse pid, vip_prio, module_id
	if (sscanf(cmd, "%9d %3d %9d", &pid, &vip_prio, &module_id) != 3)
		return -EINVAL;

	return unset_vctd_func(pid, vip_prio, module_id);
}

/*
 * handle_set_tdtgd - Set tdtgd to vip for debug
 * @cmd: the command string containing the tdtgd value
 *
 * Return: 0 on success, negative error code on failure
 */
int handle_set_tdtgd(const char *cmd)
{
	int tdtgd;

	if (kstrtoint(cmd, 0, &tdtgd))
		return -EINVAL;

	return set_tdtgd_func(tdtgd);
}

/*
 * handle_unset_tdtgd - Unset tdtgd to vip for debug
 * @cmd: the command string containing the tdtgd value
 *
 * Return: 0 on success, negative error code on failure
 */
int handle_unset_tdtgd(const char *cmd)
{
	int tdtgd;

	if (kstrtoint(cmd, 0, &tdtgd))
		return -EINVAL;

	return unset_tdtgd_func(tdtgd);
}

/*
 * handle_enforce_ct_to_vip_param - Enforce critical task(ct) VIP status based on caller id
 * @cmd: the command string containing value and caller_id
 *
 * Sets or clears the enforced VIP status based on the value and caller id.
 * If any caller id has enforced VIP status, the corresponding bit in the
 * mask is set, and process the VIP settings.
 *
 * Return: 0 on success, negative error code on failure
 */
int handle_enforce_ct_to_vip_param(const char *cmd)
{
	int val, caller_id;

	if (sscanf(cmd, "%9d %9d", &val, &caller_id) != 2)
		return -EINVAL;

	return enforce_ct_to_vip_param_func(val, caller_id);
}

/*
 * handle_set_binder_uclamp_param - Set binder uclamp parameters
 * @cmd: the command string containing pid, min and max values
 *
 * Return: 0 on success, negative error code on failure
 */
int handle_set_binder_uclamp_param(const char *cmd)
{
	int pid, min, max;

	if (sscanf(cmd, "%9d %9d %9d", &pid, &min, &max) != 3)
		return -EINVAL;

	return set_binder_uclamp_param_func(pid, min, max);
}

/*
 * handle_unset_binder_uclamp_param - Unset binder uclamp parameters
 * @cmd: the command string containing pid
 *
 * Return: 0 on success, negative error code on failure
 */
int handle_unset_binder_uclamp_param(const char *cmd)
{
	int pid;

	if (kstrtoint(cmd, 0, &pid))
		return -EINVAL;

	return unset_binder_uclamp_param_func(pid);
}

/*
 * handle_binder_uclamp_stuff - Handle binder uclamp operations
 * @cmd: the command string containing the operation code
 *
 * Return: 0 on success, negative error code on failure
 */
int handle_binder_uclamp_stuff(const char *cmd)
{
	int val;

	if (kstrtoint(cmd, 0, &val))
		return -EINVAL;

	return binder_uclamp_stuff_func(val);
}

/*
 * handle_binder_vipServer_stuff - Handle binder vipServer operations
 * @cmd: the command string containing the operation code
 *
 * Return: 0 on success, negative error code on failure
 */
int handle_binder_vipServer_stuff(const char *cmd)
{
	int val;

	if (kstrtoint(cmd, 0, &val))
		return -EINVAL;

	return binder_vipServer_stuff_func(val);
}

/*
 * handle_set_server_vip - Set server VIP status
 * @cmd: the command string containing pid and enable value
 *
 * Return: 0 on success, negative error code on failure
 */
int handle_set_server_vip(const char *cmd)
{
	int pid, enable;

	if (sscanf(cmd, "%9d %1d", &pid, &enable) != 2)
		return -EINVAL;

	return set_server_vip_func(pid, enable);
}

/*
 * handle_set_tdp - Set task priority
 * @cmd: the command string containing pid and priority
 *
 * Return: 0 on success, negative error code on failure
 */
int handle_set_tdp(const char *cmd)
{
	int pid, prio;

	if (sscanf(cmd, "%9d %9d", &pid, &prio) != 2)
		return -EINVAL;

	return set_tdp_func(pid, prio);
}
