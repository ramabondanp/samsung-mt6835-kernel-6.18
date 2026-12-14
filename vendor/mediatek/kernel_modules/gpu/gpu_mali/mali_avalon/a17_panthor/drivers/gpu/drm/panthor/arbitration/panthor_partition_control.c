// SPDX-License-Identifier: GPL-2.0 or MIT
/* Copyright 2025 ARM Limited. All rights reserved. */

#include <linux/device.h>
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/iopoll.h>
#include <linux/irq.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>

#include "panthor_arbiter.h"
#include "panthor_arbitration.h"
#include "panthor_partition_control.h"
#include "panthor_subsystem.h"

#include "panthor_arbitration_trace.h"

#define AM_MAX_SLICES				8

#define AM_IRQ_RAWSTAT				0x40
#define AM_IRQ_CLEAR				0x44
#define AM_IRQ_MASK				0x48
#define AM_IRQ_STATUS				0x4C
#define   PARTITION_RESET_DONE			BIT(3)
#define   INVALID_COMMAND			BIT(6)

#define AM_PARTITION_STATE			0x60
#define   PARTITION_STATE(x)			FIELD_GET(GENMASK(11, 8), x)
#define     PARTITION_STATE_RESET		0
#define     PARTITION_STATE_WINDOW_OPENING	1
#define     PARTITION_STATE_WINDOW_OPEN		7
#define     PARTITION_STATE_WINDOW_CLOSED	8
#define   PARTITION_STATE_WINDOW(x)		FIELD_GET(GENMASK(15, 12), x)

#define PARTITION_CONTROL_IRQ_MASK \
	(PARTITION_RESET_DONE | INVALID_COMMAND)

#define REG_POLL_SLEEP_US 10

#ifdef CONFIG_DRM_PANTHOR_RESET_PARTITION_TIMEOUT_US
#define RESET_PARTITION_TIMEOUT_US CONFIG_DRM_PANTHOR_RESET_PARTITION_TIMEOUT_US
#else
#define RESET_PARTITION_TIMEOUT_US 5000000
#endif

#if IS_ENABLED(CONFIG_MALI_MTK_ARBITER_DBG)
static int arbiter_part_ctrl_dbg_log = 0;
module_param(arbiter_part_ctrl_dbg_log, int, 0644);
MODULE_PARM_DESC(arbiter_part_ctrl_dbg_log,
		 "Arbiter Partition Control debug log: 0 to disable, 1 to enable");
#endif /* CONFIG_MALI_MTK_ARBITER_DBG */

struct panthor_partition_control {
	struct panthor_subsystem *s;
	struct vm_assign_ops assign_ops;
	struct repartition_ops repart_ops;

	spinlock_t lock;
	s32 assigned_aw;

	struct panthor_arbiter *arb;

	u32 assigned_slices;

	struct workqueue_struct *wq;
	struct work_struct reset_done_work;
};

static u32 get_partition_state(struct panthor_subsystem *s)
{
	return PARTITION_STATE(gpu_read(s->iomem, AM_PARTITION_STATE));
}

static int wait_partition_state(struct panthor_subsystem *s, u32 state)
{
	u32 partition_state;

	return read_poll_timeout_atomic(
		get_partition_state, partition_state, partition_state == state,
		REG_POLL_SLEEP_US, RESET_PARTITION_TIMEOUT_US, false, s);
}

static void partition_control_irq_suspend(struct panthor_subsystem *s)
{
	scoped_guard(spinlock_irqsave, &s->irq.mask_lock) {
		atomic_set(&s->irq.state, PANTHOR_SUBSYS_IRQ_STATE_SUSPENDING);
		gpu_write(s->iomem, AM_IRQ_MASK, 0);
	}
	synchronize_irq(s->irq.num);
	atomic_set(&s->irq.state, PANTHOR_SUBSYS_IRQ_STATE_SUSPENDED);
}

static void partition_control_irq_resume(struct panthor_subsystem *s)
{
	guard(spinlock_irqsave)(&s->irq.mask_lock);

	atomic_set(&s->irq.state, PANTHOR_SUBSYS_IRQ_STATE_ACTIVE);
	gpu_write(s->iomem, AM_IRQ_MASK, s->irq.mask);
}

static void partition_control_irq_enable_events(struct panthor_subsystem *s, u32 mask)
{
	guard(spinlock_irqsave)(&s->irq.mask_lock);
	s->irq.mask |= mask;

	/* The only situation where we need to write the new mask is if the IRQ is active.
	 * If it's being processed, the mask will be restored for us in
	 * partition_control_irq_handler() on the PROCESSING -> ACTIVE transition.
	 * If the IRQ is suspended/suspending, the mask is restored at resume time.
	 */
	if (atomic_read(&s->irq.state) == PANTHOR_SUBSYS_IRQ_STATE_ACTIVE) {
		gpu_write(s->iomem, AM_IRQ_CLEAR, mask);
		gpu_write(s->iomem, AM_IRQ_MASK, s->irq.mask);
	}
}

static inline void partition_control_irq_disable_events(struct panthor_subsystem *s, u32 mask)
{
	guard(spinlock_irqsave)(&s->irq.mask_lock);
	s->irq.mask &= ~mask;

	/* The only situation where we need to write the new mask is if the IRQ is active.
	 * If it's being processed, the mask will be restored for us in
	 * partition_control_irq_handler() on the PROCESSING -> ACTIVE transition.
	 * If the IRQ is suspended/suspending, the mask is restored at resume time.
	 */
	if (atomic_read(&s->irq.state) == PANTHOR_SUBSYS_IRQ_STATE_ACTIVE)
		gpu_write(s->iomem, AM_IRQ_MASK, s->irq.mask);
}

static inline void partition_command(struct panthor_subsystem *s, u32 command)
{
	trace_panthor_arbitration_partition_command(s->dev, command);
	gpu_write(s->iomem, AM_PARTITION_COMMAND, command);
}

static int partition_control_reset(struct panthor_subsystem *s)
{
	u32 partition_state = get_partition_state(s);
	struct panthor_partition_control *pc = s->priv;
	int ret = 0;

#if IS_ENABLED(CONFIG_MALI_MTK_ARBITER_DBG)
	if (arbiter_part_ctrl_dbg_log == 1)
		dev_err(s->dev, "[Arbiter][PART_CTRL] %s partition_state=%d", __func__, partition_state);
#endif /* CONFIG_MALI_MTK_ARBITER_DBG */
	switch (partition_state) {
	case PARTITION_STATE_RESET:
		dev_dbg(s->dev, "Partition already reset");
		return 0;
	case PARTITION_STATE_WINDOW_CLOSED:
		/* Wait for in-progress reset */
		ret = wait_partition_state(s, PARTITION_STATE_RESET);
		if (ret) {
			dev_err(s->dev,
				"Timed out waiting for partition state to transition from CLOSED to RESET: %d",
				ret);
			return ret;
		}

		return 0;
	case PARTITION_STATE_WINDOW_OPENING:
		ret = wait_partition_state(s, PARTITION_STATE_WINDOW_OPEN);
		if (ret) {
			dev_err(s->dev,
				"Timed out waiting for partition state to transition from OPENING to OPEN: %d",
				ret);
			return ret;
		}
		break;
	default:
		break;
	}

#if IS_ENABLED(CONFIG_MALI_MTK_ARBITER_DBG)
	if (arbiter_part_ctrl_dbg_log == 1)
		dev_err(s->dev, "[Arbiter][PART_CTRL] %s CMD_CLOSE_WINDOW", __func__);
#endif /* CONFIG_MALI_MTK_ARBITER_DBG */
	/*
	 * Mask out PARTITION_RESET_DONE to prevent confusion in the IRQ handler
	 * with YIELD_DONE
	 */
	partition_control_irq_disable_events(s, PARTITION_RESET_DONE);

	partition_command(s, SET_COMMAND(CMD_CLOSE_WINDOW));
	ret = wait_partition_state(s, PARTITION_STATE_RESET);
	if (ret)
		dev_err(s->dev, "Timed out waiting for partition reset: %d", ret);

	scoped_guard(spinlock_irqsave, &pc->lock)
		pc->assigned_aw = VM_UNASSIGNED;

	trace_panthor_arbitration_partition_reset(s->dev);

	partition_control_irq_enable_events(s, PARTITION_RESET_DONE);
	return ret;
}

static int unassign_aw(struct device *dev)
{
	struct panthor_subsystem *s = dev_get_drvdata(dev);
	int ret;

	ret = panthor_subsystem_runtime_resume_and_get(s);
	if (ret)
		return ret;

	ret = partition_control_reset(s);
	if (ret)
		dev_err(dev, "Failed to reset partition: %d", ret);

	panthor_subsystem_runtime_put(s);
	return ret;
}

static int assign_aw(struct device *dev, u32 vm_id)
{
	struct panthor_subsystem *s = dev_get_drvdata(dev);
	struct panthor_partition_control *pc = s->priv;
	u32 command = SET_COMMAND(CMD_OPEN_WINDOW) | SET_WINDOW(vm_id);
	int ret;

	ret = panthor_subsystem_runtime_resume_and_get(s);
	if (ret)
		return ret;

	ret = unassign_aw(dev);
	if (ret) {
		dev_err(dev, "Failed to unassign partition prior to assign: %d", ret);
		goto out;
	}

	partition_command(s, command);
#if IS_ENABLED(CONFIG_MALI_MTK_ARBITER_DBG)
	if (arbiter_part_ctrl_dbg_log == 1)
		dev_err(dev, "[Arbiter][PART_CTRL] %s CMD_OPEN_WINDOW (vm_id=%u)", __func__, vm_id);
#endif /* CONFIG_MALI_MTK_ARBITER_DBG */
	ret = wait_partition_state(s, PARTITION_STATE_WINDOW_OPEN);
	if (ret) {
		dev_err(dev, "Timed out waiting for partition to open: %d", ret);
		goto out;
	}

	scoped_guard(spinlock_irqsave, &pc->lock)
		pc->assigned_aw = vm_id;

	panthor_arbitration_gpu_granted(vm_id, pc->arb);
	trace_panthor_arbitration_assign_aw(dev, vm_id);

out:
	panthor_subsystem_runtime_put(s);
	return ret;
}

static int get_assigned_aw(struct device *dev, s32 *vm_id)
{
	struct panthor_subsystem *s = dev_get_drvdata(dev);
	u32 am_partition_state;
	int ret;

	ret = panthor_subsystem_runtime_resume_and_get(s);
	if (ret)
		return ret;

	am_partition_state = gpu_read(s->iomem, AM_PARTITION_STATE);
	if (PARTITION_STATE(am_partition_state) != PARTITION_STATE_WINDOW_OPEN) {
		*vm_id = VM_UNASSIGNED;
		goto out;
	}

	*vm_id = PARTITION_STATE_WINDOW(am_partition_state);

out:
	panthor_subsystem_runtime_put(s);
	return ret;
}

static int request_yield(struct device *dev, u32 yield_cmd)
{
	struct panthor_subsystem *s = dev_get_drvdata(dev);
	int ret;

	if (yield_cmd != CMD_YIELD_NOW && yield_cmd != CMD_YIELD_IDLE)
		return -EINVAL;

	ret = panthor_subsystem_runtime_resume_and_get(s);
	if (ret)
		return ret;

	if (get_partition_state(s) != PARTITION_STATE_WINDOW_OPEN) {
		dev_dbg(dev, "No AW aissgned to partition");
		ret = -ECANCELED;
		goto out;
	}

	partition_command(s, SET_COMMAND(yield_cmd));

out:
	panthor_subsystem_runtime_put(s);
	return ret;
}

static int yield_idle(struct device *dev)
{
#if IS_ENABLED(CONFIG_MALI_MTK_ARBITER_DBG)
	if (arbiter_part_ctrl_dbg_log == 1)
		dev_err(dev, "[Arbiter][PART_CTRL] %s CMD_YIELD_IDLE", __func__);
#endif /* CONFIG_MALI_MTK_ARBITER_DBG */
	return request_yield(dev, CMD_YIELD_IDLE);
}

static int yield_now(struct device *dev)
{
#if IS_ENABLED(CONFIG_MALI_MTK_ARBITER_DBG)
	if (arbiter_part_ctrl_dbg_log == 1)
		dev_err(dev, "[Arbiter][PART_CTRL] %s CMD_YIELD_NOW", __func__);
#endif /* CONFIG_MALI_MTK_ARBITER_DBG */
	return request_yield(dev, CMD_YIELD_NOW);
}


static void handle_reset_done_work(struct work_struct *work)
{
	struct panthor_partition_control *pc = container_of(
		work, struct panthor_partition_control, reset_done_work);
	u32 aw_id;

#if IS_ENABLED(CONFIG_MALI_MTK_ARBITER_DBG)
	if (arbiter_part_ctrl_dbg_log == 1)
		dev_err(pc->s->dev, "[Arbiter][PART_CTRL] %s reset_done, aw_id=%d", __func__, pc->assigned_aw);
#endif /* CONFIG_MALI_MTK_ARBITER_DBG */
	scoped_guard(spinlock_irqsave, &pc->lock) {
		/* There was no previously assigned aw, exit. */
		if (pc->assigned_aw == VM_UNASSIGNED)
			return;

		aw_id = pc->assigned_aw;
		pc->assigned_aw = VM_UNASSIGNED;
	}

	if (panthor_arbitration_yield_now_enabled())
		panthor_arbitration_gpu_stopped(aw_id, pc->arb);
}

static void partition_control_irq_handler(struct panthor_subsystem *s, u32 status)
{
	struct panthor_partition_control *pc = s->priv;

	if (status & PARTITION_RESET_DONE) {
		trace_panthor_arbitration_partition_reset_done(s->dev);
		queue_work(pc->wq, &pc->reset_done_work);
	}

	if (status & INVALID_COMMAND)
		dev_err(s->dev, "IRQ: Invalid Command");

	gpu_write(s->iomem, AM_IRQ_CLEAR, status);
}

static irqreturn_t partition_control_irq_raw_handler(int irq, void *data)
{
	struct panthor_subsystem *s = data;
	u32 irq_status;
	enum panthor_subsystem_irq_state old_state;

	if (panthor_subsystem_suspended(s))
		return IRQ_NONE;

	irq_status = gpu_read(s->iomem, AM_IRQ_STATUS);
	if (!irq_status)
		return IRQ_NONE;

	scoped_guard(spinlock_irqsave, &s->irq.mask_lock) {
		old_state = atomic_cmpxchg(&s->irq.state,
					PANTHOR_SUBSYS_IRQ_STATE_ACTIVE,
					PANTHOR_SUBSYS_IRQ_STATE_PROCESSING);
		if (old_state != PANTHOR_SUBSYS_IRQ_STATE_ACTIVE)
			return IRQ_NONE;
		gpu_write(s->iomem, AM_IRQ_MASK, 0);
	}

	partition_control_irq_handler(s, irq_status);

	scoped_guard(spinlock_irqsave, &s->irq.mask_lock) {
		old_state = atomic_cmpxchg(&s->irq.state,
					PANTHOR_SUBSYS_IRQ_STATE_PROCESSING,
					PANTHOR_SUBSYS_IRQ_STATE_ACTIVE);
		if (old_state == PANTHOR_SUBSYS_IRQ_STATE_PROCESSING)
			gpu_write(s->iomem, AM_IRQ_MASK, s->irq.mask);
	}

	return IRQ_HANDLED;
}

static int panthor_partition_control_runtime_idle(struct device *dev)
{
	struct panthor_subsystem *s = dev_get_drvdata(dev);
	int ret = 0;

	if (!s)
		return 0;

	switch (get_partition_state(s)) {
	case PARTITION_STATE_WINDOW_CLOSED:
	case PARTITION_STATE_WINDOW_OPENING:
	case PARTITION_STATE_WINDOW_OPEN:
		ret = -EBUSY;
		break;
	}

	trace_panthor_arbitration_pm_idle(dev, ret);

	return ret;
}

static int panthor_partition_control_suspend(struct device *dev)
{
	struct panthor_subsystem *s = dev_get_drvdata(dev);

	if (!s)
		return 0;

	trace_panthor_arbitration_pm_suspend_guard(dev);

	partition_control_irq_suspend(s);

	return 0;
}

static int panthor_partition_control_resume(struct device *dev)
{
	struct panthor_subsystem *s = dev_get_drvdata(dev);

	if (!s)
		return 0;

	trace_panthor_arbitration_pm_resume_guard(dev);

	partition_control_irq_resume(s);


	return 0;
}

static void panthor_partition_control_term(struct panthor_subsystem *s)
{
	struct panthor_partition_control *pc = s->priv;

	cancel_work_sync(&pc->reset_done_work);

	panthor_subsystem_runtime_resume_and_get(s);

	partition_control_irq_suspend(s);

	panthor_subsystem_runtime_put(s);
}

static const struct panthor_subsystem_ops sops = {
	.runtime_suspend = panthor_partition_control_suspend,
	.runtime_resume = panthor_partition_control_resume,
	.runtime_idle = panthor_partition_control_runtime_idle,
	.suspend = panthor_partition_control_suspend,
	.resume = panthor_partition_control_resume,
	.term = panthor_partition_control_term,
};

int panthor_partition_control_init(struct panthor_subsystem *s)
{
	struct panthor_partition_control *priv;
	int ret;

	priv = devm_kzalloc(s->dev, sizeof(*priv), GFP_KERNEL);
	if (!priv)
		return -ENOMEM;
	priv->s = s;

	priv->assign_ops.assign_vm = assign_aw;
	priv->assign_ops.unassign_vm = unassign_aw;
	priv->assign_ops.get_assigned_vm = get_assigned_aw;

	priv->assign_ops.yield_idle = yield_idle;
	priv->assign_ops.yield_now = yield_now;


	spin_lock_init(&priv->lock);
	priv->assigned_aw = VM_UNASSIGNED;

	priv->wq = alloc_ordered_workqueue("%s-wq", 0, dev_name(s->dev));
	INIT_WORK(&priv->reset_done_work, handle_reset_done_work);

	ret = panthor_subsystem_runtime_resume_and_get(s);
	if (ret)
		return ret;
	panthor_subsystem_set_active(s);

	s->irq.mask = PARTITION_CONTROL_IRQ_MASK;
	spin_lock_init(&s->irq.mask_lock);

	ret = devm_request_irq(s->dev, s->irq.num,
					partition_control_irq_raw_handler,
					s->irq.flags | IRQF_SHARED,
					"panthor-partition-control-irq", s);
	if (ret)
		return ret;

	partition_control_irq_resume(s);

	panthor_subsystem_runtime_put(s);

	s->ops = &sops;
	s->priv = priv;

	return 0;
}

void panthor_partition_control_set_arbiter(struct panthor_subsystem *s,
					   struct panthor_arbiter *arb)
{
	struct panthor_partition_control *priv = s->priv;

	priv->arb = arb;
}

struct vm_assign_ops *panthor_partition_control_get_assign_ops(struct panthor_subsystem *s)
{
	struct panthor_partition_control *priv = s->priv;

	return &priv->assign_ops;
}
