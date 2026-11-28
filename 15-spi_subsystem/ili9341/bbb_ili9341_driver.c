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



static void spidev_printinfo(struct spi_device *spi)
{
	u32 cpol = !!(spi->mode & SPI_CPOL);
	u32 cpha = !!(spi->mode & SPI_CPHA);
	u32 mode = (cpol << 1) | cpha;

	/* chip_select and cs_gpiod are scalar fields in Linux 5.4. */
	dev_info(&spi->dev, "modalias=%s, controller=%s\n",
		 spi->modalias, dev_name(&spi->controller->dev));
	dev_info(&spi->dev,
		 "CS=%u, max_speed=%u Hz, bits_per_word=%u, mode=%u\n",
		 spi->chip_select, spi->max_speed_hz,
		 spi->bits_per_word, mode);
	dev_info(&spi->dev, "chip select: %s, irq=%d\n",
		 spi->cs_gpiod ? "GPIO" : "native/default", spi->irq);
}

static int spidev_probe(struct spi_device *spi)
{
	struct ili9341_priv *priv;
	int ret;

	priv = devm_kzalloc(&spi->dev, sizeof(*priv), GFP_KERNEL);
	if (!priv)
		return -ENOMEM;

	priv->spi = spi;
	spi_set_drvdata(spi, priv);

	/* Select mode 0 while preserving other Device Tree mode flags. */
	spi->mode &= ~(SPI_CPOL | SPI_CPHA);
	spi->bits_per_word = 8;

	ret = spi_setup(spi);
	if (ret) {
		dev_err(&spi->dev, "spi_setup failed: %d\n", ret);
		return ret;
	}

	/* Print the settings actually selected above. */
	spidev_printinfo(spi);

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

	ret = ili9341_fill_red(priv);
	if (ret) {
		dev_err(&spi->dev, "failed to send red test frame: %d\n", ret);
		return ret;
	}

	dev_info(&spi->dev, "sent %zu bytes of RGB565 test data\n",
		 (size_t)ILI9341_WIDTH * ILI9341_HEIGHT * 2);
	return 0;
}

/* Linux 5.4 SPI remove() returns int. */
static int spidev_remove(struct spi_device *spi)
{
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

static struct spi_driver spidev_spi_driver = {
	.driver = {
		.name = "spidev_dummy",
		.of_match_table = spidev_of_match,
	},
	.probe = spidev_probe,
	.remove = spidev_remove,
	.id_table = ili9341_spi_ids,
};
module_spi_driver(spidev_spi_driver);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Thuy");
MODULE_DESCRIPTION("ILI9341 SPI RGB565 red-fill demo for Linux 5.4");
