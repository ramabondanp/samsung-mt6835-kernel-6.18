/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2020 MediaTek Inc.
 */
#ifndef MTK_TYPEC_MUX_SWITCH_H
#define MTK_TYPEC_MUX_SWITCH_H

struct typec_switch_dev *mtk_typec_switch_register(struct device *dev,
			const struct typec_switch_desc *desc);
void mtk_typec_switch_unregister(struct typec_switch_dev *sw);
int mtk_typec_switch_get(struct device *dev, enum typec_orientation *orientation);
struct typec_mux_dev *mtk_typec_mux_register(struct device *dev,
			const struct typec_mux_desc *desc);
void mtk_typec_mux_unregister(struct typec_mux_dev *mux);
int mtk_typec_mux_get(struct device *dev, struct typec_mux_state *state);

#if IS_ENABLED(CONFIG_DEVICE_MODULES_DRM_MEDIATEK)
extern void mtk_dp_SWInterruptSet(int bstatus);
extern void mtk_dp_aux_swap_enable(bool enable);
extern void mtk_dp_set_pin_assign(u8 type);
#endif

#endif	/* MTK_TYPEC_MUX_SWITCH_H */
