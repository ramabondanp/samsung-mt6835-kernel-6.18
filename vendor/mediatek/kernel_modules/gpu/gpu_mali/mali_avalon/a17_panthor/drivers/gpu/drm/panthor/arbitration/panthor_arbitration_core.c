// SPDX-License-Identifier: GPL-2.0 or MIT
/* Copyright 2025 ARM Limited. All rights reserved. */

#include <linux/device.h>

#include "panthor_arbiter.h"
#include "panthor_arbitration.h"
#include "panthor_arbitration_internal.h"
#include "panthor_partition_control.h"
#include "panthor_resource_group.h"
#include "panthor_subsystem.h"

#include "panthor_arbitration_trace.h"

#define MAX_AW_COUNT 16U

static bool yield_now_enabled = true;
module_param(yield_now_enabled, bool, 0444);
MODULE_PARM_DESC(yield_now_enabled, "Enable Arbiter to VM YIELD_NOW command");

/**
 * struct panthor_vm_priv_data - VM private data
 *
 * Stores the relevant data of each VM managed by arbitration module.
 */
struct panthor_vm_priv_data {
	/** @dev: Pointer to arbiter device managing this VM. */
	struct device *dev;

	/** @id: AW index. */
	u32 id;

	/**
	 * @arb_vm: Private Arbiter VM data used by the Arbiter to identify and
	 *          work with each VM. This is populated by the Arbiter during
	 *          the registration. See register_vm callback in the public
	 *          interface.
	 */
	struct panthor_arb_priv_data *arb_vm;

	/** @lock: Lock to guard changes to state. */
	struct mutex lock;

	/**
	 * @state: VM state. Used to ensure atomic state transitions and that
	 *         requests do not get lost.
	 */
	atomic_t state;

	/**
	 * @req_again: Used to track if GPU_REQUEST is received before STOPPED.
	 *             Typically due to delay in work queue scheduling from
	 *             PARTITION_RESET_DONE interrupt.
	 */
	bool req_again;
};

struct panthor_arbiter {
	struct list_head node;
	struct device *dev;
	struct panthor_arb_data *arb_data;
	struct resource_interfaces res_if;

	struct panthor_vm_priv_data *vm_list[MAX_AW_COUNT];

	/* TODO: remove with WA (see resource_interface_init()) */
	struct panthor_subsystem *rg;
	struct resource_group_ops rg_ops;
};

bool panthor_arbitration_yield_now_enabled(void)
{
	return yield_now_enabled;
}

static inline struct panthor_arbiter *to_arbiter(struct device *dev)
{
	return container_of(dev_get_drvdata(dev), struct panthor_arbiter, rg_ops);
}

static inline struct vm_assign_interface *to_assign_if(struct panthor_arbiter *arb, u32 idx)
{
	for (int i = 0; i < arb->res_if.num_if; i++)
		if (arb->res_if.vm_assign[i]->if_id == idx)
			return arb->res_if.vm_assign[i];

	dev_err(arb->dev, "No vm_assign interface with if_id of %u", idx);
	return NULL;
}

static void set_vm_state(struct panthor_vm_priv_data *vm_priv,
				enum panthor_vm_state state)
{
	int old_state = atomic_xchg(&vm_priv->state, state);

	trace_panthor_arbitration_vm_state(vm_priv->dev, vm_priv->id, old_state, state);
}

/*
 * Wrapper functions to interface with arbiter. See blurb in
 * resource_interface_init() for more details.
 */
static int get_aw_mask(struct device *dev, u32 *mask)
{
	*mask = panthor_resource_group_get_aw_mask(to_arbiter(dev)->rg);

	return 0;
}

static int get_slice_mask(struct device *dev, u32 *mask)
{
	*mask = panthor_resource_group_get_slice_mask(to_arbiter(dev)->rg);

	return 0;
}

static int get_partition_mask(struct device *dev, u32 *mask)
{
	*mask = panthor_resource_group_get_partition_mask(to_arbiter(dev)->rg);

	return 0;
}

static void on_gpu_stop(struct panthor_vm_priv_data *vm, u32 gsi)
{
	struct panthor_arbiter *arb = to_arbiter(vm->dev);
	int ret;

	scoped_guard(mutex, &vm->lock)
		set_vm_state(vm, PANTHOR_VM_STATE_STOPPING);

	if (yield_now_enabled) {
		struct vm_assign_interface *assign_if = to_assign_if(arb, gsi);

		ret = vm_assign_yield_now(assign_if);
		if (ret == -ECANCELED)
			dev_dbg(arb->dev, "GPU already yielded by VM");
		else if (ret)
			dev_err(arb->dev, "Yield now request failed");
	} else
		panthor_resource_group_send_gpu_stop(arb->rg, vm->id);
}

static int resource_interface_init(struct panthor_arbitration *adev,
				   struct panthor_arbiter *arb,
				   struct panthor_subsystem *rg)
{
	struct resource_interfaces *res_if = &arb->res_if;
	struct device *child = arb->dev;
	unsigned long partition_mask;
	int if_idx = 0;
	u32 idx;

	partition_mask = panthor_resource_group_get_partition_mask(rg);

	/* allocate the array for each resource type */
	res_if->num_if = hweight_long(partition_mask);
	res_if->vm_assign = devm_kcalloc(
		child, res_if->num_if, sizeof(*res_if->vm_assign), GFP_KERNEL);
	if (!res_if->vm_assign)
		return -ENOMEM;


	/* Allocate resource structure for each entry in array */
	for (int i = 0; i < res_if->num_if; i++) {
		res_if->vm_assign[i] = devm_kzalloc(
			child, sizeof(*res_if->vm_assign[i]), GFP_KERNEL);
		if (!res_if->vm_assign[i])
			return -ENOMEM;

	}

	/* Assign partition control operations to respective resources */
	for_each_set_bit(idx, &partition_mask, MAX_PARTITIONS) {
		struct panthor_subsystem *pc = adev->partitions[idx];
		struct vm_assign_interface *assign = res_if->vm_assign[if_idx];

		if (if_idx >= res_if->num_if)
			break;

		if (!pc) {
			dev_err(child, "missing pc%u for mask 0x%lx", idx,
				partition_mask);
			return -ENODEV;
		}

		assign->if_id = idx;
		assign->dev = pc->dev;
		assign->ops = panthor_partition_control_get_assign_ops(pc);

		panthor_partition_control_set_arbiter(pc, arb);

		if_idx++;
	}

	/*
	 * TODO: Rework this.
	 * Ideally we should create the following:
	 *      struct resource_group_interface {
	 *              struct device *dev;
	 *              struct resource_group_ops *ops;
	 *      };
	 * and put it in:
	 *      struct resource_interfaces {
	 *              uint32_t num_if;
	 *              struct vm_assign_interface **vm_assign;
	 *              struct repartition_interface **repartition;
	 *              struct resource_group_interface *group;
	 *      };
	 * We can then avoid the arbiter from reaching into the drvdata of the
	 * RG to get the resource_group_ops. This however, will require some
	 * reworking of the arbiter interfaces and the arbiter sysfs callbacks.
	 *
	 * So we are just going to wrap the callbacks to work around the issue
	 * for now.
	 */
	arb->rg_ops.get_aw_mask = get_aw_mask;
	arb->rg_ops.get_slice_mask = get_slice_mask;
	arb->rg_ops.get_partition_mask = get_partition_mask;

	dev_set_drvdata(child, &arb->rg_ops);

	panthor_resource_group_set_arbiter(rg, arb);

	return 0;
}

static void unregister_vms(struct panthor_arbiter *arb)
{
	for (int i = 0; i < MAX_AW_COUNT; i++) {
		struct panthor_vm_priv_data *vm_priv = arb->vm_list[i];

		if (!vm_priv)
			continue;

		arbiter_unregister_vm(arb->arb_data, vm_priv->arb_vm);
	}
}

static int register_vms(struct panthor_arbiter *arb, struct panthor_subsystem *rg)
{
	unsigned long aw_mask = panthor_resource_group_get_aw_mask(rg);
	u32 aw_id;
	int ret;

	for_each_set_bit(aw_id, &aw_mask, MAX_AW_COUNT) {
		struct panthor_vm_priv_data *vm_priv;
		struct panthor_vm_data vm_info = {
			.id = aw_id,
			.dev = arb->dev,
			.ops = {
				.gpu_stop = on_gpu_stop,
			},
		};

		vm_priv = devm_kzalloc(arb->dev, sizeof(*vm_priv), GFP_KERNEL);
		if (!vm_priv)
			return -ENOMEM;

		vm_priv->id = aw_id;
		vm_priv->dev = arb->dev;
		vm_priv->req_again = false;
		set_vm_state(vm_priv, PANTHOR_VM_STATE_STOPPED);

		ret = devm_mutex_init(arb->dev, &vm_priv->lock);
		if (ret)
			goto err_unregister_vms;

		ret = arbiter_register_vm(arb->arb_data, &vm_info, vm_priv,
					  &vm_priv->arb_vm);
		if (ret) {
			dev_err(arb->dev, "Cannot register VM %u with Arbiter",
				aw_id);
			goto err_unregister_vms;
		}

		arb->vm_list[aw_id] = vm_priv;
	}
	return 0;

err_unregister_vms:
	unregister_vms(arb);

	return ret;
}

static int create_arbiter_instance(struct panthor_arbitration *adev,
				   struct panthor_subsystem *rg, int idx)
{
	struct panthor_arbiter *arb;
	struct device *child;

	int ret;

	child = arbitration_child_device_create(adev, NULL, "arbiter", idx);
	if (IS_ERR(child))
		return PTR_ERR(child);

	/*
	 * Allocate everything with child device so that it gets automatically
	 * cleaned up with device_destroy().
	 */
	arb = devm_kzalloc(child, sizeof(*arb), GFP_KERNEL);
	if (!arb) {
		ret = -ENOMEM;
		goto err_destroy_device;
	}

	INIT_LIST_HEAD(&arb->node);
	arb->dev = child;
	arb->rg = rg;

	ret = resource_interface_init(adev, arb, rg);
	if (ret)
		goto err_destroy_device;

	/* TODO: remove power interface as AM no longer supports this. */
	ret = arbiter_create(child, arb->res_if,
			     &arb->arb_data);
	if (ret)
		goto err_destroy_device;

	ret = register_vms(arb, rg);
	if (ret)
		goto err_destroy_arbiter;

	list_add(&arb->node, &adev->arbiter_list);

	return 0;

err_destroy_arbiter:
	arbiter_destroy(child, arb->arb_data);

err_destroy_device:
	arbitration_child_device_destroy(child);

	return ret;
}

int arbiter_instances_init(struct panthor_arbitration *adev)
{
	for (int i = 0; i < MAX_RESOURCE_GROUPS; i++) {
		struct panthor_subsystem *rg = adev->resource_groups[i];
		int ret;

		if (!rg)
			continue;

		/* Skip arbiter creation if no partition is assigned */
		if (!panthor_resource_group_get_partition_mask(rg))
			continue;

		/* Map 1:1 the idx of resource group to the arbiter */
		ret = create_arbiter_instance(adev, rg, i);
		if (ret)
			return ret;
	}

	return 0;
}

void arbiter_instances_term(struct panthor_arbitration *adev)
{
	struct panthor_arbiter *arb, *tmp;

	list_for_each_entry_safe(arb, tmp, &adev->arbiter_list, node) {
		list_del_init(&arb->node);
		unregister_vms(arb);
		arbiter_destroy(arb->dev, arb->arb_data);
		arbitration_child_device_destroy(arb->dev);
	}
}

int arbiter_instances_suspend(struct panthor_arbitration *adev)
{
	struct panthor_arbiter *arb, *tmp;
	int ret;

	list_for_each_entry_safe(arb, tmp, &adev->arbiter_list, node) {
		ret = arbiter_stop_gsi(arb->arb_data);
		if (ret)
			return ret;
	}

	return 0;
}

int arbiter_instances_resume(struct panthor_arbitration *adev)
{
	struct panthor_arbiter *arb, *tmp;
	int ret;

	list_for_each_entry_safe(arb, tmp, &adev->arbiter_list, node) {
		ret = arbiter_start_gsi(arb->arb_data);
		if (ret)
			return ret;
	}

	return 0;
}

void panthor_arbitration_gpu_stopped(u32 aw_id, struct panthor_arbiter *arb)
{
	struct panthor_vm_priv_data *vm_priv;
	bool req_again = false;

	if (WARN_ON(!arb))
		return;

	if (WARN_ON(aw_id > MAX_AW_COUNT))
		return;

	vm_priv = arb->vm_list[aw_id];
	if (WARN_ON(!vm_priv))
		return;

	arbiter_gpu_stopped(arb->arb_data, vm_priv->arb_vm);

	scoped_guard(mutex, &vm_priv->lock) {
		set_vm_state(vm_priv, PANTHOR_VM_STATE_STOPPED);
		req_again = vm_priv->req_again;
		vm_priv->req_again = false;
	}

	if (req_again)
		panthor_arbitration_gpu_request(aw_id, arb);
}

void panthor_arbitration_gpu_request(u32 aw_id, struct panthor_arbiter *arb)
{
	struct panthor_vm_priv_data *vm_priv;

	if (WARN_ON(!arb))
		return;

	if (WARN_ON(aw_id > MAX_AW_COUNT))
		return;

	vm_priv = arb->vm_list[aw_id];
	if (WARN_ON(!vm_priv))
		return;

	scoped_guard(mutex, &vm_priv->lock) {
		if (atomic_read(&vm_priv->state) != PANTHOR_VM_STATE_STOPPED) {
			vm_priv->req_again = true;
			return;
		}

		set_vm_state(vm_priv, PANTHOR_VM_STATE_REQUEST);
	}

	arbiter_gpu_request(arb->arb_data, vm_priv->arb_vm);
}

void panthor_arbitration_gpu_granted(u32 aw_id, struct panthor_arbiter *arb)
{
	struct panthor_vm_priv_data *vm_priv;

	if (WARN_ON(!arb))
		return;

	if (WARN_ON(aw_id > MAX_AW_COUNT))
		return;

	vm_priv = arb->vm_list[aw_id];
	if (WARN_ON(!vm_priv))
		return;

	scoped_guard(mutex, &vm_priv->lock)
		set_vm_state(vm_priv, PANTHOR_VM_STATE_ACTIVE);
}
