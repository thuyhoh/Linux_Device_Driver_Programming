#include <linux/delay.h>
#include <linux/device.h>
#include <linux/err.h>
#include <linux/errno.h>
#include <linux/gpio/consumer.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/mod_devicetable.h>
#include <linux/of.h>
#include <linux/slab.h>
#include <linux/spi/spi.h>

#include "ili9341.h"
#include "ili9341_sysfs.h"
#include "ili9341_chrdev.h"


static int ili9341_probe(struct spi_device *spi)
{
	struct ili9341_priv *priv;
	int ret;

	priv = devm_kzalloc(&spi->dev, sizeof(*priv), GFP_KERNEL);
	if (!priv)
		return -ENOMEM;

	priv->spi = spi;
	spi_set_drvdata(spi, priv);
	mutex_init(&priv->io_lock);

	/* Select mode 0 while preserving other Device Tree mode flags. */
	spi->mode &= ~(SPI_CPOL | SPI_CPHA);
	spi->bits_per_word = 8;

	ret = spi_setup(spi);
	if (ret) {
		dev_err(&spi->dev, "spi_setup failed: %d\n", ret);
		return ret;
	}

	priv->dc = devm_gpiod_get(&spi->dev, "dc", GPIOD_OUT_LOW);
	if (IS_ERR(priv->dc)) {
		ret = PTR_ERR(priv->dc);
		if (ret != -EPROBE_DEFER)
			dev_err(&spi->dev, "failed to get dc GPIO: %d\n", ret);
		return ret;
	}

	/* Logical LOW means reset is initially released for ACTIVE_LOW. */
	priv->reset = devm_gpiod_get_optional(&spi->dev, "reset",
					    GPIOD_OUT_LOW);
	if (IS_ERR(priv->reset)) {
		ret = PTR_ERR(priv->reset);
		if (ret != -EPROBE_DEFER)
			dev_err(&spi->dev, "failed to get reset GPIO: %d\n", ret);
		return ret;
	}

	ret = ili9341_hw_init(priv);
	if (ret) {
		dev_err(&spi->dev, "failed to initialize ILI9341: %d\n", ret);
		return ret;
	}

	dev_info(&spi->dev, "Test\n");
	ili9341_fill_color_rgb565(priv, 0xF800); /* Red */
	msleep(500);
	ili9341_fill_color_rgb565(priv, 0x07E0); /* Green */
	msleep(500);
	ili9341_fill_color_rgb565(priv, 0x001F); /* Blue */
	msleep(500);
	ili9341_fill_color_rgb565(priv, 0xFFFF); /* White */

	priv->bg_color = 0xFFFF; /* White */

	ret = ili9341_sysfs_init(priv);
	if (ret) {
		dev_err(&spi->dev, "failed to create sysfs entries: %d\n", ret);
		return ret;
	}

	ret = ili9341_chrdev_init(priv);
	if (ret) {
		dev_err(&spi->dev, "failed to register misc device: %d\n", ret);
		ili9341_sysfs_exit(priv);
		return ret;
	}

	ili9341_draw_string_font(priv, 10, 20, "HELLO BBB", &font_7x10, 0x0000, priv->bg_color);
	return 0;
}

/* Linux 5.4 SPI remove() returns int. */
static int ili9341_remove(struct spi_device *spi)
{
	struct ili9341_priv *priv = spi_get_drvdata(spi);
	ili9341_sysfs_exit(priv);
	ili9341_chrdev_exit(priv);
	dev_info(&spi->dev, "unbound from SPI device\n");
	return 0;
}

static const struct of_device_id spidev_of_match[] = {
	{ .compatible = "thuy,ili9341" },
	{ }
};
MODULE_DEVICE_TABLE(of, spidev_of_match);

/* SPI modalias strips the vendor prefix from "thuy,ili9341". */
static const struct spi_device_id ili9341_spi_ids[] = {
	{ "ili9341", 0 },
	{ }
};
MODULE_DEVICE_TABLE(spi, ili9341_spi_ids);

static struct spi_driver ili9341_spi_driver = {
	.driver = {
		.name = "spidev_dummy",
		.of_match_table = spidev_of_match,
	},
	.probe = ili9341_probe,
	.remove = ili9341_remove,
	.id_table = ili9341_spi_ids,
};
module_spi_driver(ili9341_spi_driver);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Thuy");
MODULE_DESCRIPTION("ILI9341 SPI RGB565 red-fill demo for Linux 5.4");
