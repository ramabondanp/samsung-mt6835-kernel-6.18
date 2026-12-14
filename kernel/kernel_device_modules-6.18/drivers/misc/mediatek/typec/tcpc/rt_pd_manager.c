// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/power_supply.h>
#include <linux/usb/typec.h>
#include <linux/usb/typec_mux.h>
#include <linux/usb/typec_dp.h>

#include "rt_pd_manager.h"

#include "inc/tcpci_typec.h"

#define RT_PD_MANAGER_VERSION	"1.0.11"

static bool dbg_log_en = true;
module_param(dbg_log_en, bool, 0644);
#define mt_dbg(dev, fmt, ...) \
	do { \
		if (dbg_log_en) \
			dev_info(dev, "%s " fmt, __func__, ##__VA_ARGS__); \
	} while(0)

struct rpmd_notifier_block {
	struct notifier_block nb;
	struct rt_pd_manager_data *rpmd;
};

#define MTK_ALTMODE_DISCOVERY_MAX	96

struct rt_pd_manager_port {
	struct rt_pd_manager_data *rpmd;
	struct tcpc_device *tcpc;
	uint8_t role_def;
	struct typec_capability typec_caps;
	struct typec_port *typec_port;
	struct typec_partner *partner;
	struct typec_partner_desc partner_desc;
	struct usb_pd_identity partner_identity;
	struct typec_mux *mux;
	struct rpmd_notifier_block rpmd_nb;
	struct typec_altmode *port_altmode[MTK_ALTMODE_DISCOVERY_MAX];
	struct typec_altmode *partner_altmode[MTK_ALTMODE_DISCOVERY_MAX];
	struct typec_altmode_desc altmode_desc[MTK_ALTMODE_DISCOVERY_MAX];
	int altmode_nums;
	struct work_struct dp_altmode_work;
	struct tcp_dpm_custom_vdm_data svdm_dp_data;
	int dp_altmode_state;

	struct usb_power_delivery *pd;
	struct usb_power_delivery_capabilities *src_caps;
	struct usb_power_delivery_capabilities *sink_caps;
	struct usb_power_delivery *partner_pd;
	struct usb_power_delivery_capabilities *partner_src_caps;
	struct usb_power_delivery_capabilities *partner_sink_caps;
};

struct rt_pd_manager_data {
	struct device *dev;
	u32 nr_port;
	struct rt_pd_manager_port rpm_ports[];
};

static int rt_pd_check_svid_duplicate(struct rt_pd_manager_port *port,
				      uint16_t svid)
{
	int i, ret = false;

	for (i = 0; i < port->altmode_nums; i++) {
		if (port->partner_altmode[i]->svid == svid) {
			pr_info("duplicate svid mode\n");
			ret = true;
			break;
		}
	}

	return ret;
}

static void rt_pd_unregister_altmodes(struct rt_pd_manager_port *port)
{
	int i;

	for (i = 0; i < port->altmode_nums; i++) {
		typec_unregister_altmode(port->partner_altmode[i]);
		port->partner_altmode[i] = NULL;
	}
	port->altmode_nums = 0;
}

static int pd_tcp_notifier_call(struct notifier_block *nb,
				unsigned long event, void *data)
{
	struct rpmd_notifier_block *rpmd_nb =
		container_of(nb, struct rpmd_notifier_block, nb);
	struct rt_pd_manager_port *port =
		container_of(rpmd_nb, struct rt_pd_manager_port, rpmd_nb);
	struct rt_pd_manager_data *rpmd = rpmd_nb->rpmd;
	int idx = port - rpmd->rpm_ports;
	struct tcp_notify *noti = data;
	struct tcpc_device *tcpc = port->tcpc;
	int bootmode = tcpc->bootmode;
	struct typec_port *typec_port = port->typec_port;
	struct typec_partner *partner = port->partner;
	struct usb_pd_identity *partner_ident = &port->partner_identity;
	struct typec_mux *mux = port->mux;
	struct typec_partner_desc *partner_desc = &port->partner_desc;
	struct typec_capability *typec_caps = &port->typec_caps;
	uint8_t old_state = TYPEC_UNATTACHED, new_state = TYPEC_UNATTACHED;
	int i, ret = 0;
	enum typec_pwr_opmode opmode = TYPEC_PWR_MODE_USB;
	uint16_t pd_revision = 0x0321;
	uint32_t partner_vdos[VDO_MAX_NR];
	struct typec_displayport_data dp_data = {.status = 0, .conf = 0};
	struct typec_mux_state state = {.mode = event, .data = &dp_data};

	struct tcp_ny_svid_modes __maybe_unused *svid_modes = &noti->svid_modes;
	struct typec_altmode_desc __maybe_unused *alt_desc;
	struct typec_altmode __maybe_unused *altmode = NULL;

	struct tcp_ny_pd_cap *pd_cap = &noti->pd_cap;
	struct usb_power_delivery_desc desc = { pd_cap->pd_rev };
	struct usb_power_delivery_capabilities_desc partner_cap_desc;
	struct usb_power_delivery_capabilities *cap;
	struct tcp_ny_recv_vdm __maybe_unused *vdm = &noti->recv_vdm;


	mt_dbg(rpmd->dev, "event = %lu, idx = %d\n", event, idx);

	switch (event) {
	case TCP_NOTIFY_VBUS_SHORT_CC:
		if (!noti->vsc_status) {
			dev_info(rpmd->dev, "%s exit short status\n", __func__);
			break;
		}
		dev_info(rpmd->dev, "%s enter short status, CC%s%s\n", __func__,
			 noti->vsc_status & BIT(TCPC_POLARITY_CC1) ? "1" : "",
			 noti->vsc_status & BIT(TCPC_POLARITY_CC2) ? "2" : "");
		break;
	case TCP_NOTIFY_SINK_VBUS:
		dev_info(rpmd->dev, "%s sink vbus %dmV %dmA type(0x%02X)\n",
				    __func__, noti->vbus_state.mv,
				    noti->vbus_state.ma, noti->vbus_state.type);
		break;
	case TCP_NOTIFY_SOURCE_VBUS:
		dev_info(rpmd->dev, "%s source vbus %dmV %dmA type(0x%02X)\n",
				    __func__, noti->vbus_state.mv,
				    noti->vbus_state.ma, noti->vbus_state.type);
		break;
	case TCP_NOTIFY_TYPEC_STATE:
		old_state = noti->typec_state.old_state;
		new_state = noti->typec_state.new_state;

		if (old_state == TYPEC_UNATTACHED &&
		    (new_state == TYPEC_ATTACHED_SNK ||
		     new_state == TYPEC_ATTACHED_NORP_SRC ||
		     new_state == TYPEC_ATTACHED_CUSTOM_SRC ||
		     new_state == TYPEC_ATTACHED_DBGACC_SNK)) {
			dev_info(rpmd->dev,
				 "%s Charger plug in, polarity = %d\n",
				 __func__, noti->typec_state.polarity);
			/*
			 * start charger type detection,
			 * and enable device connection
			 */
			typec_set_data_role(typec_port,
					    TYPEC_DEVICE);
			typec_set_pwr_role(typec_port, TYPEC_SINK);
			typec_set_pwr_opmode(typec_port,
					     noti->typec_state.rp_level -
					     TYPEC_CC_VOLT_SNK_DFT);
			typec_set_vconn_role(typec_port, TYPEC_SINK);
			/* set typec switch orientation */
			typec_set_orientation(typec_port,
					      noti->typec_state.polarity ?
					      TYPEC_ORIENTATION_REVERSE :
					      TYPEC_ORIENTATION_NORMAL);
		} else if ((old_state == TYPEC_ATTACHED_SNK ||
			    old_state == TYPEC_ATTACHED_NORP_SRC ||
			    old_state == TYPEC_ATTACHED_CUSTOM_SRC ||
			    old_state == TYPEC_ATTACHED_DBGACC_SNK) &&
			    new_state == TYPEC_UNATTACHED) {
			dev_info(rpmd->dev, "%s Charger plug out\n", __func__);
			/*
			 * report charger plug-out,
			 * and disable device connection
			 */
		} else if (old_state == TYPEC_UNATTACHED &&
			   (new_state == TYPEC_ATTACHED_SRC ||
			    new_state == TYPEC_ATTACHED_DEBUG)) {
			dev_info(rpmd->dev,
				 "%s OTG plug in, polarity = %d\n",
				 __func__, noti->typec_state.polarity);
			/* enable host connection */
			typec_set_data_role(typec_port, TYPEC_HOST);
			typec_set_pwr_role(typec_port, TYPEC_SOURCE);
			switch (noti->typec_state.local_rp_level) {
			case TYPEC_RP_3_0:
				opmode = TYPEC_PWR_MODE_3_0A;
				break;
			case TYPEC_RP_1_5:
				opmode = TYPEC_PWR_MODE_1_5A;
				break;
			case TYPEC_RP_DFT:
			default:
				opmode = TYPEC_PWR_MODE_USB;
				break;
			}
			typec_set_pwr_opmode(typec_port, opmode);
			typec_set_vconn_role(typec_port,
					     TYPEC_SOURCE);
			/* set typec switch orientation */
			typec_set_orientation(typec_port,
					      noti->typec_state.polarity ?
					      TYPEC_ORIENTATION_REVERSE :
					      TYPEC_ORIENTATION_NORMAL);
		} else if ((old_state == TYPEC_ATTACHED_SRC ||
			    old_state == TYPEC_ATTACHED_DEBUG) &&
			    new_state == TYPEC_UNATTACHED) {
			dev_info(rpmd->dev, "%s OTG plug out\n", __func__);
			/* disable host connection */
		} else if (old_state == TYPEC_UNATTACHED &&
			   new_state == TYPEC_ATTACHED_AUDIO) {
			dev_info(rpmd->dev, "%s Audio plug in\n", __func__);
			/* enable AudioAccessory connection */
		} else if (old_state == TYPEC_ATTACHED_AUDIO &&
			   new_state == TYPEC_UNATTACHED) {
			dev_info(rpmd->dev, "%s Audio plug out\n", __func__);
			/* disable AudioAccessory connection */
		}

		if (new_state == TYPEC_UNATTACHED ||
		    new_state == TYPEC_PROTECTION) {
			rt_pd_unregister_altmodes(port);
			typec_partner_set_usb_power_delivery(port->partner, NULL);
			typec_unregister_partner(port->partner);
			port->partner = NULL;
			usb_power_delivery_unregister_capabilities(port->partner_sink_caps);
			port->partner_sink_caps = NULL;
			usb_power_delivery_unregister_capabilities(port->partner_src_caps);
			port->partner_src_caps = NULL;
			usb_power_delivery_unregister(port->partner_pd);
			port->partner_pd = NULL;

			if (typec_caps->prefer_role == TYPEC_SOURCE) {
				typec_set_data_role(typec_port,
						    TYPEC_HOST);
				typec_set_pwr_role(typec_port,
						   TYPEC_SOURCE);
				typec_set_pwr_opmode(typec_port,
						     TYPEC_PWR_MODE_USB);
				typec_set_vconn_role(typec_port,
						     TYPEC_SOURCE);
			} else {
				typec_set_data_role(typec_port,
						    TYPEC_DEVICE);
				typec_set_pwr_role(typec_port,
						   TYPEC_SINK);
				typec_set_pwr_opmode(typec_port,
						     TYPEC_PWR_MODE_USB);
				typec_set_vconn_role(typec_port,
						     TYPEC_SINK);
			}
			/* set typec switch orientation */
			typec_set_orientation(typec_port,
					      TYPEC_ORIENTATION_NONE);
		} else if (!partner) {
			memset(partner_ident, 0, sizeof(*partner_ident));
			partner_desc->usb_pd = false;
			switch (new_state) {
			case TYPEC_ATTACHED_AUDIO:
				partner_desc->accessory =
					TYPEC_ACCESSORY_AUDIO;
				break;
			case TYPEC_ATTACHED_DEBUG:
			case TYPEC_ATTACHED_DBGACC_SNK:
			case TYPEC_ATTACHED_CUSTOM_SRC:
				partner_desc->accessory =
					TYPEC_ACCESSORY_DEBUG;
				break;
			default:
				partner_desc->accessory =
					TYPEC_ACCESSORY_NONE;
				break;
			}
			partner = typec_register_partner(typec_port, partner_desc);
			if (IS_ERR(partner)) {
				ret = PTR_ERR(partner);
				dev_notice(rpmd->dev,
				"%s typec register partner fail(%d)\n",
					   __func__, ret);
			}
			port->partner = partner;
		}
		break;
	case TCP_NOTIFY_PR_SWAP:
		dev_info(rpmd->dev, "%s power role swap, new role = %d\n",
				    __func__, noti->swap_state.new_role);
		if (noti->swap_state.new_role == PD_ROLE_SINK) {
			dev_info(rpmd->dev, "%s swap power role to sink\n",
					    __func__);
			/*
			 * report charger plug-in without charger type detection
			 * to not interfering with USB2.0 communication
			 */

			typec_set_pwr_role(typec_port, TYPEC_SINK);
		} else if (noti->swap_state.new_role == PD_ROLE_SOURCE) {
			dev_info(rpmd->dev, "%s swap power role to source\n",
					    __func__);
			/* report charger plug-out */

			typec_set_pwr_role(typec_port, TYPEC_SOURCE);
		}
		break;
	case TCP_NOTIFY_DR_SWAP:
		dev_info(rpmd->dev, "%s data role swap, new role = %d\n",
				    __func__, noti->swap_state.new_role);
		if (noti->swap_state.new_role == PD_ROLE_UFP) {
			dev_info(rpmd->dev, "%s swap data role to device\n",
					    __func__);
			/*
			 * disable host connection,
			 * and enable device connection
			 */

			typec_set_data_role(typec_port,
					    TYPEC_DEVICE);
		} else if (noti->swap_state.new_role == PD_ROLE_DFP) {
			dev_info(rpmd->dev, "%s swap data role to host\n",
					    __func__);
			/*
			 * disable device connection,
			 * and enable host connection
			 */

			typec_set_data_role(typec_port, TYPEC_HOST);
		}
		rt_pd_unregister_altmodes(port);
		break;
	case TCP_NOTIFY_VCONN_SWAP:
		dev_info(rpmd->dev, "%s vconn role swap, new role = %d\n",
				    __func__, noti->swap_state.new_role);
		if (noti->swap_state.new_role) {
			dev_info(rpmd->dev, "%s swap vconn role to on\n",
					    __func__);
			typec_set_vconn_role(typec_port,
					     TYPEC_SOURCE);
		} else {
			dev_info(rpmd->dev, "%s swap vconn role to off\n",
					    __func__);
			typec_set_vconn_role(typec_port, TYPEC_SINK);
		}
		break;
	case TCP_NOTIFY_PD_MODE:
		typec_set_pwr_opmode(typec_port, TYPEC_PWR_MODE_PD);
		break;
	case TCP_NOTIFY_PD_STATE:
		dev_info(rpmd->dev, "%s pd state = %d\n",
				    __func__, noti->pd_state.connected);
		switch (noti->pd_state.connected) {
		case PD_CONNECT_NONE:
			break;
		case PD_CONNECT_HARD_RESET:
			rt_pd_unregister_altmodes(port);
			break;
		case PD_CONNECT_PE_READY_SNK:
		case PD_CONNECT_PE_READY_SNK_PD30:
		case PD_CONNECT_PE_READY_SNK_APDO:
		case PD_CONNECT_PE_READY_SRC:
		case PD_CONNECT_PE_READY_SRC_PD30:
			if (!partner)
				break;
			if (noti->pd_state.connected <= PD_CONNECT_PE_READY_SRC)
				pd_revision = 0x0200;
			typec_partner_set_pd_revision(partner,
						      pd_revision);
			typec_partner_set_svdm_version(partner,
						       pd_revision >= 0x0300 ?
						       SVDM_VER_2_0 :
						       SVDM_VER_1_0);
			ret = tcpm_inquire_pd_partner_inform(tcpc,
							     partner_vdos);
			if (ret != TCPM_SUCCESS)
				break;
			partner_ident->id_header = partner_vdos[0];
			partner_ident->cert_stat = partner_vdos[1];
			partner_ident->product = partner_vdos[2];
			partner_ident->vdo[0] = partner_vdos[3];
			partner_ident->vdo[1] = partner_vdos[4];
			partner_ident->vdo[2] = partner_vdos[5];
			typec_partner_set_identity(partner);
			break;
		};
		break;
#if NATIVE_DP_SRC
	case TCP_NOTIFY_SVID_MODES:
		if(rt_pd_check_svid_duplicate(port, svid_modes->svid))
			break;

		for (i = port->altmode_nums; i < (svid_modes->count + port->altmode_nums); i++) {
			alt_desc = &port->altmode_desc[i];
			alt_desc->svid = svid_modes->svid;
			alt_desc->mode = i+1;
			alt_desc->vdo = svid_modes->mode_list[i];
			altmode = typec_partner_register_altmode(port->partner, alt_desc);
			if (IS_ERR(altmode)) {
				pr_info("Failed to register partner altmode, svid:%d\n", alt_desc->svid);
				altmode = NULL;
			}
			port->partner_altmode[i] = altmode;
		}
		port->altmode_nums += svid_modes->count;
		break;
	case TCP_NOTIFY_RECV_VDM:
		ret = typec_altmode_vdm(port->port_altmode[0], vdm->header,
					vdm->vdo, vdm->count);
		if (ret)
			pr_info("typec_altmode_vdm no port partner altmode, ret:%d\n", ret);
		break;
	case TCP_NOTIFY_AMA_DP_ATTENTION:
		ret = typec_altmode_attention(port->port_altmode[0],
					      noti->ama_dp_attention.state);
		if (ret)
			pr_info("typec_altmode_attention no port partner altmode, ret:%d\n", ret);
		break;
#endif
	case TCP_NOTIFY_PD_CAP:
		if (!port->partner_pd)
			port->partner_pd = usb_power_delivery_register(NULL, &desc);
		if (IS_ERR(port->partner_pd)) {
			dev_notice(rpmd->dev, "%s: failed to register native partner pd(%ld)\n",
				   __func__, PTR_ERR(port->partner_pd));
			break;
		}

		partner_cap_desc.role = pd_cap->role;
		memcpy(partner_cap_desc.pdo, pd_cap->pdos, pd_cap->nr * sizeof(u32));
		cap = usb_power_delivery_register_capabilities(port->partner_pd, &partner_cap_desc);
		if (IS_ERR(cap)) {
			dev_notice(rpmd->dev, "%s: failed to register native pd remote type:%d cap(%ld)\n",
				   __func__, pd_cap->role, PTR_ERR(cap));
			break;
		}
		if (pd_cap->role == TYPEC_SINK)
			port->partner_sink_caps = cap;
		else if (pd_cap->role == TYPEC_SOURCE)
			port->partner_src_caps = cap;
		break;
	case TCP_NOTIFY_CABLE_TYPE:
		dev_dbg(rpmd->dev, "%s cable type = %d\n",
				   __func__, noti->cable_type.type);
		break;
	case TCP_NOTIFY_AMA_DP_HPD_STATE:
		dev_info(rpmd->dev, "%s irq = %u, state = %u\n",
				    __func__, noti->ama_dp_hpd_state.irq,
				    noti->ama_dp_hpd_state.state);
		if (noti->ama_dp_hpd_state.irq)
			dp_data.status |= DP_STATUS_IRQ_HPD;
		if (noti->ama_dp_hpd_state.state)
			dp_data.status |= DP_STATUS_HPD_STATE;
		typec_mux_set(mux, &state);
		break;
	case TCP_NOTIFY_AMA_DP_STATE:
		dev_info(rpmd->dev, "%s sel_config = %u, signal = %u\n",
				    __func__, noti->ama_dp_state.sel_config,
				    noti->ama_dp_state.signal);
		dev_info(rpmd->dev, "%s pin_assignment = %u, polarity = %u\n",
				    __func__, noti->ama_dp_state.pin_assignment,
				    noti->ama_dp_state.polarity);
		dev_info(rpmd->dev, "%s active = %u\n",
				    __func__, noti->ama_dp_state.active);
		dp_data.conf = noti->ama_dp_state.pin_assignment;
		typec_mux_set(mux, &state);
		break;
	case TCP_NOTIFY_WD0_STATE:
		if (bootmode == 8 || bootmode == 9)
			break;
		tcpm_typec_change_role_postpone(tcpc,
						noti->wd0_state.wd0 ?
						port->role_def :
						TYPEC_ROLE_SNK, true);
		break;
	case TCP_NOTIFY_PS_CHANGE:
		dev_dbg(rpmd->dev, "%s vbus_level = %d\n",
				   __func__, noti->vbus_level);
		break;
	case TCP_NOTIFY_CC_HI:
		dev_info(rpmd->dev, "%s cc_hi = %d\n", __func__, noti->cc_hi);
		break;
	case TCP_NOTIFY_ALERT_RATELIMITED:
		dev_info(rpmd->dev, "%s alert_ratelimited = %d\n",
				    __func__, noti->alert_ratelimited);
		break;
	default:
		break;
	}

	return NOTIFY_OK;
}

static int find_port_index(struct rt_pd_manager_data *rpmd, struct typec_port *port)
{
	struct rt_pd_manager_port *rpm_port;
	int i;

	for (i = 0; i < rpmd->nr_port; i++) {
		rpm_port = &rpmd->rpm_ports[i];
		if (rpm_port->typec_port == port)
			return i;
	}

	return 0;
}

static int tcpc_typec_try_role(struct typec_port *port, int role)
{
	struct rt_pd_manager_data *rpmd = typec_get_drvdata(port);
	int idx = find_port_index(rpmd, port);
	struct rt_pd_manager_port *rpm_port = &rpmd->rpm_ports[idx];
	uint8_t typec_role = TYPEC_ROLE_UNKNOWN;

	dev_info(rpmd->dev, "%s role = %d, idx = %d\n", __func__, role, idx);

	switch (role) {
	case TYPEC_NO_PREFERRED_ROLE:
		typec_role = TYPEC_ROLE_DRP;
		break;
	case TYPEC_SINK:
		typec_role = TYPEC_ROLE_TRY_SNK;
		break;
	case TYPEC_SOURCE:
		typec_role = TYPEC_ROLE_TRY_SRC;
		break;
	default:
		return 0;
	}

	return tcpm_typec_change_role_postpone(rpm_port->tcpc, typec_role, true);
}

static int tcpc_typec_dr_set(struct typec_port *port, enum typec_data_role role)
{
	struct rt_pd_manager_data *rpmd = typec_get_drvdata(port);
	int ret = 0, idx = find_port_index(rpmd, port);
	struct rt_pd_manager_port *rpm_port = &rpmd->rpm_ports[idx];
	uint8_t data_role = tcpm_inquire_pd_data_role(rpm_port->tcpc);
	bool do_swap = false;

	dev_info(rpmd->dev, "%s role = %d, idx = %d\n", __func__, role, idx);

	if (role == TYPEC_HOST) {
		if (data_role == PD_ROLE_UFP) {
			do_swap = true;
			data_role = PD_ROLE_DFP;
		}
	} else if (role == TYPEC_DEVICE) {
		if (data_role == PD_ROLE_DFP) {
			do_swap = true;
			data_role = PD_ROLE_UFP;
		}
	} else {
		dev_notice(rpmd->dev, "%s invalid role\n", __func__);
		return -EINVAL;
	}

	if (do_swap) {
		ret = tcpm_dpm_pd_data_swap(rpm_port->tcpc, data_role, NULL);
		if (ret != TCPM_SUCCESS) {
			dev_notice(rpmd->dev, "%s data role swap fail(%d)\n",
					      __func__, ret);
			return -EPERM;
		}
	}

	return 0;
}

static int tcpc_typec_pr_set(struct typec_port *port, enum typec_role role)
{
	struct rt_pd_manager_data *rpmd = typec_get_drvdata(port);
	int ret = 0, idx = find_port_index(rpmd, port);
	struct rt_pd_manager_port *rpm_port = &rpmd->rpm_ports[idx];
	uint8_t power_role = tcpm_inquire_pd_power_role(rpm_port->tcpc);
	bool do_swap = false;

	dev_info(rpmd->dev, "%s role = %d, idx = %d\n", __func__, role, idx);

	if (role == TYPEC_SOURCE) {
		if (power_role == PD_ROLE_SINK) {
			do_swap = true;
			power_role = PD_ROLE_SOURCE;
		}
	} else if (role == TYPEC_SINK) {
		if (power_role == PD_ROLE_SOURCE) {
			do_swap = true;
			power_role = PD_ROLE_SINK;
		}
	} else {
		dev_notice(rpmd->dev, "%s invalid role\n", __func__);
		return -EINVAL;
	}

	if (do_swap) {
		ret = tcpm_dpm_pd_power_swap(rpm_port->tcpc, power_role, NULL);
		if (ret == TCPM_ERROR_NO_PD_CONNECTED)
			ret = tcpm_typec_role_swap(rpm_port->tcpc);
		if (ret != TCPM_SUCCESS) {
			dev_notice(rpmd->dev, "%s power role swap fail(%d)\n",
					      __func__, ret);
			return -EPERM;
		}
	}

	return 0;
}

static int tcpc_typec_vconn_set(struct typec_port *port, enum typec_role role)
{
	struct rt_pd_manager_data *rpmd = typec_get_drvdata(port);
	int ret = 0, idx = find_port_index(rpmd, port);
	struct rt_pd_manager_port *rpm_port = &rpmd->rpm_ports[idx];
	uint8_t vconn_role = tcpm_inquire_pd_vconn_role(rpm_port->tcpc);
	bool do_swap = false;

	dev_info(rpmd->dev, "%s role = %d, idx = %d\n", __func__, role, idx);

	if (role == TYPEC_SOURCE) {
		if (vconn_role == PD_ROLE_VCONN_OFF) {
			do_swap = true;
			vconn_role = PD_ROLE_VCONN_ON;
		}
	} else if (role == TYPEC_SINK) {
		if (vconn_role != PD_ROLE_VCONN_OFF) {
			do_swap = true;
			vconn_role = PD_ROLE_VCONN_OFF;
		}
	} else {
		dev_notice(rpmd->dev, "%s invalid role\n", __func__);
		return -EINVAL;
	}

	if (do_swap) {
		ret = tcpm_dpm_pd_vconn_swap(rpm_port->tcpc, vconn_role, NULL);
		if (ret != TCPM_SUCCESS) {
			dev_notice(rpmd->dev, "%s vconn role swap fail(%d)\n",
					      __func__, ret);
			return -EPERM;
		}
	}

	return 0;
}

static int tcpc_typec_port_type_set(struct typec_port *port,
				    enum typec_port_type type)
{
	struct rt_pd_manager_data *rpmd = typec_get_drvdata(port);
	int idx = find_port_index(rpmd, port);
	struct rt_pd_manager_port *rpm_port = &rpmd->rpm_ports[idx];
	struct tcpc_device *tcpc = rpm_port->tcpc;
	struct typec_capability *typec_caps = &rpm_port->typec_caps;
	bool as_sink = tcpc_typec_is_act_as_sink_role(rpm_port->tcpc);
	uint8_t typec_role = TYPEC_ROLE_UNKNOWN;

	dev_info(rpmd->dev, "%s type = %d, as_sink = %d, idx = %d\n",
			    __func__, type, as_sink, idx);

	switch (type) {
	case TYPEC_PORT_SNK:
		if (as_sink)
			return 0;
		break;
	case TYPEC_PORT_SRC:
		if (!as_sink)
			return 0;
		break;
	case TYPEC_PORT_DRP:
		if (typec_caps->prefer_role == TYPEC_SOURCE)
			typec_role = TYPEC_ROLE_TRY_SRC;
		else if (typec_caps->prefer_role == TYPEC_SINK)
			typec_role = TYPEC_ROLE_TRY_SNK;
		else
			typec_role = TYPEC_ROLE_DRP;
		return tcpm_typec_change_role(tcpc, typec_role);
	default:
		return 0;
	}

	return tcpm_typec_role_swap(tcpc);
}

static const struct typec_operations tcpc_typec_ops = {
	.try_role = tcpc_typec_try_role,
	.dr_set = tcpc_typec_dr_set,
	.pr_set = tcpc_typec_pr_set,
	.vconn_set = tcpc_typec_vconn_set,
	.port_type_set = tcpc_typec_port_type_set
};

enum {
	DP_ALTMODE_STATE_ENTER_MODE,
	DP_ALTMODE_STATE_DP_STATUS,
	DP_ALTMODE_STATE_DP_CONFIG,
	DP_ALTMODE_STATE_EXIT_MODE,
	DP_ALTMODE_STATE_VDM,
};

static int tcpm_altmode_enter(struct typec_altmode *altmode, u32 *vdo)
{
	struct rt_pd_manager_port *port = typec_altmode_get_drvdata(altmode);

	port->dp_altmode_state = DP_ALTMODE_STATE_ENTER_MODE;
	schedule_work(&port->dp_altmode_work);
	return 0;
}

static int tcpm_altmode_exit(struct typec_altmode *altmode)
{
	struct rt_pd_manager_port *port = typec_altmode_get_drvdata(altmode);

	port->dp_altmode_state = DP_ALTMODE_STATE_EXIT_MODE;
	schedule_work(&port->dp_altmode_work);
	return 0;
}

static int tcpm_altmode_vdm(struct typec_altmode *altmode,
			    u32 header, const u32 *data, int count)
{
	struct rt_pd_manager_port *port = typec_altmode_get_drvdata(altmode);
	struct rt_pd_manager_data *rpmd = port->rpmd;
	struct tcp_dpm_custom_vdm_data *svdm_dp_data = &port->svdm_dp_data;
	uint32_t vdm_cmd = PD_VDO_CMD(header);
	int i;

	svdm_dp_data->cnt = count;
	memset(svdm_dp_data->data, 0, PD_DATA_OBJ_SIZE * sizeof(u32));
	memcpy(svdm_dp_data->data, &header, sizeof(u32));
	memcpy(svdm_dp_data->data + 1, data, (count - 1) * sizeof(u32));

	dev_info(rpmd->dev, "%s: header:0x%08x, count:%d\n", __func__, header, count);
	dev_info(rpmd->dev, "%s: header-cp:0x%08x, count:%d\n", __func__, svdm_dp_data->data[0], count);
	for (i = 0; i < count - 1; i++) {
		dev_info(rpmd->dev, "%s: data[%d] = 0x%08x\n", __func__, i, data[i]);
		dev_info(rpmd->dev, "%s: data-cp[%d] = 0x%08x\n", __func__, i, svdm_dp_data->data[1+i]);
	}

	dev_info(rpmd->dev, "%s: vdm_cmd=%d\n", __func__, vdm_cmd);
	switch (vdm_cmd) {
	case CMD_DP_STATUS:
		port->dp_altmode_state = DP_ALTMODE_STATE_DP_STATUS;
		break;
	case CMD_DP_CONFIG:
		port->dp_altmode_state = DP_ALTMODE_STATE_DP_CONFIG;
		break;
	default:
		port->dp_altmode_state = DP_ALTMODE_STATE_VDM;
		break;
	}
	schedule_work(&port->dp_altmode_work);
	return 0;
}

static const struct typec_altmode_ops tcpm_altmode_ops = {
	.enter = tcpm_altmode_enter,
	.exit = tcpm_altmode_exit,
	.vdm = tcpm_altmode_vdm,
};

static void dp_altmode_work_func(struct work_struct *work)
{
	struct rt_pd_manager_port *port =
		container_of(work, struct rt_pd_manager_port, dp_altmode_work);
	struct tcpc_device *tcpc = port->tcpc;
	int ret = 0;
	u32 wdata = 0;

	dev_info(&tcpc->dev, "%s: dp_altmode_state:%d\n", __func__, port->dp_altmode_state);

	switch (port->dp_altmode_state) {
	case DP_ALTMODE_STATE_ENTER_MODE:
		ret = tcpm_dpm_vdm_enter_mode(tcpc, 0xFF01, 1, NULL);
		break;
	case DP_ALTMODE_STATE_DP_STATUS:
		/* Bit[1:0] DP Source/Sink Device Connected */
		memcpy(&wdata, &port->svdm_dp_data.data[1], sizeof(u32));
		dev_info(&tcpc->dev, "%s: wdata = 0x%08x\n", __func__, wdata);
		ret = tcpm_dpm_dp_status_update(tcpc, wdata, 0x03, NULL);
		break;
	case DP_ALTMODE_STATE_DP_CONFIG:
		memcpy(&wdata, &port->svdm_dp_data.data[1], sizeof(u32));
		wdata |= 0x04; // HBR3
		dev_info(&tcpc->dev, "%s: wdata = 0x%08x\n", __func__, wdata);
		ret = tcpm_dpm_dp_config(tcpc, wdata, 0xFFFFFFFF, NULL);
		break;
	case DP_ALTMODE_STATE_EXIT_MODE:
		ret = tcpm_dpm_vdm_exit_mode(tcpc, 0xFF01, 1, NULL);
		break;
	case DP_ALTMODE_STATE_VDM:
		ret = tcpm_dpm_send_custom_vdm(tcpc, &port->svdm_dp_data, NULL);
		break;
	default:
		break;
	}
	dev_info(&tcpc->dev, "%s: ret:%d\n", __func__, ret);
}

static int typec_port_init(struct rt_pd_manager_data *rpmd, int idx)
{
	struct rt_pd_manager_port *port = &rpmd->rpm_ports[idx];
	struct typec_capability *typec_caps = &port->typec_caps;
	struct typec_port *typec_port = port->typec_port;
	struct tcpc_device *tcpc = port->tcpc;
	struct usb_power_delivery_desc desc = { 0x0321 };
	struct usb_power_delivery_capabilities_desc sink_desc = { .role = TYPEC_SINK };
	struct usb_power_delivery_capabilities_desc src_desc = { .role = TYPEC_SOURCE };
	struct usb_power_delivery_capabilities *cap;
	struct tcpm_power_cap src_cap, sink_cap;
	int ret = 0;

	typec_caps->type = TYPEC_PORT_DRP;
	typec_caps->data = TYPEC_PORT_DRD;
	typec_caps->revision = 0x0120;
	typec_caps->pd_revision = 0x0321;
	typec_caps->svdm_version = SVDM_VER_2_0;
	switch (port->role_def) {
	case TYPEC_ROLE_SRC:
	case TYPEC_ROLE_TRY_SRC:
		typec_caps->prefer_role = TYPEC_SOURCE;
		break;
	case TYPEC_ROLE_SNK:
	case TYPEC_ROLE_TRY_SNK:
		typec_caps->prefer_role = TYPEC_SINK;
		break;
	default:
		typec_caps->prefer_role = TYPEC_NO_PREFERRED_ROLE;
		break;
	}
	typec_caps->accessory[0] = TYPEC_ACCESSORY_AUDIO;
	typec_caps->accessory[1] = TYPEC_ACCESSORY_DEBUG;
	typec_caps->fwnode = tcpc->dev.parent->fwnode;
	typec_caps->driver_data = rpmd;
	typec_caps->ops = &tcpc_typec_ops;

	typec_port = typec_register_port(rpmd->dev, typec_caps);
	if (IS_ERR(typec_port)) {
		ret = PTR_ERR(typec_port);
		dev_notice(rpmd->dev, "%s typec register port fail(%d)\n",
				      __func__, ret);
		goto out;
	}
	port->typec_port = typec_port;

	port->pd = usb_power_delivery_register(rpmd->dev, &desc);
	if (IS_ERR(port->pd)) {
		dev_notice(rpmd->dev, "%s: failed to register native pd(%ld)\n",
			   __func__, PTR_ERR(port->pd));
		return PTR_ERR(port->pd);
	}

	tcpm_inquire_pd_local_source_cap(tcpc, &src_cap);
	memcpy(src_desc.pdo, src_cap.pdos, src_cap.cnt * sizeof(u32));
	cap = usb_power_delivery_register_capabilities(port->pd, &src_desc);
	if (IS_ERR(cap)) {
		dev_notice(rpmd->dev, "%s: failed to register native pd src cap(%ld)\n",
			   __func__, PTR_ERR(cap));
		return PTR_ERR(cap);
	}
	port->src_caps = cap;

	tcpm_inquire_pd_local_sink_cap(tcpc, &sink_cap);
	memcpy(sink_desc.pdo, sink_cap.pdos, sink_cap.cnt * sizeof(u32));
	cap = usb_power_delivery_register_capabilities(port->pd, &sink_desc);
	if (IS_ERR(cap)) {
		dev_notice(rpmd->dev, "%s: failed to register native pd sink cap(%ld)\n",
			   __func__, PTR_ERR(cap));
		return PTR_ERR(cap);
	}
	port->sink_caps = cap;

	INIT_WORK(&port->dp_altmode_work, dp_altmode_work_func);
	typec_port_register_altmodes(port->typec_port, &tcpm_altmode_ops,
				     port, port->port_altmode, MTK_ALTMODE_DISCOVERY_MAX);

	port->partner_desc.identity = &port->partner_identity;
	port->mux = typec_mux_get(tcpc->dev.parent);
	if (IS_ERR(port->mux)) {
		ret = PTR_ERR(port->mux);
		dev_notice(rpmd->dev, "%s typec mux get fail(%d)\n",
				      __func__, ret);
		goto out;
	}
out:
	return ret;
}

static void rt_pd_manager_remove_helper(struct rt_pd_manager_data *rpmd)
{
	struct rt_pd_manager_port *port;
	int i = 0, ret;

	for (i = 0; i < rpmd->nr_port; i++) {
		port = &rpmd->rpm_ports[i];
		if (!port)
			continue;
		typec_unregister_port(port->typec_port);
		typec_mux_put(port->mux);
		if (port->tcpc) {
			ret = unregister_tcp_dev_notifier(port->tcpc,
							  &port->rpmd_nb.nb,
							  TCP_NOTIFY_TYPE_ALL);
			if (ret < 0)
				dev_info(rpmd->dev,
					 "%s: failed to unregister tcp notify\n", __func__);
		}
	}
}

static int rt_pd_manager_probe(struct platform_device *pdev)
{
	struct rt_pd_manager_data *rpmd = NULL;
	struct rt_pd_manager_port *port;
	int ret, i = 0;
	char name[16];
	struct device_node *np = pdev->dev.of_node;
	u32 nr_port;

	dev_info(&pdev->dev, "%s (%s)\n", __func__, RT_PD_MANAGER_VERSION);

	ret = of_property_read_u32(np, "nr-port", &nr_port);
	if (ret < 0) {
		dev_notice(rpmd->dev, "%s read nr-port property fail(%d)\n",
				      __func__, ret);
		nr_port = 1;
	}

	rpmd = devm_kzalloc(&pdev->dev, struct_size(rpmd, rpm_ports, nr_port), GFP_KERNEL);
	if (!rpmd)
		return -ENOMEM;

	rpmd->nr_port = nr_port;
	rpmd->dev = &pdev->dev;
	platform_set_drvdata(pdev, rpmd);

	for (i = 0; i < rpmd->nr_port; i++) {
		port = &rpmd->rpm_ports[i];
		port->rpmd = rpmd;

		ret = snprintf(name, sizeof(name), "type_c_port%d", i);
		if (ret >= sizeof(name))
			dev_notice(rpmd->dev,
				   "%s type_c name is truncated\n", __func__);

		port->tcpc = tcpc_dev_get_by_name(name);
		if (!port->tcpc) {
			dev_notice(rpmd->dev, "%s get %s fail\n",
					      __func__, name);
			ret = -ENODEV;
			goto out;
		}

		port->role_def = tcpm_inquire_typec_role_def(port->tcpc);

		ret = typec_port_init(rpmd, i);
		if (ret < 0) {
			dev_notice(rpmd->dev, "%s typec port init fail(%d)\n",
					      __func__, ret);
			goto out;
		}

		port->rpmd_nb.nb.notifier_call = pd_tcp_notifier_call;
		port->rpmd_nb.rpmd = rpmd;
		ret = register_tcp_dev_notifier(port->tcpc,
						&port->rpmd_nb.nb,
						TCP_NOTIFY_TYPE_ALL);
		if (ret < 0) {
			dev_notice(rpmd->dev,
				   "%s register port%d notifier fail(%d)",
				   __func__, i, ret);
			goto out;
		}
	}
	dev_info(rpmd->dev, "%s OK!!\n", __func__);

	return 0;
out:
	rt_pd_manager_remove_helper(rpmd);

	return ret;
}

static void rt_pd_manager_remove(struct platform_device *pdev)
{
	struct rt_pd_manager_data *rpmd = platform_get_drvdata(pdev);

	dev_info(rpmd->dev, "%s ++\n", __func__);
	rt_pd_manager_remove_helper(rpmd);
}

static const struct of_device_id rt_pd_manager_of_match[] = {
	{ .compatible = "mediatek,rt-pd-manager" },
	{ }
};
MODULE_DEVICE_TABLE(of, rt_pd_manager_of_match);

static struct platform_driver rt_pd_manager_driver = {
	.driver = {
		.name = "rt-pd-manager",
		.of_match_table = rt_pd_manager_of_match,
	},
	.probe = rt_pd_manager_probe,
	.remove = rt_pd_manager_remove,
};

static int __init rt_pd_manager_init(void)
{
	return platform_driver_register(&rt_pd_manager_driver);
}
late_initcall(rt_pd_manager_init);

static void __exit rt_pd_manager_exit(void)
{
	platform_driver_unregister(&rt_pd_manager_driver);
}
module_exit(rt_pd_manager_exit);

MODULE_AUTHOR("Jeff Chang");
MODULE_DESCRIPTION("Richtek pd manager driver");
MODULE_VERSION(RT_PD_MANAGER_VERSION);
MODULE_LICENSE("GPL");

/*
 * Release Note
 * 1.0.11
 * (1) Add GKI #ifdef
 *
 * 1.0.10
 * (1) Add support for multiple ports
 *
 * 1.0.9
 * (1) Add more information for source vbus log
 *
 * 1.0.8
 * (1) Register typec_port
 * (2) Remove unused parts
 * (3) Add rt_pd_manager_remove()
 *
 * 1.0.7
 * (1) enable power path in sink vbus
 *
 * 1.0.6
 * (1) refactor data struct and remove unuse part
 * (2) move bc12 relative to charger ic driver
 */
