// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#include "mdw_enq.h"
#include "mdw_enq_export.h"
#include "mdw_cmd.h"
#include "mdw_rv.h"
#include "mdw_trace.h"
#include "mdw_pb.h"

/* 64-bit enq id : [uid(32bit) | kid(16bit) | id(16bit)] */
#define MDWENQ_GEN_ENQID(id, kid, uid) ((uid << 32) \
	| ((0xffff & kid) << 16) | (0xffff & id))
#define MDWENQ_ENQID2UID(enqid) (enqid >> 32)
#define MDWENQ_ENQID2KID(enqid) (0xffff & (enqid >> 16))
#define MDWENQ_ENQID2ID(enqid) (0xffff & enqid)
#define MDWENQ_KID16BIT(kid) (0xffff & kid)

bool mdw_enq_is_enq_cmd(struct mdw_cmd *c)
{
	if (c->cmd_state == MDW_CMD_ENQ_APU)
		return true;

	return false;
}

static inline int mdw_enq_cmd_sanity_check(struct mdw_cmd *c)
{
	if (MDWENQ_ENQID2KID(c->enq_id) != MDWENQ_KID16BIT(c->kid) ||
		MDWENQ_ENQID2ID(c->enq_id) < MDW_CMD_ENQ_IDR_MIN ||
		MDWENQ_ENQID2ID(c->enq_id) > MDW_CMD_ENQ_IDR_MAX)
		return -EINVAL;

	return 0;
}

int mdw_enq_tbl_create(struct mdw_cmd *c)
{
	struct mdw_cmd_enq_apu_tbl *enq_tbl = NULL;
	struct mdw_device *mdev = c->mpriv->mdev;
	int ret = 0;

	/* alloc enq table */
	enq_tbl = kzalloc(sizeof(*enq_tbl), GFP_KERNEL);
	if (!enq_tbl) {
		ret = -ENOMEM;
		goto out;
	}

	mdw_enq_lock();
	/* assign cmd info */
	enq_tbl->enq_id = c->enq_id;
	enq_tbl->pid = c->tgid;

	/* add history tbl node to list */
	list_add_tail(&enq_tbl->enq_apu_node , &mdev->enq_apu_list);
	mdw_enq_unlock();

	mdw_flw_debug("create enq cmd table done\n");

out:
	return ret;
}

void mdw_enq_tbl_delete(struct mdw_fpriv *mpriv)
{
	struct mdw_cmd_enq_apu_tbl *enq_tbl = NULL, *tmp = NULL;

	mdw_enq_lock();
	list_for_each_entry_safe(enq_tbl, tmp, &mpriv->mdev->enq_apu_list, enq_apu_node) {
		if (!enq_tbl->rc)
			continue;
		if (enq_tbl->rc->c->mpriv == mpriv) {
			mdw_rv_del_enq_cmd(enq_tbl->rc->c);
			list_del(&enq_tbl->enq_apu_node);
			mdw_cmd_debug("s(0x%llx) enq_id(0x%llx) delete enq_tbl\n",
				mpriv->id, enq_tbl->enq_id);
			kfree(enq_tbl);
		}
	}
	mdw_enq_unlock();
}

static struct mdw_cmd_enq_apu_tbl *mdw_enq_tbl_find(uint64_t enq_id, struct mdw_device *mdev)
{
	struct mdw_cmd_enq_apu_tbl *enq_tbl = NULL;

	list_for_each_entry(enq_tbl, &mdev->enq_apu_list, enq_apu_node) {
		if (enq_tbl->enq_id == enq_id) {
			mdw_flw_debug("find enq_tbl enq_id(0x%llx)\n", enq_id);
			goto out;
		}
	}
	enq_tbl = NULL;

out:
	return enq_tbl;
}

struct mdw_rv_cmd *mdw_enq_cmd_find(uint64_t enq_id, struct mdw_device *mdev)
{
	struct mdw_cmd_enq_apu_tbl *enq_tbl = NULL;
	struct mdw_rv_cmd *rc = NULL;

	mdw_enq_lock();
	list_for_each_entry(enq_tbl, &mdev->enq_apu_list, enq_apu_node) {
		if (enq_tbl->enq_id == enq_id) {
			mdw_flw_debug("find enq_tbl enq_id(0x%llx)\n", enq_id);
			rc = enq_tbl->rc;
			break;
		}
	}
	mdw_enq_unlock();

	return rc;
}

void mdw_enq_tbl_node_update(struct mdw_cmd *c)
{
	struct mdw_device *mdev = c->mpriv->mdev;
	struct mdw_cmd_enq_apu_tbl *enq_tbl = NULL;
	struct mdw_rv_cmd *rc = (struct mdw_rv_cmd *)c->plat_priv;

	if (c->enq_id == 0)
		return;

	mdw_enq_lock();
	enq_tbl = mdw_enq_tbl_find(c->enq_id, mdev);
	if (!enq_tbl) {
		mdw_drv_err("enq_tbl not found enq_id(0x%llx)\n", c->enq_id);
		goto out;
	}

	enq_tbl->rc = rc;
out:
	mdw_enq_unlock();
}

void mdw_enq_tbl_node_delete(struct mdw_cmd *c)
{
	struct mdw_device *mdev = c->mpriv->mdev;
	struct mdw_cmd_enq_apu_tbl *enq_tbl = NULL, *tmp = NULL;

	if (c->enq_id == 0)
		return;

	mdw_enq_lock();
	list_for_each_entry_safe(enq_tbl, tmp, &mdev->enq_apu_list, enq_apu_node) {
		if(enq_tbl->enq_id == c->enq_id) {
			mdw_cmd_debug("delete enq_tbl enq_id(0x%llx)\n", c->enq_id);
			list_del(&enq_tbl->enq_apu_node);
			kfree(enq_tbl);
			break;
		}
	}
	mdw_enq_unlock();
}

static void mdw_enq_get_enq_id(struct mdw_cmd *c)
{
	int ret = 0;
	char comm[16];
	struct mdw_device *mdev = c->mpriv->mdev;

	if (c->enq_id) {
		mdw_drv_warn("c(0x%llx) enq_id(0x%llx) already exist\n", c->kid, c->enq_id);
		return;
	}

	/* alloc idr */
	ret = idr_alloc_cyclic(&mdev->enq_apu_ids, c,
					MDW_CMD_ENQ_IDR_MIN, MDW_CMD_ENQ_IDR_MAX, GFP_KERNEL);
	if (ret < MDW_CMD_ENQ_IDR_MIN) {
		mdw_drv_warn("driver alloc enq cmd id fail(%d/%d~%d)\n",
					ret, MDW_CMD_ENQ_IDR_MIN, MDW_CMD_ENQ_IDR_MAX);
	} else {
		/* get id success, gen extid */
		c->enq_id = MDWENQ_GEN_ENQID(ret, c->kid, c->uid);
		mdw_cmd_debug("c(0x%llx) enq_id(%llu) pid(%d) tgid(%d:%s/%d:%s)\n",
			c->kid, c->enq_id, c->pid, task_tgid_nr(current), comm, c->tgid, c->comm);
	}
}

void mdw_enq_cmd_put_id(struct mdw_cmd *c)
{
	struct mdw_device *mdev = c->mpriv->mdev;

	if (c->enq_id == 0)
		return;

	mdw_cmd_debug("c(0x%llx) enq_id(0x%llx) tgid(%d/%d)\n",
		c->kid, c->enq_id, task_tgid_nr(current), c->tgid);

	if (mdw_enq_cmd_sanity_check(c)) {
		mdw_drv_warn("c(0x%llx) enq_id(0x%llx) not available, cmd tgid(%d)\n",
			c->kid, c->enq_id, c->tgid);
	} else {
		/* send ipi to delete uP cmd */
		mdw_rv_del_enq_cmd(c);
		mdw_enq_tbl_node_delete(c);
		idr_remove(&mdev->enq_apu_ids, MDWENQ_ENQID2ID(c->enq_id));
		c->enq_id = 0;
	}
}

int mdw_enq_resend_complete(struct mdw_cmd *c, int ret)
{
	struct mdw_device *mdev = c->mpriv->mdev;

	if (ret == -EBUSY) {
		mdw_drv_err("uP busy:%s:ret(%d/0x%llx)pid(%d/%d)\n",
			c->comm, ret, c->einfos->c.sc_rets, c->pid, c->tgid);
		mdw_exception("uP busy\n");
	}

	/* check support power fast power on off */
	if (mdev->support_power_fast_on_off == false) {
		mdw_flw_debug("no support power fast on off\n");
		goto out;
	}

	/* power off */
	ret = mdw_rv_power_onoff(mdev, MDW_APU_POWER_OFF);
	if (ret && ret != -EOPNOTSUPP)
		mdw_drv_err("rpmsg_sendto(power) fail(%d)\n", ret);

out:
	return 0;
}

int mdw_enq_complete(struct mdw_cmd *c, int ret)
{
	struct dma_fence *f = &c->fence->base_fence;
	struct mdw_fpriv *mpriv = c->mpriv;
	struct mdw_device *mdev = c->mpriv->mdev;

	mdw_trace_begin("apumdw:enq_complete|cmd:0x%llx/0x%llx", c->uid, c->kid);

	mutex_lock(&c->mtx);

	if (ret == -EBUSY) {
		mdw_drv_err("uP busy:%s:ret(%d/0x%llx)pid(%d/%d)\n",
			c->comm, ret, c->einfos->c.sc_rets, c->pid, c->tgid);
		mdw_exception("uP busy\n");
	}

	if (ret) {
		mdw_drv_err("s(0x%llx) c(%s/0x%llx/0x%llx/0x%llx/0x%llx) ret(%d) pid(%d/%d)\n",
			mpriv->id, c->comm, c->uid, c->kid, c->rvid, c->inference_id,
			ret, c->pid, c->tgid);
		dma_fence_set_error(f, ret);

		if (mdw_debug_on(MDW_DBG_EXP)) {
			mdw_drv_err("exec fail:%s:ret(%d) pid(%d/%d)\n",
				c->comm, ret, c->pid, c->tgid);
			mdw_exception("exec fail\n");
		}
	} else {
		mdw_flw_debug("s(0x%llx) c(%s/0x%llx/0x%llx/0x%llx) ret(%d) pid(%d/%d)\n",
			mpriv->id, c->comm, c->uid, c->kid, c->inference_id,
			ret, c->pid, c->tgid);
	}

	/* signal done */
	c->fence = NULL;
	if (dma_fence_signal(f)) {
		mdw_drv_warn("c(0x%llx) signal fence fail\n", (uint64_t)c);
		if (f->ops->get_timeline_name && f->ops->get_driver_name) {
			mdw_drv_warn(" fence name(%s-%s)\n",
			f->ops->get_driver_name(f), f->ops->get_timeline_name(f));
		}
	}
	dma_fence_put(f);

	if (mdev->plat_funcs->late_postprocess_cmd(c))
		mdw_drv_err("cmd late postprocess failed\n");

	/* check support power fast power on off */
	if (mdev->support_power_fast_on_off == false) {
		mdw_flw_debug("no support power fast on off\n");
		goto out;
	}

	/* power off */
	ret = mdw_rv_power_onoff(mdev, MDW_APU_POWER_OFF);
	if (ret && ret != -EOPNOTSUPP)
		mdw_drv_err("rpmsg_sendto(power) fail(%d)\n", ret);
out:
	mutex_unlock(&c->mtx);

	/* put cmd execution ref */
	c->put_ref(c);

	mdw_flw_debug("c(0x%llx) enq_id(0x%llx) recording done\n", c->kid, c->enq_id);
	up(&mdev->enq_apu_sem);
	mdw_trace_end();

	return 0;
}

void mdw_enq_cmd_get_id(struct mdw_cmd *c)
{
	if (c->cmd_state != MDW_CMD_ENQ_APU)
		return;

	/* get enq cmd id and table */
	mdw_enq_lock();
	mdw_enq_get_enq_id(c);
	mdw_enq_unlock();

	c->complete = mdw_enq_complete;
}
