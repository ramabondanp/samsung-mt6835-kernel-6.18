// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#include <linux/i2c.h>
#include <linux/uaccess.h>
#include <linux/delay.h>
#include <linux/kobject.h>
#include <linux/platform_device.h>
#include <linux/atomic.h>
#include <linux/of.h>
#include <linux/module.h>
#include <linux/gpio/consumer.h>
#include <linux/delay.h>

#include "panel_backlight.h"

static LIST_HEAD(backlight_list);
static DEFINE_MUTEX(backlight_i2c_access);

static struct backlight_setting_table lp8556_bled_on_settings[] = {
	{.cmd = 0x01, .data = 0x81},
	{.cmd = 0xA2, .data = 0x20},
	{.cmd = 0xA0, .data = 0x00},
	{.cmd = 0xA1, .data = 0xBE},
	{.cmd = 0x16, .data = 0x0F},
	{.cmd = 0xA9, .data = 0x80},
	{.cmd = 0xA2, .data = 0x28},
};

struct backlight_setting_table sy7758_bled_on_settings[] = {
	{.cmd = 0x01, .data = 0x81},
	{.cmd = 0xA2, .data = 0x20},
	{.cmd = 0xA0, .data = 0x00},
	{.cmd = 0xA1, .data = 0xBE},
	{.cmd = 0x16, .data = 0x0F},
	{.cmd = 0xA9, .data = 0x80},
	{.cmd = 0xA2, .data = 0x28},
};

bool backlight_write_byte(struct i2c_client *client, unsigned char cmd,
			  unsigned char writeData)
{
	char write_data[2] = { 0 };
	int ret = 0;

	if (!client)
		return false;

	pr_notice("[KE/BACKLIGHT] %s\n", __func__);

	mutex_lock(&backlight_i2c_access);

	write_data[0] = cmd;
	write_data[1] = writeData;
	ret = i2c_master_send(client, write_data, 2);
	if (ret < 0) {
		mutex_unlock(&backlight_i2c_access);
		pr_info("[BACKLIGHT] I2C write fail!!!\n");
		return false;
	}

	mutex_unlock(&backlight_i2c_access);

	return true;
}

static struct backlight_i2c *backlight_kzalloc_init(struct i2c_client *client)
{
	struct backlight_i2c *backlight = NULL;

	backlight = devm_kzalloc(&client->dev, sizeof(struct backlight_i2c),
				 GFP_KERNEL);
	if (backlight == NULL)
		return backlight;

	memset(backlight, 0, sizeof(struct backlight_i2c));
	backlight->i2c = client;
	switch (client->addr) {
	case LP8556_ADDR:
		backlight->table = lp8556_bled_on_settings;
		backlight->table_size = ARRAY_SIZE(lp8556_bled_on_settings);
		break;

	case SY7758_ADDR:
		backlight->table = sy7758_bled_on_settings;
		backlight->table_size = ARRAY_SIZE(sy7758_bled_on_settings);
		break;
	default:
		pr_info("[KE/BACKLIGHT] No match backlight ic\n");
		devm_kfree(&client->dev, backlight);
		backlight = NULL;
		break;
	}
	pr_notice("[KE/BACKLIGHT] %s backlight devm_kzalloc and init down\n",
		  backlight->i2c->name);

	return backlight;
}

static int backlight_driver_probe(struct i2c_client *client)
{
	int err = -EINVAL;
	struct backlight_i2c *backlight = NULL;

	pr_notice("[KE/BACKLIGHT] name=%s addr=0x%x\n", client->name,
		  client->addr);

	backlight = backlight_kzalloc_init(client);
	if (!backlight) {
		err = -EINVAL;
		goto exit;
	}
	i2c_set_clientdata(client, backlight);

	/*add device to total list */
	mutex_lock(&backlight_i2c_access);
	list_add(&backlight->list, &backlight_list);
	mutex_unlock(&backlight_i2c_access);

	return 0;
exit:
	return err;
}

static void backlight_driver_remove(struct i2c_client *client)
{
	struct backlight_i2c *backlight = i2c_get_clientdata(client);

	pr_notice("[KE/BACKLIGHT] %s\n", __func__);

	mutex_lock(&backlight_i2c_access);
	list_del(&backlight->list);
	mutex_unlock(&backlight_i2c_access);

	if (backlight) {
		devm_kfree(&client->dev, backlight);
		backlight = NULL;
	}
	i2c_unregister_device(client);
}

void panel_backlight_on(struct gpio_desc *bl_gpio)
{
	bool ret = false;
	unsigned int i = 0;
	struct list_head *pos = NULL;
	struct backlight_i2c *backlight = NULL;

	gpiod_set_value(bl_gpio, 1);
	mdelay(1);

	list_for_each (pos, &backlight_list) {
		backlight = list_entry(pos, struct backlight_i2c, list);
		if (backlight == NULL) {
			pr_info("struct backlight not ready");
			return;
		}

		for (i = 0; i < backlight->table_size; i++) {
			ret = backlight_write_byte(backlight->i2c,
						   backlight->table[i].cmd,
						   backlight->table[i].data);
			if (ret == false) {
				pr_info("%s backlight_on fail,no match\n",
				       backlight->i2c->name);
				break;
			}
		}

		if (ret == true) {
			pr_notice("%s backlight_on success\n",
				  backlight->i2c->name);
		}
	}
}
EXPORT_SYMBOL(panel_backlight_on);

static const struct of_device_id backlight_id[] = {
	{ .compatible = "sy7758_0" },
	{ .compatible = "sy7758_1" },
	{ .compatible = "sy7758" },
	{ .compatible = "lp8556" },
	{},
};
MODULE_DEVICE_TABLE(of, backlight_id);

static struct i2c_driver backlight_driver = {
	.driver = {
		.owner = THIS_MODULE,
		.name = "backlight",
		.of_match_table = of_match_ptr(backlight_id),
	},
	.probe = backlight_driver_probe,
	.remove = backlight_driver_remove,
};

static int __init backlight_init(void)
{
	pr_notice("[KE/BACKLIGHT] %s\n", __func__);

	if (i2c_add_driver(&backlight_driver) != 0)
		pr_info("[KE/BACKLIGHT] failed to register backlight driver.\n");
	else
		pr_notice(
			"[KE/BACKLIGHT] Success to register backlight driver.\n");

	return 0;
}

static void __exit backlight_exit(void)
{
	i2c_del_driver(&backlight_driver);
}

module_init(backlight_init);
module_exit(backlight_exit);
MODULE_LICENSE("GPL");
