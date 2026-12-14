// SPDX-License-Identifier: GPL-2.0
// Copyright (C) 2024 Mediatek Inc.
// Copyright (C) 2024 Richtek Technology Corp.
// Author: ChiYuan Huang <cy_huang@richtek.com>

#include <linux/bitops.h>
#include <linux/kernel.h>
#include <linux/mod_devicetable.h>
#include <linux/module.h>
#include <linux/nvmem-provider.h>
#include <linux/platform_device.h>
#include <linux/regmap.h>

/* Dummy REG for enter test mode */
#define MT6379_REG_DUMMY_TM			0xFF
#define MT6379_EFUSE_TM_MASK			BIT(3)

#define MT6379_REG_TIMESTAMP			0xFE
#define MT6379_MASK_TIMESTAMP			GENMASK(3, 0)

enum {
	MT6379_CELL_TIMESTAMP,
	MT6379_MAX_CELL,
};

struct mt6379_efuse_data {
	struct device *dev;
	struct regmap *regmap;
	struct nvmem_config cfg;
};

static int mt6379_efuse_enable_tm(struct mt6379_efuse_data *data, bool en)
{
	return regmap_update_bits(data->regmap, MT6379_REG_DUMMY_TM, MT6379_EFUSE_TM_MASK,
				  en ? 0xFF : 0);
}

static int mt6379_efuse_read(void *priv, unsigned int offset, void *val, size_t bytes)
{
	struct mt6379_efuse_data *data = priv;
	unsigned int i, vidx, rdata = 0;
	int ret = 0;


	if (offset >= MT6379_MAX_CELL)
		return -EINVAL;

	for (i = offset, vidx = 0; vidx < bytes && i < MT6379_MAX_CELL; i++, vidx++) {
		switch (i) {
		case MT6379_CELL_TIMESTAMP:
			ret = mt6379_efuse_enable_tm(data, true);
			ret |= regmap_read(data->regmap, MT6379_REG_TIMESTAMP, &rdata);
			ret |= mt6379_efuse_enable_tm(data, false);
			rdata &= MT6379_MASK_TIMESTAMP;
			break;
		default:
			break;
		}

		if (ret) {
			dev_err(data->dev, "Failed to read cell %d\n", i);
			return ret;
		}
		*((u8 *)val + vidx) = rdata;
		dev_info(data->dev, "%s: cell[%d] = %d\n", __func__, i, rdata);
	}

	return 0;
}

static int mt6379_efuse_write(void *priv, unsigned int offset, void *val, size_t bytes)
{
	struct mt6379_efuse_data *data = priv;
	unsigned int i, vidx, wval = 0;
	int ret;

	if (offset >= MT6379_MAX_CELL)
		return -EINVAL;

	for (i = offset, vidx = 0; vidx < bytes && i < MT6379_MAX_CELL; i++, vidx++) {
		switch (i) {
		case MT6379_CELL_TIMESTAMP:
			wval = *((u8 *)val + vidx);
			ret = mt6379_efuse_enable_tm(data, true);
			ret |= regmap_update_bits(data->regmap, MT6379_REG_TIMESTAMP,
						 MT6379_MASK_TIMESTAMP, wval);
			ret |= mt6379_efuse_enable_tm(data, false);
			break;
		default:
			break;
		}

		if (ret) {
			dev_err(data->dev, "Failed to write cell %d\n", i);
			return ret;
		}
		dev_info(data->dev, "%s: cell[%d] = 0x%02x\n", __func__, i, wval);
	}

	return 0;
}

static int mt6379_efuse_probe(struct platform_device *pdev)
{
	struct mt6379_efuse_data *data;
	struct device *dev = &pdev->dev;
	struct nvmem_device *nvmem;

	data = devm_kzalloc(dev, sizeof(*data), GFP_KERNEL);
	if (!data)
		return -ENOMEM;

	data->dev = dev;

	data->regmap = dev_get_regmap(dev->parent, NULL);
	if (!data->regmap)
		return dev_err_probe(dev, -EINVAL, "Failed to init regmap\n");

	data->cfg.dev = dev;
	data->cfg.size = MT6379_MAX_CELL;
	data->cfg.priv = data;
	data->cfg.ignore_wp = true;
	data->cfg.owner = THIS_MODULE;
	data->cfg.name = dev_name(dev);
	data->cfg.id = NVMEM_DEVID_NONE;
	data->cfg.reg_read = mt6379_efuse_read;
	data->cfg.reg_write = mt6379_efuse_write;
	data->cfg.add_legacy_fixed_of_cells = true;

	nvmem = devm_nvmem_register(dev, &data->cfg);
	if (IS_ERR(nvmem))
		return dev_err_probe(dev, PTR_ERR(nvmem), "Failed to register nvmem device\n");

	return 0;
}

static const struct of_device_id mt6379_efuse_dev_match_table[] = {
	{ .compatible = "mediatek,mt6379-efuse" },
	{}
};
MODULE_DEVICE_TABLE(of, mt6379_efuse_dev_match_table);

static struct platform_driver mt6379_efuse_driver = {
	.driver = {
		.name = "mt6379-efuse",
		.of_match_table = mt6379_efuse_dev_match_table,
	},
	.probe = mt6379_efuse_probe,
};
module_platform_driver(mt6379_efuse_driver);

MODULE_AUTHOR("ChiYuan Huang <cy_huang@richtek.com>");
MODULE_DESCRIPTION("Mediatek MT6379 EFUSE nvmem driver");
MODULE_LICENSE("GPL");
