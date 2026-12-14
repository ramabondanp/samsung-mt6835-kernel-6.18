// SPDX-License-Identifier: GPL-2.0
// Copyright (c) 2026 MediaTek Inc.

#include <linux/delay.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/regulator/consumer.h>
#include <linux/pinctrl/consumer.h>
#include <linux/pm_runtime.h>
#include <media/v4l2-ctrls.h>
#include <media/v4l2-device.h>
#include <media/v4l2-subdev.h>
#include "vcm_core.h"
#include <linux/firmware.h>
#include <linux/regulator/driver.h>
#include <linux/../../drivers/regulator/internal.h>
#define VCM_CORE_NAME "vcm_core"
#define MIN_STEP_UP_RANGE 5

// extern int track_event(const char *module_id, const char *event_id, const char *params);

static void fsleep_us(unsigned int delay_us)
{
	if (delay_us > 0 && delay_us <= 10)
		udelay(delay_us);
	else if (delay_us > 10 && delay_us <= 20000)
		usleep_range(delay_us, delay_us + 50);
	else if(delay_us > 20000)
		msleep(delay_us / 1000);
}

static int read_i2c_reg_data(const struct i2c_client *client, const struct actuator_info *info, u16 reg_addr)
{
	int ret, buf_szie;
	u8 buf[2];
	struct i2c_msg msg[2];

	if (info->reg_addr_type == REG_TYPE_WORD) {
		buf[0] = reg_addr >> 8;
		buf[1] = reg_addr & 0xff;
		buf_szie = 2;
	} else {
		buf[0] = reg_addr & 0xff;
		buf_szie = 1;
	}
	msg[0].addr = client->addr;
	msg[0].flags = client->flags;
	msg[0].buf = buf;
	msg[0].len = buf_szie;

	msg[1].addr = client->addr;
	msg[1].flags = client->flags | I2C_M_RD;
	msg[1].buf = buf;
	msg[1].len = info->reg_data_type == REG_TYPE_WORD ? 2 : 1;
	ret = i2c_transfer(client->adapter, msg, 2);
	if (ret < 0)
		AF_LOG_ERR("i2c transfer failed %d", ret);
	else
		ret = info->reg_data_type == REG_TYPE_WORD ? buf[0] << 8 | buf[1] : buf[0];

	return ret;
}

static int write_i2c_data(const struct i2c_client *client, const struct actuator_info *info, u16 reg_addr, u16 val)
{
	int ret, buf_szie;
	u8 buf[4];
	struct i2c_msg msg;

	if (info->reg_addr_type == REG_TYPE_WORD && info->reg_data_type == REG_TYPE_WORD) {
		buf[0] = reg_addr >> 8;
		buf[1] = reg_addr & 0xff;
		buf[2] = val >> 8;
		buf[3] = val & 0xff;
		buf_szie = 4;
	} else if (info->reg_addr_type == REG_TYPE_WORD && info->reg_data_type == REG_TYPE_BYTE) {
		buf[0] = reg_addr >> 8;
		buf[1] = reg_addr & 0xff;
		buf[2] = val & 0xff;
		buf_szie = 3;
	} else {
		buf[0] = reg_addr & 0xff;
		buf[1] = val & 0xff;
		buf_szie = 2;
	}
	msg.addr = client->addr;
	msg.flags = client->flags;
	msg.buf = buf;
	msg.len = buf_szie;
	ret = i2c_transfer(client->adapter, &msg, 1);
	if (ret < 0)
		AF_LOG_ERR("i2c transfer failed %d", ret);

	return ret;
}

static int read_i2c_word_data(const struct i2c_client *client,
	const struct actuator_info *info, u16 reg_addr)
{
	int ret, buf_szie;
	u8 buf[2];
	struct i2c_msg msg[2];

	if (info->reg_addr_type == REG_TYPE_WORD) {
		buf[0] = reg_addr >> 8;
		buf[1] = reg_addr & 0xff;
		buf_szie = 2;
	} else {
		buf[0] = reg_addr & 0xff;
		buf_szie = 1;
	}
	msg[0].addr = client->addr;
	msg[0].flags = client->flags;
	msg[0].buf = buf;
	msg[0].len = buf_szie;

	msg[1].addr = client->addr;
	msg[1].flags = client->flags | I2C_M_RD;
	msg[1].buf = buf;
	msg[1].len = 2;
	ret = i2c_transfer(client->adapter, msg, 2);
	if (ret < 0)
		AF_LOG_ERR("i2c transfer failed %d", ret);
	else
		ret = ((u16)buf[0] << 8) | buf[1];

	return ret;
}

static int write_i2c_word_data(const struct i2c_client *client,
	const struct actuator_info *info, u16 reg_addr, u16 val)
{
	int ret;
	u8 buf[4];
	struct i2c_msg msg;

	if (info->reg_addr_type == REG_TYPE_WORD) {
		buf[0] = reg_addr >> 8;
		buf[1] = reg_addr & 0xff;
		buf[2] = val >> 8;
		buf[3] = val & 0xff;
		msg.addr = client->addr;
		msg.flags = client->flags;
		msg.buf = buf;
		msg.len = 4;
		ret = i2c_transfer(client->adapter, &msg, 1);
		if (ret < 0)
			AF_LOG_ERR("i2c transfer failed %d", ret);
	} else {
		return i2c_smbus_write_word_data(client, reg_addr, swab16(val));
	}

	return ret;
}

static int write_i2c_reg_array_self_lock(const struct i2c_client *client,
	const struct actuator_info *info,
	struct i2c_reg_array *reg_arrays, int array_count)
{
	int ret = 0, i = 0, buf_szie;
	u8 buf[4];
	struct i2c_msg msg;

	i2c_lock_bus(client->adapter, I2C_LOCK_SEGMENT);
	for (i = 0; i < array_count; i++) {
		if (info->reg_addr_type == REG_TYPE_WORD && info->reg_data_type == REG_TYPE_WORD) {
			buf[0] = reg_arrays[i].reg_addr >> 8;
			buf[1] = reg_arrays[i].reg_addr & 0xff;
			buf[2] = reg_arrays[i].reg_value >> 8;
			buf[3] = reg_arrays[i].reg_value & 0xff;
			buf_szie = 4;
		} else if (info->reg_addr_type == REG_TYPE_WORD && info->reg_data_type == REG_TYPE_BYTE) {
			buf[0] = reg_arrays[i].reg_addr >> 8;
			buf[1] = reg_arrays[i].reg_addr & 0xff;
			buf[2] = reg_arrays[i].reg_value & 0xff;
			buf_szie = 3;
		} else {
			buf[0] = reg_arrays[i].reg_addr;
			buf[1] = reg_arrays[i].reg_value;
			buf_szie = 2;
		}

		msg.addr = client->addr;
		msg.flags = client->flags;
		msg.buf = buf;
		msg.len = buf_szie;
		ret = __i2c_transfer(client->adapter, &msg, 1);
		if (ret < 0) {
			AF_LOG_ERR("I2C failure: %d addr:0x%02x", ret, reg_arrays[i].reg_addr);
			break;
		}
		if (reg_arrays[i].delay_us > 0)
			fsleep_us(reg_arrays[i].delay_us);
	}
	i2c_unlock_bus(client->adapter, I2C_LOCK_SEGMENT);

	return ret;
}

static int write_i2c_reg_array(const struct i2c_client *client,
	const struct actuator_info *info,
	struct i2c_reg_array *reg_arrays, int array_count)
{
	int ret = 0, i = 0;

	if (info->enable_i2c_seq_lock) {
		AF_LOG_INFO("enable_i2c_seq_lockA");
		return write_i2c_reg_array_self_lock(client, info, reg_arrays, array_count);
	}

	for (i = 0; i < array_count; i++) {
		ret = write_i2c_data(client, info, reg_arrays[i].reg_addr, reg_arrays[i].reg_value);
		if (ret < 0) {
			AF_LOG_ERR("I2C failure: %d [0x%04x 0x%04x]",
				ret, reg_arrays[i].reg_addr, reg_arrays[i].reg_value);
			return ret;
		}
		if (reg_arrays[i].delay_us > 0)
			fsleep_us(reg_arrays[i].delay_us);
	}

	return ret;
}

const char *actuator_get_power_seq_name(enum camera_power_seq_type type)
{
	switch (type) {
	case VIO:
		return "vio";
	case VAF:
		return "vaf";
	case VIN:
		return "vin";
	case VDD:
		return "vdd";
	case VDD1:
		return "vdd1";
	case VANA:
		return "vana";
	case VDIG:
		return "vdig";
	default:
		return "vmax";
	}
}

struct actuator_device *ctrl_to_actuator_device(struct v4l2_ctrl *ctrl)
{
	return container_of(ctrl->handler, struct actuator_device, ctrls);
}

struct actuator_device *subdev_to_actuator_device(struct v4l2_subdev *subdev)
{
	return container_of(subdev, struct actuator_device, sd);
}

static struct actuator_device *hold_kobect_to_actuator_device(struct kobject *kobj)
{
	return container_of(kobj, struct actuator_device, hold_kobject);
}

static int get_regulator(struct regulator **reg, struct device *dev, const char *reg_desc)
{
	int ret = 0;

	*reg = devm_regulator_get(dev, reg_desc);
	if (IS_ERR(*reg)) {
		ret = PTR_ERR(*reg);
		if (ret != -EPROBE_DEFER)
			AF_LOG_INFO("can't get %s regulator", reg_desc);
		return ret;
	}

	return ret;
}

static int get_pinctrl(struct actuator_device *a_device, struct device *dev)
{
	int ret = 0, rc = 0;

	a_device->vcamaf_pinctrl = devm_pinctrl_get(dev);
	if (IS_ERR(a_device->vcamaf_pinctrl)) {
		rc = PTR_ERR(a_device->vcamaf_pinctrl);
		a_device->vcamaf_pinctrl = NULL;
		AF_LOG_INFO("can't get pinctrl");
	} else {
		a_device->vcamaf_on = pinctrl_lookup_state(
			a_device->vcamaf_pinctrl, "vcamaf_on");
		if (IS_ERR(a_device->vcamaf_on)) {
			ret = PTR_ERR(a_device->vcamaf_on);
			a_device->vcamaf_on = NULL;
			rc |= ret;
			AF_LOG_INFO("can't get vcamaf_on pinctrl");
		}
		a_device->vcamaf_off = pinctrl_lookup_state(
			a_device->vcamaf_pinctrl, "vcamaf_off");
		if (IS_ERR(a_device->vcamaf_off)) {
			ret = PTR_ERR(a_device->vcamaf_off);
			a_device->vcamaf_off = NULL;
			rc |= ret;
			AF_LOG_INFO("can't get vcamaf_off pinctrl");
		}
	}

	return rc;
}

static int get_regulators(struct actuator_device *a_device, struct device *dev, const struct actuator_info *info)
{
	int i = 0, rc = 0;
	enum camera_power_seq_type p_type = VMAX;

	if (!info || !a_device)
		return -1;

	for (i = 0; i < info->power_on_seq_size; i++) {
		p_type = info->power_on_seq[i].type;
		if (p_type < VMAX) {
			rc = get_regulator(&a_device->reg_list[p_type], dev, actuator_get_power_seq_name(p_type));
			if (rc < 0)
				return rc;
		} else {
			return -1;
		}
	}

	return 0;
}

static int power_on_seq_array(struct actuator_device *a_device)
{
	int ret = 0, count = 0, i = 0;
	struct power_configure *on_seq = a_device->info->power_on_seq;
	int array_count = a_device->info->power_on_seq_size;
	struct regulator *reg = NULL;
	struct power_configure *p_seq = NULL;

	for (i = 0; i < array_count; i++) {
		p_seq = &on_seq[i];
		reg = a_device->reg_list[p_seq->type];
		if (reg != NULL) {
			if (p_seq->min_voltage > 0 && p_seq->max_voltage > 0) {
				ret = regulator_set_voltage(reg, p_seq->min_voltage, p_seq->max_voltage);
				if (ret < 0) {
					AF_LOG_ERR("%s set voltage min:%d max:%d failed! rc = %d",
						actuator_get_power_seq_name(p_seq->type), p_seq->min_voltage,
							p_seq->max_voltage, ret);
					break;
				}
			}
			ret = regulator_enable(reg);
			if (ret < 0) {
				AF_LOG_ERR("%s enable failed! rc = %d use_count:%d",
					actuator_get_power_seq_name(p_seq->type), ret, reg->rdev->use_count);
				break;
			}

			AF_LOG_INFO("%s enable success use_count:%d",
				actuator_get_power_seq_name(p_seq->type), reg->rdev->use_count);
			if (p_seq->delay_us > 0)
				fsleep_us(p_seq->delay_us);
		} else {
			AF_LOG_WARN("%s is NULL", actuator_get_power_seq_name(p_seq->type));
			break;
		}
		count++;
	}
	if (ret < 0) {
		for (i = 0; i < count; i++) {
			p_seq = &on_seq[i];
			reg = a_device->reg_list[p_seq->type];
			if (reg != NULL)
				regulator_disable(reg);
		}
	}

	return ret;
}


static int power_off_seq_array(struct actuator_device *a_device)
{
	int ret = 0, i = 0;
	struct power_configure *off_seq = a_device->info->power_off_seq;
	int array_count = a_device->info->power_off_seq_size;
	struct regulator *reg = NULL;
	struct power_configure *p_seq = NULL;

	for (i = 0; i < array_count; i++) {
		p_seq = &off_seq[i];
		reg = a_device->reg_list[p_seq->type];
		if (reg) {
			ret |= regulator_disable(reg);
			if (ret < 0) {
				AF_LOG_INFO("%s disable failed! ret = %d",
					actuator_get_power_seq_name(p_seq->type), ret);
			} else {
				if (off_seq[i].delay_us > 0)
					fsleep_us(off_seq[i].delay_us);
			}
		} else {
			AF_LOG_WARN("%s is NULL", actuator_get_power_seq_name(p_seq->type));
		}
	}

	return ret;
}

static int actuator_init_controls(struct actuator_device *a_device,
	const struct v4l2_ctrl_ops *ops, unsigned int max_focus_pos, unsigned int focus_step)
{
	struct v4l2_ctrl_handler *hdl = &a_device->ctrls;

	v4l2_ctrl_handler_init(hdl, 1);
	a_device->focus =
		v4l2_ctrl_new_std(hdl, ops, V4L2_CID_FOCUS_ABSOLUTE, 0, max_focus_pos, focus_step, 0);
	if (hdl->error)
		return hdl->error;
	a_device->sd.ctrl_handler = hdl;

	return 0;
}

int actuator_release(struct actuator_device *a_device)
{
	int ret, val;
	int diff_dac = 0;
	int nStep_count = 0;
	int i = 0;

	diff_dac = a_device->info->origin_focus_pos - a_device->focus->val;

	nStep_count = (diff_dac < 0 ? (diff_dac*(-1)) : diff_dac) /
		a_device->info->move_steps;
	AF_LOG_INFO("%s + nStep_count:%d move_delay_us:%d",
		a_device->info->actuator_name, nStep_count, a_device->info->move_delay_us);
	val = a_device->focus->val;

	for (i = 0; i < nStep_count; ++i) {
		val += (diff_dac < 0 ? (a_device->info->move_steps*(-1)) : a_device->info->move_steps);

		ret = a_device->ops->set_position(a_device, val);
		if (ret < 0) {
			AF_LOG_INFO("I2C failure: %d", ret);
			return ret;
		}
		fsleep_us(a_device->info->move_delay_us);
	}

	// last step to origin
	ret = a_device->ops->set_position(a_device, val);

	return ret;
}

void actuator_subdev_cleanup(struct actuator_device *a_device)
{
	v4l2_async_unregister_subdev(&a_device->sd);
	v4l2_ctrl_handler_free(&a_device->ctrls);
#if IS_ENABLED(CONFIG_MEDIA_CONTROLLER)
	media_entity_cleanup(&a_device->sd.entity);
#endif
}

static ssize_t hold_actuator_hold_show(struct kobject *kobj,
					   struct kobj_attribute *attr,
					   char *buf)
{
	struct actuator_device *a_device = hold_kobect_to_actuator_device(kobj);

	if (a_device == NULL) {
		AF_LOG_ERR("a_device is NULL");
		return -1;
	}

	return sprintf(buf, "%u\n", a_device->work_status);
}

static ssize_t hold_actuator_hold_store(struct kobject *kobj,
						struct kobj_attribute *attr,
						const char *buf, size_t size)
{
	int rc = 0;
	uint32_t val = 0;
	struct actuator_device *a_device = hold_kobect_to_actuator_device(kobj);

	if (!a_device || !a_device->ops || !a_device->ops->power_on ||
		!a_device->ops->power_off || !a_device->ops->set_position) {
		AF_LOG_ERR("parameter is NULL");
		return size;
	}
	mutex_lock(&a_device->a_mutex);
	rc = kstrtou32(buf, 0, &val);
	if (a_device->work_status == LENS_RELEASE && val == 1) {
		rc = actuator_power_on(a_device);
		if (rc < 0) {
			AF_LOG_ERR("power_on fail");
		} else {
			if (a_device->ops->init) {
				rc = a_device->ops->init(a_device);
				if (rc >= 0)
					rc = a_device->ops->set_position(a_device, a_device->info->hold_dac_value);
			}
			if (rc < 0) {
				AF_LOG_ERR("hold on actuator:%s fails rc = %d", a_device->info->actuator_name, rc);
				actuator_power_off(a_device);
			} else {
				AF_LOG_INFO("hold on actuator:%s success", a_device->info->actuator_name);
				a_device->work_status = LENS_HOLD;
			}
		}
	} else if (a_device->work_status == LENS_HOLD && val == 0) {
		rc = actuator_power_off(a_device);
		if (rc < 0)
			AF_LOG_ERR("power_off fail");
		else
			AF_LOG_INFO("hold off actuator:%s success", a_device->info->actuator_name);
		a_device->work_status = LENS_RELEASE;
	} else {
		AF_LOG_INFO("work_status = %d, val = %d", a_device->work_status, val);
	}
	mutex_unlock(&a_device->a_mutex);

	return size;
}

static ssize_t hold_actuator_position_show(struct kobject *kobj,
							struct kobj_attribute *attr,
							char *buf)
{
	struct actuator_device *a_device = hold_kobect_to_actuator_device(kobj);

	if (a_device == NULL) {
		AF_LOG_ERR("a_device is NULL");
		return -1;
	}

	return sprintf(buf, "%u\n", a_device->hold_lens_position);
}

static ssize_t hold_actuator_position_store(struct kobject *kobj,
						struct kobj_attribute *attr,
						const char *buf, size_t size)
{
	int rc = 0;
	uint32_t val = 0;
	struct actuator_device *a_device = hold_kobect_to_actuator_device(kobj);

	if (!a_device || !a_device->ops || !a_device->ops->set_position) {
		AF_LOG_ERR("parameter is NULL");
		return -1;
	}
	rc = kstrtou32(buf, 0, &val);
	if (val > a_device->info->max_focus_pos) {
		AF_LOG_ERR("val is error");
		return -1;
	}
	mutex_lock(&a_device->a_mutex);
	if (a_device->work_status == LENS_HOLD) {
		rc = a_device->ops->set_position(a_device, val);
		if (rc < 0)
			AF_LOG_ERR("I2C failure: %d", rc);
		else
			a_device->hold_lens_position = val;
	} else {
		AF_LOG_INFO("lens is not hold");
	}
	mutex_unlock(&a_device->a_mutex);

	return size;
}

static struct kobj_attribute hold_actuator_len_hold_attribute =
	__ATTR(hold_status, 0644, hold_actuator_hold_show,
			hold_actuator_hold_store);

static struct kobj_attribute hold_actuator_len_position_attribute =
	__ATTR(hold_position, 0644, hold_actuator_position_show,
			hold_actuator_position_store);

static ssize_t hold_actuator_object_show(struct kobject *k,
					 struct attribute *attr, char *buf)
{
	struct kobj_attribute *kobj_attr;
	int ret = -EIO;

	kobj_attr = container_of(attr, struct kobj_attribute, attr);

	if (kobj_attr->show)
		ret = kobj_attr->show(k, kobj_attr, buf);

	return ret;
}

static ssize_t hold_actuator_object_store(struct kobject *k,
					  struct attribute *attr,
					  const char *buf, size_t size)
{
	struct kobj_attribute *kobj_attr = NULL;
	int ret = -EIO;

	kobj_attr = container_of(attr, struct kobj_attribute, attr);
	if (kobj_attr->store)
		ret = kobj_attr->store(k, kobj_attr, buf, strlen(buf));

	return ret;
}

static const struct sysfs_ops hold_actuator_object_sysfs_ops = {
	.show = hold_actuator_object_show,
	.store = hold_actuator_object_store,
};

static const struct kobj_type hold_actuator_object_type = {
	.sysfs_ops = &hold_actuator_object_sysfs_ops,
	.release = NULL,
};

static void create_hold_actuator_attribute(struct actuator_device *a_device, const char *hold_name)
{
	int32_t ret = 0;

	if (!a_device) {
		AF_LOG_ERR("parameter is NULL");
		return;
	}
	if (kobject_init_and_add(&a_device->hold_kobject,
				 &hold_actuator_object_type, kernel_kobj, hold_name)) {
		kobject_put(&a_device->hold_kobject);
		return;
	}

	kobject_uevent(&a_device->hold_kobject, KOBJ_ADD);
	ret = sysfs_create_file(&a_device->hold_kobject,
				&hold_actuator_len_hold_attribute.attr);
	ret = sysfs_create_file(&a_device->hold_kobject,
				&hold_actuator_len_position_attribute.attr);
}

static void remove_hold_actuator_attribute(struct actuator_device *a_device)
{
	if (!a_device) {
		AF_LOG_ERR("parameter is NULL");
		return;
	}
	sysfs_remove_file(&a_device->hold_kobject,
			  &hold_actuator_len_position_attribute.attr);
	sysfs_remove_file(&a_device->hold_kobject,
			  &hold_actuator_len_hold_attribute.attr);

	kobject_uevent(&a_device->hold_kobject, KOBJ_REMOVE);
	kobject_put(&a_device->hold_kobject);
}

static int actuator_open(struct v4l2_subdev *sd, struct v4l2_subdev_fh *fh)
{
	int ret = 0;
	struct actuator_device *a_device = subdev_to_actuator_device(sd);

	mutex_lock(&a_device->a_mutex);
	if (strlen(a_device->info->hold_name) > 0 && LENS_HOLD == a_device->work_status) {
		ret = a_device->ops->power_off(a_device);
		if (ret < 0)
			AF_LOG_ERR("%s:power_off fail", a_device->info->actuator_name);
		else
			AF_LOG_INFO("hold off actuator:%s success", a_device->info->actuator_name);
		a_device->work_status = LENS_RELEASE;
	}
	ret = a_device->ops->power_on(a_device);
	if (ret < 0)
		AF_LOG_ERR("%s:power on fail, ret = %d\n", a_device->info->actuator_name, ret);
	else
		a_device->work_status = LENS_WORK;
	mutex_unlock(&a_device->a_mutex);

	return ret;
}

static int actuator_close(struct v4l2_subdev *sd, struct v4l2_subdev_fh *fh)
{
	struct actuator_device *a_device = subdev_to_actuator_device(sd);

	mutex_lock(&a_device->a_mutex);
	if (a_device->ops->power_off_work)
		a_device->ops->power_off_work(a_device);
	else
		a_device->ops->power_off(a_device);
	a_device->work_status = LENS_RELEASE;
	mutex_unlock(&a_device->a_mutex);

	return 0;
}

static const struct v4l2_subdev_internal_ops actuator_int_ops = {
	.open = actuator_open,
	.close = actuator_close,
};

static int actuator_set_ctrl(struct v4l2_ctrl *ctrl)
{
	int ret = 0;
	struct actuator_device *a_device = ctrl_to_actuator_device(ctrl);

	mutex_lock(&a_device->a_mutex);
	if (ctrl->id == V4L2_CID_FOCUS_ABSOLUTE) {
		AF_LOG_INFO("%s pos:%d", a_device->info->actuator_name, ctrl->val);
		if (a_device->ops->post_poweron_work && a_device->ops->stop_background_works &&
			work_busy(&a_device->post_poweron_work))
			a_device->ops->stop_background_works(a_device);
		ret = a_device->ops->set_position(a_device, ctrl->val);
		if (ret < 0)
			AF_LOG_ERR("%s I2C failure: %d", a_device->info->actuator_name, ret);
	}
	mutex_unlock(&a_device->a_mutex);

	return ret;
}

static const struct v4l2_ctrl_ops actuator_ctrl_ops = {
	.s_ctrl = actuator_set_ctrl,
};

static long vcm_core_ops_core_ioctl(struct v4l2_subdev *sd, unsigned int cmd, void *arg)
{
	int ret = 0;
	struct actuator_device *a_device = subdev_to_actuator_device(sd);

	mutex_lock(&a_device->a_mutex);
	if (a_device->ops->stop_background_works && (cmd == VIDIOC_MTK_G_VCM_STANDBY || cmd == VIDIOC_MTK_G_VCM_RESUME))
		a_device->ops->stop_background_works(a_device);
	switch (cmd) {
	case VIDIOC_MTK_G_VCM_STANDBY: {
		AF_LOG_INFO("Standby VCM:%s+", a_device->info->actuator_name);
		if (a_device->ops && a_device->ops->set_standby)
			ret = a_device->ops->set_standby(a_device);
		else
			AF_LOG_WARN("No standby configure!");
		AF_LOG_INFO("Standby VCM:%s-", a_device->info->actuator_name);
	} break;
	case VIDIOC_MTK_G_VCM_RESUME: {
		AF_LOG_INFO("Resume VCM:%s+, pos: %d", a_device->info->actuator_name, a_device->focus->val);
		if (a_device->ops && a_device->ops->set_resume)
			ret = a_device->ops->set_resume(a_device);
		else
			AF_LOG_WARN("No Resume configure!");
		AF_LOG_INFO("Resume VCM:%s-", a_device->info->actuator_name);
	} break;
	case VIDIOC_MTK_G_VCM_INFO: {
		struct cust_vcm_info *info = arg;

		if (!info)
			return -EINVAL;
		if (a_device->ops && a_device->ops->set_sensormode)
			ret = a_device->ops->set_sensormode(a_device, &info->sensor_mode);
		else
			AF_LOG_WARN("%s No Sensor Mode configure sensor_mode = %d!",
				a_device->info->actuator_name, info->sensor_mode);
		if (a_device->ops && a_device->ops->set_ui_mode)
			ret = a_device->ops->set_ui_mode(a_device, &info->ui_mode);
		else
			AF_LOG_WARN("%s No UI Mode configure, ui_mode = %d!",
				a_device->info->actuator_name, info->ui_mode);
		if (a_device->ops && a_device->ops->set_phone_pose)
			ret = a_device->ops->set_phone_pose(a_device, &info->acc_data);
		else
			AF_LOG_WARN("%s No Phone Pose configure!", a_device->info->actuator_name);
	} break;
	case VIDIOC_MTK_G_LENS_HALL: {
		AF_LOG_DEBUG("%s:get lens hall data +", a_device->info->actuator_name);
		if (a_device->ops && a_device->ops->get_lens_hall)
			ret = a_device->ops->get_lens_hall(a_device, arg);
		else
			AF_LOG_DEBUG("%sNo Get Lens Hall Data Func Config!", a_device->info->actuator_name);
		AF_LOG_DEBUG("%s:get lens hall data -", a_device->info->actuator_name);
	} break;
	case VIDIOC_MTK_G_VCM_INFO_XML: {
		struct mtk_actuator_info *vcm_info = arg;

		AF_LOG_DEBUG("%s:get actuator info +",a_device->info->actuator_name);
		vcm_info->origin_focus_pos = a_device->info->origin_focus_pos;
		vcm_info->max_focus_pos = a_device->info->max_focus_pos;
		vcm_info->data_shift_value = a_device->info->data_shift_value;
		vcm_info->vcm_bits = a_device->info->vcm_bits;
		vcm_info->af_calib_bits = a_device->info->af_calib_bits;
		memcpy(vcm_info->actuator_name, a_device->info->actuator_name,
			strlen(a_device->info->actuator_name));
		AF_LOG_DEBUG("%s:get actuator info -",a_device->info->actuator_name);
	} break;
	default:
		ret = -ENOIOCTLCMD;
		break;
	}
	mutex_unlock(&a_device->a_mutex);

	return ret;
}

static const struct v4l2_subdev_core_ops vcm_core_default_ops_core = {
	.ioctl = vcm_core_ops_core_ioctl,
};

static const struct v4l2_subdev_ops vcm_core_default_subdev_ops = {
	.core = &vcm_core_default_ops_core,
};

static int actuator_set_current_pos_before_resume(struct actuator_device *a_device)
{
	int rc = 0;
	struct i2c_client *client = v4l2_get_subdevdata(&a_device->sd);

	if (a_device->ops->get_lens_hall && a_device->info->is_set_hall_value_before_active && client) {
		rc = write_i2c_reg_array(client, a_device->info,
			a_device->info->standby_setting, a_device->info->standby_setting_size);
		if (rc >= 0) {
			rc = read_i2c_word_data(client, a_device->info, a_device->info->hall_reg_addr);
			if (rc >= 0) {
				u16 pos = rc >> a_device->info->data_shift_value;

				rc = a_device->ops->set_position(a_device, pos);
				if (rc >= 0)
					AF_LOG_INFO("success set current hall position:%d for %s",
						pos, a_device->info->actuator_name);
			}
		}
		if (rc < 0)
			AF_LOG_ERR("fail to set current hall position for %s", a_device->info->actuator_name);
	}

	return rc;
}

static int actuator_match(struct i2c_client *client, struct actuator_device *a_device)
{
	int ret = actuator_power_on(a_device);

	if (ret < 0) {
		AF_LOG_ERR("power on:%s fails", a_device->info->actuator_name);
		return ret;
	}
	client->addr = a_device->info->slave_addr >> 1;
	ret = write_i2c_reg_array(client, a_device->info,
		a_device->info->active_setting, a_device->info->active_setting_size);
	if (ret < 0) {
		AF_LOG_ERR("init :%s fails", a_device->info->actuator_name);
		actuator_power_off(a_device);
		return ret;
	}
	ret = read_i2c_reg_data(client, a_device->info, a_device->info->af_id_addr);
	if (ret != a_device->info->af_id) {
		AF_LOG_ERR("match:%s fails read:0x%04x expected:0x%04x",
			a_device->info->actuator_name, ret, a_device->info->af_id);
		ret = -1;
	} else {
		AF_LOG_INFO("match:%s success", a_device->info->actuator_name);
		ret = 0;
	}
	actuator_power_off(a_device);

	return ret;
}

/**
 * check current firmwate verision
 *
 * @param a_device
 * @return 1:current firmware version is match，0:current firmware version is not match, negative value means error
 */
static int actuator_default_firmware_version_check(struct actuator_device *a_device)
{
	int rc = 1, i;
	const struct actuator_info *info = a_device->info;
	struct i2c_client *client = v4l2_get_subdevdata(&a_device->sd);
	struct i2c_reg_array *firmware_update_setting = info->firmware_update_setting;

	if (info->firmware_check_start_addr > 0 && info->firmware_check_end_addr > 0) {
		if (info->firmware_check_setting_size > 0)
			rc = write_i2c_reg_array(client, info, info->firmware_check_setting,
					info->firmware_check_setting_size);
		else
			rc = a_device->ops->init(a_device);
		if (rc >= 0) {
			int check_process = 0;

			for (i = 0; i < info->firmware_update_setting_size; i++) {
				if (check_process == 0 &&
						info->firmware_check_start_addr == firmware_update_setting[i].reg_addr)
					check_process = 1;
				else if (check_process == 1 &&
						info->firmware_check_end_addr == firmware_update_setting[i].reg_addr)
					check_process = 2;

				if (check_process > 0) {
					rc = read_i2c_reg_data(client, info, firmware_update_setting[i].reg_addr);
					if (rc < 0) {
						AF_LOG_ERR("%s read reg:0x%02x fails rc = %d",
							info->actuator_name, firmware_update_setting[i].reg_addr, rc);
						break;
					}
					if (rc != firmware_update_setting[i].reg_value) {
						AF_LOG_WARN("%s read reg:0x%02x expect:0x%02x acutual:0x%02x",
							info->actuator_name, firmware_update_setting[i].reg_addr,
							firmware_update_setting[i].reg_value, rc);
						rc = 0;
						break;
					}
					if (check_process == 2) {
						rc = 1;
						break;
					}
				}
			}
		}
	}

	return rc;
}
static int actuator_default_boot_poweron(struct actuator_device *a_device)
{
	int rc = 0;
	struct i2c_client *client = v4l2_get_subdevdata(&a_device->sd);
	const struct actuator_info *info = a_device->info;
	struct i2c_reg_array *firmware_update_setting = info->firmware_update_setting;

	client->addr = info->slave_addr >> 1;
	if (info->firmware_update_setting_size > 0) {
		//first check current firmware version
		rc = actuator_power_on(a_device);
		if (rc < 0) {
			AF_LOG_ERR("power on:%s fails", info->actuator_name);
			return rc;
		}
		rc = actuator_default_firmware_version_check(a_device);
		if (rc == 1) {
			AF_LOG_INFO("%s current firmware version already meets", info->actuator_name);
			actuator_power_off(a_device);
			return 0;// no need do firmware update if firmware is already match
		} else if (rc < 0) {
			AF_LOG_WARN("%s fails to check firmware version match", info->actuator_name);
			actuator_power_off(a_device);
			return rc;
		}
		if (info->is_ignore_firmware_update) {
			AF_LOG_INFO("%s ignore firmware update", info->actuator_name);
			return 0;
		}
		//now do firmware update if current firmware is not match
		rc = write_i2c_reg_array(client, info, firmware_update_setting, info->firmware_update_setting_size);
		if (rc < 0)
			AF_LOG_ERR("%s firmware update fails rc = %d", info->actuator_name, rc);
		else
			AF_LOG_INFO("%s write firmware  update success", info->actuator_name);

		actuator_power_off(a_device);
		if (rc < 0)
			return rc;
		//do firmware verision check after firmware update
		rc = actuator_power_on(a_device);
		if (rc < 0) {
			AF_LOG_ERR("power on:%s fails", info->actuator_name);
			return rc;
		}
		rc = actuator_default_firmware_version_check(a_device);
		if (rc == 1)
			AF_LOG_INFO("%s firmware update success", info->actuator_name);
		else
			AF_LOG_ERR("%s firmware update fails rc = %d", info->actuator_name, rc);
		actuator_power_off(a_device);
	}

	return rc;
}

int actuator_probe(struct i2c_client *client,
	struct actuator_ops *ops, struct actuator_info *info)
{
	struct device *dev = &client->dev;
	struct actuator_device *a_device = NULL;
	int ret = 0;
	int device_index = -1;

	a_device = devm_kzalloc(dev, sizeof(*a_device), GFP_KERNEL);
	if (!a_device)
		return -ENOMEM;

	ret = get_regulators(a_device, dev, info);
	if (ret < 0)
		return ret;

	ret = get_pinctrl(a_device, dev);

	a_device->ops = ops;
	a_device->info = info;

	AF_LOG_INFO("debug actuator_match");
	if (!info->is_probe_err && (info->af_id_addr > 0 || info->af_id > 0)) {
		ret = actuator_match(client, a_device);
		if (ret < 0) {
			if (!info->is_last_probe_af) {
				devm_kfree(dev, a_device);
				a_device = NULL;
				return ret;
			}
			info->is_probe_err = true;
		}
	}
	a_device->work_status = LENS_RELEASE;
	v4l2_i2c_subdev_init(&a_device->sd, client, &vcm_core_default_subdev_ops);
	a_device->sd.flags |= V4L2_SUBDEV_FL_HAS_DEVNODE;
	a_device->sd.internal_ops = &actuator_int_ops;
	if (info->is_last_probe_af && info->is_probe_err) {
		info->focus_step = 1;
		info->max_focus_pos = 1023;
	}
	AF_LOG_INFO("debug 11111");
	ret = actuator_init_controls(a_device, &actuator_ctrl_ops, info->max_focus_pos, info->focus_step);
	if (ret < 0) {
		AF_LOG_INFO("debug actuator_init_controls error");
		goto err_cleanup;
	}

#if IS_ENABLED(CONFIG_MEDIA_CONTROLLER)
	ret = media_entity_pads_init(&a_device->sd.entity, 0, NULL);
	if (ret < 0) {
		AF_LOG_INFO("debug media_entity_pads_init error");
		goto err_cleanup;
	}

	a_device->sd.entity.function = MEDIA_ENT_F_LENS;
#endif

	ret = v4l2_async_register_subdev(&a_device->sd);
	if (ret < 0) {
		AF_LOG_INFO("debug v4l2_async_register_subdev error");
		goto err_cleanup;
	}
	mutex_init(&a_device->a_mutex);
	ret = of_property_read_u32(client->dev.of_node,
						  "device-index", &device_index);
	if (info->is_probe_err && device_index >= 0)
		device_index = device_index + 10;
	if (device_index >= 0)
		snprintf(info->device_name, 32, "cam_af%d", device_index);
	a_device->sd.entity.name = device_index >= 0 ? info->device_name : info->actuator_name;
	if (strlen(info->hold_name) > 0)
		create_hold_actuator_attribute(a_device, info->hold_name);
	atomic_set(&a_device->interrupted_flag, 0);
	atomic_set(&a_device->during_poweron, 0);
	a_device->stop_flag = false;
	if (ops->standby_work)
		INIT_WORK(&a_device->standby_work, ops->standby_work);
	if (ops->poweroff_work)
		INIT_WORK(&a_device->poweroff_work, ops->poweroff_work);
	if (ops->post_poweron_work)
		INIT_WORK(&a_device->post_poweron_work, ops->post_poweron_work);
	init_waitqueue_head(&a_device->wait_queue);
	if (!info->is_probe_err && ops->boot_poweron)
		a_device->ops->boot_poweron(a_device);
	a_device->cust_softlanding_direction = NEAR_DIRECTION;

	return 0;

err_cleanup:
	actuator_subdev_cleanup(a_device);
	return ret;
}

static void vcm_core_remove(struct i2c_client *client)
{
	struct v4l2_subdev *sd = i2c_get_clientdata(client);
	struct actuator_device *a_device = subdev_to_actuator_device(sd);

	AF_LOG_INFO("%s +", a_device->info->actuator_name);
	actuator_subdev_cleanup(a_device);
	if (strlen(a_device->info->hold_name) > 0)
		remove_hold_actuator_attribute(a_device);
	if (a_device->ops->stop_background_works)
		a_device->ops->stop_background_works(a_device);
	AF_LOG_INFO("%s -", a_device->info->actuator_name);
}

int actuator_power_on(struct actuator_device *a_device)
{
	int ret = 0;

	ret = power_on_seq_array(a_device);
	if (ret < 0)
		goto fail;

	if (a_device->vcamaf_pinctrl && a_device->vcamaf_on)
		ret = pinctrl_select_state(a_device->vcamaf_pinctrl, a_device->vcamaf_on);
	if (ret < 0)
		goto fail;
	a_device->current_status = POWER_ON_MODE;
	return 0;

fail:
	if (a_device->vcamaf_pinctrl && a_device->vcamaf_off)
		pinctrl_select_state(a_device->vcamaf_pinctrl, a_device->vcamaf_off);

	return ret;
}

int actuator_power_off(struct actuator_device *a_device)
{
	int ret = 0;

	ret |= power_off_seq_array(a_device);
	if (a_device->vcamaf_pinctrl && a_device->vcamaf_off)
		ret |= pinctrl_select_state(a_device->vcamaf_pinctrl, a_device->vcamaf_off);
	a_device->current_status = POWER_OFF_MODE;
	return ret;
}

int actuator_default_set_position(struct actuator_device *a_device, u16 val)
{
	struct i2c_client *client = v4l2_get_subdevdata(&a_device->sd);
	int ret = 0;

	if (!client || !a_device->info) {
		AF_LOG_ERR("parameter is NULL");
		return -1;
	}
	client->addr = a_device->info->slave_addr >> 1;
	ret = write_i2c_word_data(client, a_device->info, a_device->info->dac_reg_addr,
			val << a_device->info->data_shift_value);

	if (ret < 0)
		AF_LOG_ERR("%s set pos:%d fails ret = %d", a_device->info->actuator_name, val, ret);
	else
		AF_LOG_DEBUG("%s set pos:%d", a_device->info->actuator_name, val);

	return ret;
}

int actuator_default_get_position(struct actuator_device *a_device)
{
	struct i2c_client *client = v4l2_get_subdevdata(&a_device->sd);

	if (!client || !a_device->info) {
		AF_LOG_ERR("parameter is NULL");
		return -1;
	}
	client->addr = a_device->info->slave_addr >> 1;
	return  read_i2c_word_data(client, a_device->info, a_device->info->dac_reg_addr);
}

int _actuator_default_poweroff(struct actuator_device *a_device)
{
	int ret = 0;

	AF_LOG_INFO("%s:+", a_device->info->actuator_name);
	if (a_device->ops->standby_work)
		cancel_work_sync(&a_device->standby_work);
	if(a_device->work_status != LENS_HOLD && a_device->ops->soft_landing && !a_device->ops->standby_work)
		a_device->ops->soft_landing(a_device);

	if (1 == atomic_read(&a_device->during_poweron) && 0 == atomic_read(&a_device->interrupted_flag)) {
		atomic_set(&a_device->interrupted_flag, 1);
		AF_LOG_INFO("%s:set interrupted_flag", a_device->info->actuator_name);
		return ret;
	}
	ret = actuator_power_off(a_device);
	AF_LOG_INFO("%s:interrupted_flag:%d -",
		a_device->info->actuator_name, atomic_read(&a_device->interrupted_flag));

	return ret;
}

int actuator_default_poweroff(struct actuator_device *a_device)
{
	int ret = 0;

	if (!a_device)
		return -EINVAL;
	if (a_device->ops->power_off_work) {
		if (a_device->ops->post_poweron_work)
			cancel_work_sync(&a_device->post_poweron_work);
		if (a_device->ops->poweroff_work)
			flush_work(&a_device->poweroff_work);
		//a_device->ops->stop_background_works(a_device);
		queue_work(system_long_wq, &a_device->poweroff_work);
	} else {
		if (a_device->ops->release) {
			ret = a_device->ops->release(a_device);
			if (ret < 0)
				AF_LOG_ERR("release failed!");
		}
		ret = actuator_power_off(a_device);
	}

	return ret;
}

int actuator_default_poweron(struct actuator_device *a_device)
{
	int ret = 0;
	bool is_normal_mode = true;

	AF_LOG_INFO("%s:+", a_device->info->actuator_name);
	if ((a_device->ops->standby_work || a_device->ops->poweroff_work) && a_device->ops->stop_background_works) {
		atomic_set(&a_device->during_poweron, 1);
		a_device->ops->stop_background_works(a_device);
		atomic_set(&a_device->during_poweron, 0);
		if (atomic_read(&a_device->interrupted_flag) == 1)
			is_normal_mode = false;
		atomic_set(&a_device->interrupted_flag, 0);
	}
	if (is_normal_mode) {
		ret = actuator_power_on(a_device);
		if (ret < 0) {
			AF_LOG_ERR("power on fails ret = %d", ret);
			return ret;
		}
		ret = a_device->ops->init(a_device);
		if (ret < 0) {
			AF_LOG_ERR("Init VCM fails ret = %d", ret);
			a_device->ops->power_off(a_device);
		} else {
			AF_LOG_INFO("Init VCM success");
		}
	}
	if (a_device->ops->post_poweron_work)
		queue_work(system_long_wq, &a_device->post_poweron_work);
	AF_LOG_INFO("%s:-", a_device->info->actuator_name);

	return ret;
}

void actuator_stop_background_works(struct actuator_device *a_device)
{
	AF_LOG_DEBUG("%s:+", a_device->info->actuator_name);
	a_device->stop_flag = true;
	wake_up(&a_device->wait_queue);
	if (a_device->ops->post_poweron_work)
		cancel_work_sync(&a_device->post_poweron_work);
	if (a_device->ops->standby_work)
		cancel_work_sync(&a_device->standby_work);
	if (a_device->ops->poweroff_work)
		flush_work(&a_device->poweroff_work);
	a_device->stop_flag = false;
	AF_LOG_DEBUG("%s:-", a_device->info->actuator_name);
}

void actuator_default_standby_work(struct work_struct *work)
{
	struct actuator_device *a_device = container_of(work, struct actuator_device, standby_work);
	int ret = 0;
	struct i2c_client *client = v4l2_get_subdevdata(&a_device->sd);

	if (a_device->ops->standby_work && a_device->ops->soft_landing)
		ret = a_device->ops->soft_landing(a_device);
	if (ret < 0) {
		AF_LOG_ERR("%s softlanding fails", a_device->info->actuator_name);
		return;
	}
	ret = write_i2c_reg_array(client, a_device->info,
		a_device->info->standby_setting, a_device->info->standby_setting_size);
	if (ret < 0)
		AF_LOG_ERR("%s Standby VCM fails", a_device->info->actuator_name);
	else
		AF_LOG_INFO("%s Standby VCM Success", a_device->info->actuator_name);
	a_device->current_status = STANDBY_MODE;
}

void actuator_default_poweroff_work(struct work_struct *work)
{
	struct actuator_device *a_device  = container_of(work, struct actuator_device, poweroff_work);

	a_device->ops->power_off(a_device);
}

int actuator_default_get_hall_data(struct actuator_device *a_device, void *arg)
{
	struct i2c_client *client = v4l2_get_subdevdata(&a_device->sd);
	struct mtk_vcm_data *data = arg;
	struct VCM_Hall_data halldata;
	int ret = 0;

	AF_LOG_DEBUG("+");
	if (copy_from_user(&halldata, (void *)data->p_vcm_data, sizeof(halldata)) != 0) {
		AF_LOG_ERR("VIDIOC_MTK_G_LENS_HALL copy_from_user failed\n");
		ret = -EFAULT;
	}

	ret = read_i2c_word_data(client, a_device->info, a_device->info->hall_reg_addr);
	if (ret < 0)
		return ret;
	halldata.hall_value = ret >> a_device->info->data_shift_value;
	AF_LOG_DEBUG("%s read hall value: %d", a_device->info->actuator_name, halldata.hall_value);

	if (copy_to_user((void *)data->p_vcm_data, &halldata, sizeof(halldata)) != 0) {
		AF_LOG_ERR("VIDIOC_MTK_G_LENS_HALL copy_to_user failed");
		ret = -EFAULT;
	}
	AF_LOG_DEBUG("-");

	return ret;
}

int actuator_default_set_standby(struct actuator_device *a_device)
{
	int ret = 0;
	struct i2c_client *client = v4l2_get_subdevdata(&a_device->sd);

	if (a_device->is_skip_standby) {
		AF_LOG_INFO("%s skip Standby VCM", a_device->info->actuator_name);
		return 0;
	}
	ret = read_i2c_reg_data(client, a_device->info, a_device->info->active_reg_addr);
	if (a_device->info->active_reg_val == ret || a_device->current_status == ACTIVE_MODE) {
		if (a_device->ops->standby_work) {
			queue_work(system_long_wq, &a_device->standby_work);
		} else {
			ret = write_i2c_reg_array(client, a_device->info,
				a_device->info->standby_setting, a_device->info->standby_setting_size);
			if (ret < 0)
				AF_LOG_ERR("%s Standby VCM fails", a_device->info->actuator_name);
			else
				AF_LOG_INFO("%s Standby VCM success", a_device->info->actuator_name);
			a_device->current_status = STANDBY_MODE;
		}
	} else {
		AF_LOG_ERR("%s lens is not active ret = %d", a_device->info->actuator_name, ret);
	}

	return ret;
}

int actuator_default_step_power_up(struct actuator_device *a_device)
{
	int rc = 0;
	int target_pos = a_device->focus->val >= 0 ? a_device->focus->val : a_device->info->max_focus_pos / 2;
	struct i2c_client *client = v4l2_get_subdevdata(&a_device->sd);
	int diff_dac = 0;
	int nStep_count = 0;
	int i = 0, current_pos = 0;
	int max_power_up_step = a_device->info->max_power_up_step;
	unsigned int move_steps = a_device->info->move_steps;
	unsigned int step_delay_us = a_device->info->step_power_up_delay_us > 0 ?
		a_device->info->step_power_up_delay_us : a_device->info->move_delay_us;

	if (!a_device->ops->get_lens_hall) {
		AF_LOG_ERR("%s no hall interface configure", a_device->info->actuator_name);
		return -1;
	}
	rc = read_i2c_word_data(client, a_device->info, a_device->info->hall_reg_addr);
	if (rc < 0) {
		AF_LOG_ERR("%s read hall value failed", a_device->info->actuator_name);
		return -1;
	}
	current_pos = rc >> a_device->info->data_shift_value;
	diff_dac = target_pos - current_pos;
	nStep_count = (diff_dac < 0 ? (diff_dac*(-1)) : diff_dac) / move_steps;

	if (diff_dac >= -MIN_STEP_UP_RANGE && diff_dac <= MIN_STEP_UP_RANGE) {
		AF_LOG_INFO("%s no need to step power up", a_device->info->actuator_name);
		return 0;
	}

	if (nStep_count == 0) {
		nStep_count = 1;
		move_steps = (diff_dac < 0 ? (diff_dac*(-1)) : diff_dac);
	}

	if (max_power_up_step > 0 && nStep_count > max_power_up_step) {
		nStep_count = max_power_up_step;
		move_steps = (diff_dac < 0 ? (diff_dac*(-1)) : diff_dac) / nStep_count;
	}
	AF_LOG_INFO("%s + nStep_count:%d move_steps:%d from:%d to:%d delay_us:%d",
		a_device->info->actuator_name, nStep_count, move_steps, current_pos, target_pos, step_delay_us);
	for (i = 0; i < nStep_count; ++i) {
		current_pos += (diff_dac < 0 ? (move_steps*(-1)) : move_steps);

		rc = a_device->ops->set_position(a_device, current_pos);
		if (rc < 0) {
			AF_LOG_ERR("%s I2C failure: %d current_pos = %d",
				a_device->info->actuator_name, rc, current_pos);
			return rc;
		}
		AF_LOG_INFO("%s current_pos = %d", a_device->info->actuator_name, current_pos);

		if (a_device->ops->post_poweron_work) {
			rc = wait_event_interruptible_timeout(a_device->wait_queue,
								a_device->stop_flag, usecs_to_jiffies(step_delay_us));
			if (rc > 0) {
				AF_LOG_WARN("interrupting");
				break;
			}
		} else {
			fsleep_us(step_delay_us);
		}
	}
	AF_LOG_INFO("%s -", a_device->info->actuator_name);

	return rc;
}

void actuator_default_post_poweron_work(struct work_struct *work)
{
	struct actuator_device *a_device = container_of(work, struct actuator_device, post_poweron_work);
	int rc = 0;

	rc = actuator_default_step_power_up(a_device);
	if (rc < 0)
		AF_LOG_ERR("%s post power up fails", a_device->info->actuator_name);

}

int actuator_default_set_resume(struct actuator_device *a_device)
{
	int ret = 0;
	struct i2c_client *client = v4l2_get_subdevdata(&a_device->sd);

	ret = i2c_smbus_read_byte_data(client, a_device->info->active_reg_addr);
	if (a_device->info->active_reg_val == ret) {
		AF_LOG_INFO("%s VCM is already in active mode", a_device->info->actuator_name);
		goto SET_POS;
	}
	ret = actuator_set_current_pos_before_resume(a_device);
	if (ret >= 0)
		ret = write_i2c_reg_array(client, a_device->info, a_device->info->active_setting,
				a_device->info->active_setting_size);
	if (ret < 0) {
		AF_LOG_ERR("%s I2C failure: %d", a_device->info->actuator_name, ret);
		return ret;
	}
SET_POS:
	a_device->current_status = ACTIVE_MODE;
	AF_LOG_INFO("%s Resume VCM+, pos: %d", a_device->info->actuator_name, a_device->focus->val);
	if (a_device->ops->step_power_up) {
		if (a_device->ops->post_poweron_work)
			queue_work(system_long_wq, &a_device->post_poweron_work);
		else
			ret = a_device->ops->step_power_up(a_device);
	} else {
		ret = a_device->ops->set_position(a_device, a_device->focus->val);
	}
	if (ret < 0)
		AF_LOG_ERR("%s i2c fails ret:%d", a_device->info->actuator_name, ret);

	return ret;
}

int actuator_default_release(struct actuator_device *a_device)
{
	int rc = 0;
	struct i2c_client *client = v4l2_get_subdevdata(&a_device->sd);

	rc = write_i2c_reg_array(client, a_device->info, a_device->info->standby_setting,
			a_device->info->standby_setting_size);
	if (rc)
		AF_LOG_ERR("%s Standby VCM fails", a_device->info->actuator_name);
	AF_LOG_INFO("%s -", a_device->info->actuator_name);

	return rc;
}

static int actuator_handle_init_i2c_error_recovery(struct actuator_device *a_device)
{
	struct i2c_client *client = v4l2_get_subdevdata(&a_device->sd);
	int rc = -1, temp_use_count;
	struct regulator *af_regualtor = a_device->reg_list[VAF];

	if (af_regualtor) {
		i2c_lock_bus(client->adapter, I2C_LOCK_SEGMENT);
		temp_use_count = af_regualtor->rdev->use_count;
		af_regualtor->rdev->use_count = 0;
		rc = regulator_enable(af_regualtor);
		if (rc < 0) {
			AF_LOG_INFO("%s VAF recovery fails-", a_device->info->actuator_name);
			i2c_unlock_bus(client->adapter, I2C_LOCK_SEGMENT);
			return rc;
		}
		fsleep_us(10000);
		i2c_unlock_bus(client->adapter, I2C_LOCK_SEGMENT);
		af_regualtor->rdev->use_count = temp_use_count;
		rc = write_i2c_reg_array(client, a_device->info, a_device->info->active_setting,
				a_device->info->active_setting_size);
		if (rc < 0)
			AF_LOG_ERR("%s recovery fails use_count:%d-", a_device->info->actuator_name, temp_use_count);
		else
			AF_LOG_INFO("%s recovery success use_count:%d-", a_device->info->actuator_name, temp_use_count);
	}

	return rc;
}

int actuator_default_init(struct actuator_device *a_device)
{
	struct i2c_client *client = v4l2_get_subdevdata(&a_device->sd);
	int ret = 0;

	AF_LOG_INFO("%s +", a_device->info->actuator_name);
	client->addr = a_device->info->slave_addr >> 1;
	ret = actuator_set_current_pos_before_resume(a_device);
	if (ret >= 0)
		ret = write_i2c_reg_array(client, a_device->info, a_device->info->active_setting,
				a_device->info->active_setting_size);
	if (ret < 0) {
		AF_LOG_ERR("%s I2C failure: %d", a_device->info->actuator_name, ret);
		ret = actuator_handle_init_i2c_error_recovery(a_device);
		if (ret < 0)
			return ret;
	}
	a_device->current_status = ACTIVE_MODE;
	AF_LOG_INFO("%s -", a_device->info->actuator_name);

	return 0;
}

int actuator_default_softlanding(struct actuator_device *a_device)
{
	int ret = 0, val = 0;
	int diff_dac = 0;
	int nStep_count = 0;
	int i = 0;
	int target_pos = a_device->info->origin_focus_pos;

	if (a_device->cust_softlanding_direction == KEEP_DIRECTION) {
		AF_LOG_INFO("%s keep direction, no need do softlanding", a_device->info->actuator_name);
		return ret;
	}
	if (a_device->cust_softlanding_direction == FAR_DIRECTION)
		target_pos = a_device->info->max_focus_pos;
	diff_dac = target_pos - a_device->focus->val;
	nStep_count = (diff_dac < 0 ? (diff_dac*(-1)) : diff_dac) / a_device->info->move_steps;
	AF_LOG_INFO("%s + nStep_count:%d to %s position", a_device->info->actuator_name,
		nStep_count, target_pos == a_device->info->max_focus_pos ? "FAR" : "NEAR");
	val = a_device->focus->val;
	for (i = 0; i < nStep_count; ++i) {
		val += (diff_dac < 0 ? (a_device->info->move_steps*(-1)) : a_device->info->move_steps);

		ret = a_device->ops->set_position(a_device, val);
		if (ret < 0) {
			AF_LOG_INFO("%s I2C failure: %d i = %d", a_device->info->actuator_name, ret, i);
			return ret;
		}
		ret = wait_event_interruptible_timeout(a_device->wait_queue,
				a_device->stop_flag, msecs_to_jiffies(a_device->info->move_delay_us / 1000));
		if (ret > 0) {
			AF_LOG_INFO("%s interrupting %d", a_device->info->actuator_name, ret);
			break;
		}
	}
	// last step to target position
	if (!a_device->stop_flag && ret >= 0)
		ret = a_device->ops->set_position(a_device, target_pos);

	AF_LOG_INFO("%s-", a_device->info->actuator_name);

	return ret;
}

int actuator_default_set_phone_pose(struct actuator_device *a_device, struct acc_data_s *acc_data)
{
	int rc = 0;

	if (!acc_data) {
		AF_LOG_ERR("%s input params is NULL", a_device->info->actuator_name);
		return -1;
	}

	if (acc_data->x <= -70000)
		a_device->cust_softlanding_direction =
			a_device->info->softlanding_direction == REVERSE_DIRECTION ? FAR_DIRECTION : NEAR_DIRECTION;
	else if (acc_data->x >= 70000)
		a_device->cust_softlanding_direction =
			a_device->info->softlanding_direction == REVERSE_DIRECTION ? NEAR_DIRECTION : FAR_DIRECTION;
	else
		a_device->cust_softlanding_direction = KEEP_DIRECTION;
	AF_LOG_INFO("%s- x:%d y:%d z:%d direction:%d", a_device->info->actuator_name,
		acc_data->x, acc_data->y, acc_data->z, a_device->cust_softlanding_direction);

	return rc;
}

int actuator_default_set_ui_mode(struct actuator_device *a_device, int32_t *ui_mode)
{
	if (!ui_mode) {
		AF_LOG_ERR("%s input params is NULL", a_device->info->actuator_name);
		a_device->is_skip_standby = false;
		return -1;
	}
	if (*ui_mode == VIDEO || *ui_mode == VIDEO_PRO || *ui_mode == STAGE_VIDEO || *ui_mode == REMOSAIC)
		a_device->is_skip_standby = true;
	else
		a_device->is_skip_standby = false;

	return 0;
}

static int read_buf_from_file(const char *filename, char **buf, struct i2c_client *client)
{
	const struct firmware *fw_entry = NULL;
	int ret = request_firmware_direct(&fw_entry, filename, &client->dev);

	if(ret < 0) {
		AF_LOG_ERR("fails to load firmware %s", filename);
	} else {
		AF_LOG_INFO("success to load firmware %s size = %lu", filename, fw_entry->size);
		*buf = devm_kzalloc(&client->dev, fw_entry->size, GFP_KERNEL);
		if (*buf == NULL) {
			AF_LOG_ERR("fails to alloc buffer");
			release_firmware(fw_entry);
			return -ENOMEM;
		}
		memcpy((void *)*buf, fw_entry->data, fw_entry->size);
		release_firmware(fw_entry);
	}

	return ret;
}

struct position {
	int start;
	int end;
};

static struct position getTagValuePos(char *line)
{
	struct position  result = {0 , 0};
	int i = 0;

	for (i = 0; i < strlen(line); i++) {
		if (result.start == 0 && '>' == line[i]) {
			result.start = i + 1;
		} else if (result.start > 0 && '<' == line[i]) {
			result.end = i - 1;
			break;
		}
	}
	return result;
}

static int getTagIntValue(char *str, int size)
{
	char *p_str = str;
	int length = size;
	unsigned long res;
	char buf[24];

	if (!p_str || length <= 0)
		return 0;

	while(*p_str == ' ') {
		p_str = p_str + 1;
		length--;
	}
	if (length <= 0)
		return 0;

	if (length >= sizeof(buf))
		length = sizeof(buf) - 1;

	memcpy(buf, p_str, length);
	buf[length] = '\0';

	// Check for hex value
	if (length >= 3 && p_str[0] == '0' && (p_str[1] == 'x' || p_str[1] == 'X')) {
		if (kstrtoul(buf, 16, &res) == 0)
			return (int)res;
	} else {
		// Check for decimal value
		if (kstrtoul(buf, 10, &res) == 0)
			return (int)res;
	}

	return 0;
}

static enum camera_power_seq_type get_power_seq_by_name(const char *name)
{
	enum camera_power_seq_type type = VMAX;

	if (!strcmp("VIO", name))
		type = VIO;
	else if (!strcmp("VAF", name))
		type = VAF;
	else if (!strcmp("VIN", name))
		type = VIN;
	else if (!strcmp("VDD", name))
		type = VDD;
	else if (!strcmp("VDD1", name))
		type = VDD1;
	else if (!strcmp("VANA", name))
		type = VANA;
	else if (!strcmp("VDIG", name))
		type = VDIG;

	return type;
}

static int getPowerSequence(struct i2c_client *client, char *line, int size, struct power_configure **power_seq)
{
	int power_seq_size = 0, i = 0, rc = 0;
	char temp[256];
	char *token = NULL, *token1 = NULL, *p_temp = NULL;
	int data_size = 0;
	struct power_configure seq = {0};
	int data_count = 0;
	struct power_configure *p_config = NULL;

	if (size >= 256 || size < 0)
		return -1;
	memcpy(temp, line, size);
	temp[size] = '\0';
	for (i = 0; i < size; i++) {
		if (temp[i] == ';')
			power_seq_size++;
	}
	AF_LOG_INFO("power_seq_size:%d temp:%s", power_seq_size, temp);
	if (power_seq_size == 0)
		return -1;
	*power_seq = devm_kzalloc(&client->dev, power_seq_size * sizeof(struct power_configure), GFP_KERNEL);
	if (*power_seq == NULL)
		return -1;
	p_config = *power_seq;
	p_temp = temp;
	while ((token = strsep(&p_temp, ";")) != NULL) {
		data_size = 0;
		for (i = 0; i < strlen(token); i++) {
			if (token[i] == ',')
				data_size++;
		}
		if (data_size == 0)
			continue;
		if (data_size != 1 && data_size != 3) {
			rc = -1;
			goto PARSE_ERR;
		}
		data_count = 0;
		seq.min_voltage = 0;
		seq.max_voltage = 0;
		while((token1 = strsep(&token, ",")) != NULL) {
			data_count++;
			if (data_count == 1) {
				seq.type = get_power_seq_by_name(token1);
				if (seq.type == VMAX) {
					rc = -1;
					goto PARSE_ERR;
				}
			} else if (data_count == 2) {
				seq.delay_us = getTagIntValue(token1, strlen(token1));
			} else if (data_count == 3) {
				seq.min_voltage = getTagIntValue(token1, strlen(token1));
			} else if (data_count == 4) {
				seq.max_voltage = getTagIntValue(token1, strlen(token1));
			}
		}
		p_config->type = seq.type;
		p_config->delay_us = seq.delay_us;
		p_config->min_voltage = seq.min_voltage;
		p_config->max_voltage = seq.max_voltage;
		AF_LOG_INFO("type = %d delay_us = %lu min_voltage = %d max_voltage = %d", seq.type,
			seq.delay_us, seq.min_voltage, seq.max_voltage);
		p_config = p_config + 1;
	}

	return power_seq_size;
PARSE_ERR:
	if (*power_seq != NULL) {
		devm_kfree(&client->dev, *power_seq);
		*power_seq = NULL;
	}
	return rc;
}

#define MAX_REG_SETTING_SIZE 1024

static int get_reg_array(struct i2c_client *client, char *line, int size, struct i2c_reg_array **reg_array)
{
	int reg_seq_size = 0, i = 0, rc = 0;
	char temp[MAX_REG_SETTING_SIZE];
	char *token = NULL, *token1 = NULL, *p_temp = NULL;
	int data_size = 0;
	struct i2c_reg_array seq = {0};
	int data_count = 0;
	struct i2c_reg_array *p_config = NULL;

	if (size >= MAX_REG_SETTING_SIZE || size < 0) {
		AF_LOG_WARN("size:%d over %d", size, MAX_REG_SETTING_SIZE);
		return -1;
	}
	memcpy(temp, line, size);
	temp[size] = '\0';
	for (i = 0; i < size; i++) {
		if (temp[i] == ';')
			reg_seq_size++;
	}
	AF_LOG_INFO("reg_seq_size:%d temp:%s", reg_seq_size, temp);
	if (reg_seq_size == 0)
		return -1;
	*reg_array = devm_kzalloc(&client->dev, reg_seq_size * sizeof(struct i2c_reg_array), GFP_KERNEL);
	if (*reg_array == NULL)
		return -1;
	p_config = *reg_array;
	p_temp = temp;
	while ((token = strsep(&p_temp, ";")) != NULL) {
		data_size = 0;
		for (i = 0; i < strlen(token); i++) {
			if (token[i] == ',')
				data_size++;
		}
		if (data_size == 0)
			continue;
		if (data_size != 1 && data_size != 2) {
			rc = -1;
			goto PARSE_ERR;
		}
		data_count = 0;
		seq.delay_us = 0;
		while((token1 = strsep(&token, ",")) != NULL) {
			data_count++;
			if (data_count == 1)
				seq.reg_addr = getTagIntValue(token1, strlen(token1));
			else if (data_count == 2)
				seq.reg_value = getTagIntValue(token1, strlen(token1));
			else if (data_count == 3)
				seq.delay_us = getTagIntValue(token1, strlen(token1));

		}
		p_config->reg_addr = seq.reg_addr;
		p_config->reg_value = seq.reg_value;
		p_config->delay_us = seq.delay_us;
		AF_LOG_DEBUG("reg_addr = 0x%04X reg_value = 0x%04X delay_us = %lu",
			seq.reg_addr, seq.reg_value, seq.delay_us);
		p_config = p_config + 1;
	}

	return reg_seq_size;
PARSE_ERR:
	if (*reg_array != NULL) {
		devm_kfree(&client->dev, *reg_array);
		*reg_array = NULL;
	}
	return rc;
}

static int cam_actuator_parse_line(struct i2c_client *client,
	char *line, struct actuator_info *info, struct actuator_ops  *ops)
{
	int rc = 0;
	int size = 0;
	char *val_pos = NULL;
	struct position pos = getTagValuePos(line);

	size = pos.end - pos.start + 1;
	if (pos.start == 0 ||  size <= 0)
		return 0;
	val_pos =  line + pos.start;
	if (!info->actuator_name[0] && strstr(line, "<actutor_name>")) {
		size_t dest_cap = sizeof(info->actuator_name);

		if (size >= dest_cap)
			size = dest_cap - 1;
		memcpy(info->actuator_name, val_pos, size);
		info->actuator_name[size] = '\0';
		AF_LOG_INFO("actuator_name:%s", info->actuator_name);
	} else if (!info->slave_addr && strstr(line, "<slave_addr>")) {
		info->slave_addr = getTagIntValue(val_pos, size);
		AF_LOG_INFO("slave_addr:0x%02X", info->slave_addr);
	} else if (!info->af_id_addr && strstr(line, "<af_id_addr>")) {
		info->af_id_addr = getTagIntValue(val_pos, size);
		AF_LOG_INFO("af_id_addr:0x%02X", info->af_id_addr);
	} else if (!info->af_id && strstr(line, "<af_id>")) {
		info->af_id = getTagIntValue(val_pos, size);
		AF_LOG_INFO("af_id:0x%02X", info->af_id);
	} else if(!info->dac_reg_addr && strstr(line, "<dac_reg_addr>")) {
		info->dac_reg_addr = getTagIntValue(val_pos, size);
		AF_LOG_INFO("dac_reg_addr:0x%02X", info->dac_reg_addr);
	} else if (!info->data_shift_value && strstr(line, "<data_shift_value>")) {
		info->data_shift_value = getTagIntValue(val_pos, size);
		AF_LOG_INFO("data_shift_value:%d", info->data_shift_value);
	} else if (!info->max_focus_pos && strstr(line, "<max_focus_pos>")) {
		info->max_focus_pos = getTagIntValue(val_pos, size);
		AF_LOG_INFO("max_focus_pos:%d", info->max_focus_pos);
	} else if (!info->origin_focus_pos && strstr(line, "<origin_focus_pos>")) {
		info->origin_focus_pos = getTagIntValue(val_pos, size);
		AF_LOG_INFO("origin_focus_pos:%d", info->origin_focus_pos);
	} else if (!info->focus_step && strstr(line, "<focus_step>")) {
		info->focus_step = getTagIntValue(val_pos, size);
		AF_LOG_INFO("focus_step:%d", info->focus_step);
	} else if (!info->move_steps && strstr(line, "<move_steps>")) {
		info->move_steps = getTagIntValue(val_pos, size);
		AF_LOG_INFO("move_steps:%d", info->move_steps);
	} else if (!info->move_delay_us && strstr(line, "<move_delay_us>")) {
		info->move_delay_us = getTagIntValue(val_pos, size);
		AF_LOG_INFO("move_delay_us:%d", info->move_delay_us);
	} else if (!info->hold_name[0] && strstr(line, "<hold_name>")) {
		size_t dest_cap = sizeof(info->hold_name);

		if (size >= dest_cap)
			size = dest_cap - 1;
		memcpy(info->hold_name, val_pos, size);
		info->hold_name[size] = '\0';
		AF_LOG_INFO("hold_name:%s", info->hold_name);
	} else if (!info->hold_dac_value && strstr(line, "<hold_dac_value>")) {
		info->hold_dac_value = getTagIntValue(val_pos, size);
		AF_LOG_INFO("hold_dac_value:%d", info->hold_dac_value);
	} else if (!info->active_reg_addr && strstr(line, "<active_reg_addr>")) {
		info->active_reg_addr = getTagIntValue(val_pos, size);
		AF_LOG_INFO("active_reg_addr:0x%02X", info->active_reg_addr);
	} else if (!info->active_reg_val && strstr(line, "<active_reg_val>")) {
		info->active_reg_val = getTagIntValue(val_pos, size);
		AF_LOG_INFO("active_reg_val:0x%02X", info->active_reg_val);
	} else if (!info->active_setting_size && strstr(line, "<active_setting>")) {
		rc = get_reg_array(client, val_pos, size, &info->active_setting);
		if (rc > 0)
			info->active_setting_size = rc;
		else
			return -1;
	} else if (!info->standby_setting_size && strstr(line, "<standby_setting>")) {
		rc = get_reg_array(client, val_pos, size, &info->standby_setting);
		if (rc > 0)
			info->standby_setting_size = rc;
		else
			return -1;
	} else if (!info->max_power_up_step && strstr(line, "<max_power_up_step>")) {
		info->max_power_up_step = getTagIntValue(val_pos, size);
		AF_LOG_INFO("max_power_up_step:%d", info->max_power_up_step);
	} else if (!info->step_power_up_delay_us && strstr(line, "<step_power_up_delay_us>")) {
		info->step_power_up_delay_us = getTagIntValue(val_pos, size);
		AF_LOG_INFO("step_power_up_delay_us:%d", info->step_power_up_delay_us);
	} else if (!info->hall_reg_addr && strstr(line, "<hall_reg_addr>")) {
		info->hall_reg_addr = getTagIntValue(val_pos, size);
		AF_LOG_INFO("hall_reg_addr:0x%02x", info->hall_reg_addr);
	} else if (!info->softlanding_direction && strstr(line, "<softlanding_direction>")) {
		info->softlanding_direction = strstr(val_pos, "REVERSE") ? REVERSE_DIRECTION : NORMAL_DIRECTION;
		AF_LOG_INFO("softlanding_direction:%d", info->softlanding_direction);
	} else if (!info->power_on_seq_size && strstr(line, "<power_on_seq>")) {
		rc = getPowerSequence(client, val_pos, size, &info->power_on_seq);
		if (rc > 0)
			info->power_on_seq_size = rc;
		else
			return -1;
	} else if (!info->power_off_seq_size && strstr(line, "<power_off_seq>")) {
		rc = getPowerSequence(client, val_pos, size, &info->power_off_seq);
		if (rc > 0)
			info->power_off_seq_size = rc;
		else
			return -1;
	} else if (!ops->post_poweron_work && strstr(line, "<post_poweron_work>")) {
		rc = getTagIntValue(val_pos, size);
		if (rc == 1)
			ops->post_poweron_work = actuator_default_post_poweron_work;
	} else if (!ops->boot_poweron && strstr(line, "<boot_poweron>")) {
		rc = getTagIntValue(val_pos, size);
		AF_LOG_INFO("boot_poweron:%d", rc);
	} else if (!ops->get_lens_hall && strstr(line, "<get_lens_hall>")) {
		rc = getTagIntValue(val_pos, size);
		if (rc == 1)
			ops->get_lens_hall = actuator_default_get_hall_data;
		AF_LOG_INFO("get_lens_hall:%d", rc);
	} else if (!ops->set_sensormode && strstr(line, "<set_sensormode>")) {
		rc = getTagIntValue(val_pos, size);
		AF_LOG_INFO("set_sensormode:%d", rc);
	} else if (!ops->set_phone_pose && strstr(line, "<set_phone_pose>")) {
		rc = getTagIntValue(val_pos, size);
		if (rc == 1)
			ops->set_phone_pose = actuator_default_set_phone_pose;
		AF_LOG_INFO("set_phone_pose:%d", rc);
	} else if (!ops->set_ui_mode && strstr(line, "<set_ui_mode>")) {
		rc = getTagIntValue(val_pos, size);
		if (rc == 1)
			ops->set_ui_mode = actuator_default_set_ui_mode;
		AF_LOG_INFO("set_ui_mode:%d", rc);
	} else if (!ops->soft_landing && strstr(line, "<soft_landing>")) {
		rc = getTagIntValue(val_pos, size);
		if (rc == 1)
			ops->soft_landing = actuator_default_softlanding;
		AF_LOG_INFO("soft_landing:%d", rc);
	} else if (!ops->set_standby && strstr(line, "<enable_standby>")) {
		rc = getTagIntValue(val_pos, size);
		if (rc == 1) {
			ops->set_standby = actuator_default_set_standby;
			ops->set_resume = actuator_default_set_resume;
		}
		AF_LOG_INFO("enable_standby:%d", rc);
	} else if (!ops->step_power_up && strstr(line, "<step_power_up>")) {
		rc = getTagIntValue(val_pos, size);
		if (rc == 1)
			ops->step_power_up = actuator_default_step_power_up;
		AF_LOG_INFO("step_power_up:%d", rc);
	} else if (!ops->poweroff_work && strstr(line, "<poweroff_work>")) {
		rc = getTagIntValue(val_pos, size);
		if (rc == 1)
			ops->poweroff_work = actuator_default_poweroff_work;
		AF_LOG_INFO("poweroff_work:%d", rc);
	} else if (!ops->standby_work && strstr(line, "<standby_work>")) {
		rc = getTagIntValue(val_pos, size);
		if (rc == 1)
			ops->standby_work = actuator_default_standby_work;
		AF_LOG_INFO("standby_work:%d", rc);
	} else if (!info->enable_i2c_seq_lock && strstr(line, "<enable_i2c_seq_lock>")) {
		info->enable_i2c_seq_lock = getTagIntValue(val_pos, size) == 1 ? true : false;
		AF_LOG_INFO("enable_i2c_seq_lock:%d", info->enable_i2c_seq_lock);
	} else if (!info->firmware_update_setting_size && strstr(line, "<firmware_update_setting>")) {
		rc = get_reg_array(client, val_pos, size, &info->firmware_update_setting);
		if (rc > 0)
			info->firmware_update_setting_size = rc;
		else
			return -1;
	} else if (!info->firmware_check_setting_size && strstr(line, "<firmware_check_setting>")) {
		rc = get_reg_array(client, val_pos, size, &info->firmware_check_setting);
		if (rc > 0) {
			info->firmware_check_setting_size = rc;
			ops->boot_poweron = actuator_default_boot_poweron;
		} else {
			return -1;
		}
	} else if(!info->firmware_check_start_addr && strstr(line, "<firmware_check_start_addr>")) {
		info->firmware_check_start_addr = getTagIntValue(val_pos, size);
		AF_LOG_INFO("firmware_check_start_addr:0x%02X", info->firmware_check_start_addr);
	} else if(!info->firmware_check_end_addr && strstr(line, "<firmware_check_end_addr>")) {
		info->firmware_check_end_addr = getTagIntValue(val_pos, size);
		AF_LOG_INFO("firmware_check_end_addr:0x%02X", info->firmware_check_end_addr);
	} else if(!info->reg_addr_type && strstr(line, "<reg_addr_type>")) {
		if (strstr(line, "WORD") || strstr(line, "word"))
			info->reg_addr_type = REG_TYPE_WORD;
		AF_LOG_INFO("reg_addr_type:%d", info->reg_addr_type);
	} else if(!info->reg_data_type && strstr(line, "<reg_data_type>")) {
		if (strstr(line, "WORD") || strstr(line, "word"))
			info->reg_data_type = REG_TYPE_WORD;
		AF_LOG_INFO("reg_data_type:%d", info->reg_data_type);
	} else if(!info->is_ignore_firmware_update && strstr(line, "<is_ignore_firmware_update>")) {
		info->is_ignore_firmware_update = getTagIntValue(val_pos, size);
		AF_LOG_INFO("is_ignore_firmware_update:%d", info->is_ignore_firmware_update);
	} else if (!info->vcm_bits && strstr(line, "<vcm_bits>")) {
		info->vcm_bits = getTagIntValue(val_pos, size);
		AF_LOG_INFO("vcm_bits:%d", info->vcm_bits);
	} else if (!info->af_calib_bits && strstr(line, "<af_calib_bits>")) {
		info->af_calib_bits = getTagIntValue(val_pos, size);
		AF_LOG_INFO("af_calib_bits:%d", info->af_calib_bits);
	} else {
		AF_LOG_INFO("line:%s", line);
	}

	return rc;
}
static int cam_actuator_get_configure(struct i2c_client *client,
	const char *filename, struct actuator_info *info, struct actuator_ops  *ops)
{
	int rc = 0;
	char *buf = NULL, *line = NULL, *rest;

	rc = read_buf_from_file(filename, &buf, client);
	if (rc < 0 || !buf) {
		if (buf)
			devm_kfree(&client->dev, buf);
		return rc;
	}
	rest = buf;
	while ((line = strsep(&rest, "\n")) != NULL) {
		rc = cam_actuator_parse_line(client, line, info, ops);
		if (rc < 0)
			break;
	}
	devm_kfree(&client->dev, buf);
	return rc;
}

#define OF_FIRMWARE_NAMES_MAXCNT 3
static int vcm_core_default_probe(struct i2c_client *client)
{
	int ret = 0;
	struct actuator_info *info = NULL;
	struct actuator_ops  *ops = NULL;
	const char *of_firmware_names[OF_FIRMWARE_NAMES_MAXCNT];
	int of_firmware_names_cnt, i;

	AF_LOG_INFO("+");
	of_firmware_names_cnt = of_property_read_string_array(client->dev.of_node,
		"firmwares", of_firmware_names, ARRAY_SIZE(of_firmware_names));
	if (of_firmware_names_cnt <= 0) {
		AF_LOG_ERR("firmwares is not configure!");
		return -EINVAL;
	}
	info = devm_kzalloc(&client->dev, sizeof(struct actuator_info), GFP_KERNEL);
	ops = devm_kzalloc(&client->dev, sizeof(struct actuator_ops), GFP_KERNEL);
	if (info == NULL || ops == NULL) {
		AF_LOG_ERR("alloc info buffer fails!");
		return -ENOMEM;
	}
	for (i = 0; i < of_firmware_names_cnt; i++) {
		ops->set_position = actuator_default_set_position;
		ops->power_on = actuator_default_poweron;
		ops->power_off = _actuator_default_poweroff;
		ops->release = actuator_default_release;
		ops->power_off_work = actuator_default_poweroff;
		ops->set_standby = NULL;
		ops->set_resume = NULL;
		ops->set_sensormode = NULL;
		ops->set_phone_pose = NULL;
		ops->init = actuator_default_init;
		ops->standby_work = NULL;
		ops->poweroff_work = NULL;
		ops->stop_background_works = actuator_stop_background_works;
		ops->soft_landing = NULL;
		ops->post_poweron_work = NULL;
		ops->boot_poweron = NULL;
		ops->get_lens_hall = NULL;
		ops->step_power_up = NULL;
		ops->set_ui_mode = NULL;
		if (i == of_firmware_names_cnt - 1)
			info->is_last_probe_af = true;
		ret = cam_actuator_get_configure(client, of_firmware_names[i], info, ops);
		if (ret >= 0) {
			AF_LOG_INFO("+ %s 0x%02x", info->actuator_name, info->slave_addr);
		} else {
			AF_LOG_ERR("parse configure:%s fails", of_firmware_names[i]);
			if (info->is_last_probe_af)
				info->is_probe_err = true;
			else
				return ret;
		}
		if (!ops->get_lens_hall) {
			ops->soft_landing = NULL;
			ops->post_poweron_work = NULL;
			ops->step_power_up = NULL;
		}
		if (!ops->soft_landing)
			ops->standby_work = NULL;
		if (!info->firmware_update_setting_size) {
			info->firmware_check_start_addr = 0x00;
			info->firmware_check_end_addr = 0x00;
		}
		if (!ops->poweroff_work)
			ops->power_off_work = NULL;
		if (strstr(info->actuator_name, "dw9827c"))
			info->is_set_hall_value_before_active = true;
		ret = actuator_probe(client, ops, info);
		if (ret < 0) {
			AF_LOG_ERR("%s probe fails-", info->actuator_name);
			if (info->power_on_seq)
				devm_kfree(&client->dev, info->power_on_seq);
			if (info->power_off_seq)
				devm_kfree(&client->dev, info->power_off_seq);
			if (info->active_setting)
				devm_kfree(&client->dev, info->active_setting);
			if (info->standby_setting)
				devm_kfree(&client->dev, info->standby_setting);
			if (info->firmware_update_setting)
				devm_kfree(&client->dev, info->firmware_update_setting);
			if (info->firmware_check_setting)
				devm_kfree(&client->dev, info->firmware_check_setting);
			memset(info, 0, sizeof(struct actuator_info));
			memset(ops, 0, sizeof(struct actuator_ops));
			continue;
		}
		AF_LOG_INFO("%s probe success-", info->actuator_name);
		break;
	}
	return ret;
}

static const struct i2c_device_id vcm_core_id_table[] = {
	{ VCM_CORE_NAME, 0 },
	{ },
};
MODULE_DEVICE_TABLE(i2c, vcm_core_id_table);

static const struct of_device_id vcm_core_of_table[] = {
	{ .compatible = "mediatek,"VCM_CORE_NAME },
	{ },
};
MODULE_DEVICE_TABLE(of, vcm_core_of_table);

static struct i2c_driver vcm_core_i2c_driver = {
	.driver = {
		.name = VCM_CORE_NAME,
		.of_match_table = vcm_core_of_table,
	},
	.probe  = vcm_core_default_probe,
	.remove = vcm_core_remove,
	.id_table = vcm_core_id_table,
};

module_i2c_driver(vcm_core_i2c_driver);
MODULE_AUTHOR("Po-Hao Huang <Po-Hao.Huang@mediatek.com>");
MODULE_DESCRIPTION("VCM_CORE VCM driver");
MODULE_LICENSE("GPL");
