/* SPDX-License-Identifier: GPL-2.0
 *
 * Copyright (c) 2024 MediaTek Inc.
 */

#define LP8556_ADDR 0x2c
#define SY7758_ADDR 0x2e

struct backlight_setting_table {
	unsigned char cmd;
	unsigned char data;
};

struct backlight_i2c {
	struct i2c_client *i2c;
	struct list_head list;
	struct backlight_setting_table *table;
	unsigned int table_size;
};

extern void panel_backlight_on(struct gpio_desc *bl_gpio);
