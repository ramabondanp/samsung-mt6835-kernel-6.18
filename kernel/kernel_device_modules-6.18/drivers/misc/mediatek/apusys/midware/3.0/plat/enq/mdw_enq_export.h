/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#ifndef __MTK_APUENQ_EXPORT_H__
#define __MTK_APUENQ_EXPORT_H__

#include "mdw.h"
#include "mdw_rv.h"

enum {
    MDW_ENQ_CMD_SUBMIT,
    MDW_ENQ_CMD_RECORD,
    MDW_ENQ_CMD_DELETE,
    MDW_ENQ_CMD_RESEND,
    MDW_ENQ_CMD_MISS,
    MDW_ENQ_CMD_LAST,
};

int mdw_enq_tbl_create(struct mdw_cmd *c);
void mdw_enq_tbl_delete(struct mdw_fpriv *mpriv);
bool mdw_enq_is_enq_cmd(struct mdw_cmd *c);

struct mdw_rv_cmd *mdw_enq_cmd_find(uint64_t enq_id, struct mdw_device *mdev);

void mdw_enq_tbl_node_update(struct mdw_cmd *c);
void mdw_enq_tbl_node_delete(struct mdw_cmd *c);

int mdw_enq_complete(struct mdw_cmd *c, int ret);
int mdw_enq_resend_complete(struct mdw_cmd *c, int ret);

void mdw_enq_lock(void);
void mdw_enq_unlock(void);

void mdw_enq_cmd_get_id(struct mdw_cmd *c);
void mdw_enq_cmd_put_id(struct mdw_cmd *c);

#endif
