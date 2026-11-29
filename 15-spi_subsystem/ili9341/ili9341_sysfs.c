#include <linux/device.h>
#include <linux/err.h>
#include <linux/gpio/consumer.h>
#include <linux/kernel.h>
#include <linux/slab.h>
#include <linux/spi/spi.h>
#include <linux/string.h>
#include <linux/sysfs.h>
#include "ili9341.h"
#include "ili9341_sysfs.h"

static ssize_t bg_color_show(struct device *dev, struct device_attribute *attr, char *buf)
{
    struct ili9341_priv *priv = dev_get_drvdata(dev);
    return sysfs_emit(buf, "0x%04x\n", priv->bg_color);
}

static ssize_t bg_color_store(struct device *dev, struct device_attribute *attr, const char *buf, size_t count)
{
    struct ili9341_priv *priv = dev_get_drvdata(dev);
    u16 color;
    int ret;
    ret = kstrtou16(skip_spaces(buf), 0, &color);
    if (ret)
        return ret;
    priv->bg_color = color;
    ret = ili9341_fill_color_rgb565(priv, priv->bg_color);
	if (ret)
		return ret;

	return count;
}

static DEVICE_ATTR_RW(bg_color);

static ssize_t ch_color_show(struct device *dev, struct device_attribute *attr, char *buf)
{
    struct ili9341_priv *priv = dev_get_drvdata(dev);
    return sysfs_emit(buf, "0x%04x\n", priv->ch_color);
}

static ssize_t ch_color_store(struct device *dev, struct device_attribute *attr, const char *buf, size_t count)
{
    struct ili9341_priv *priv = dev_get_drvdata(dev);
    u16 color;
    int ret;
    ret = kstrtou16(skip_spaces(buf), 0, &color);
    if (ret)
        return ret;
    priv->ch_color = color;

	return count;
}

static DEVICE_ATTR_RW(ch_color);

static ssize_t clean_store(struct device *dev, struct device_attribute *attr, const char *buf, size_t count)
{
    struct ili9341_priv *priv = dev_get_drvdata(dev);
    int ret = ili9341_fill_color_rgb565(priv, priv->bg_color);
    priv->bg_color = 0xffff;

	if (ret)
		return ret;
    return count;
}
static DEVICE_ATTR_WO(clean);

// static ssize_t font_size_store(struct device *dev, struct device_attribute *attr, const char *buf, size_t count)
// {
    
// }

static ssize_t font_size_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "Font7x10\n");
}

static DEVICE_ATTR_RO(font_size);

static ssize_t status_show(struct device *dev, struct device_attribute *attr, char *buf)
{
    struct ili9341_priv *priv = dev_get_drvdata(dev);
    struct spi_device *spi = priv->spi;

    return sysfs_emit(buf,
			  "device=%s bus=%s cs=%u speed=%u mode=0x%x res=%ux%u\n",
			  spi->modalias,
			  dev_name(&spi->controller->dev),
			  spi->chip_select,
			  spi->max_speed_hz,
			  spi->mode,
			  ILI9341_WIDTH,
			  ILI9341_HEIGHT);
}

static DEVICE_ATTR_RO(status);

static ssize_t text_store(struct device *dev, struct device_attribute *attr, const char *buf, size_t count)
{
    struct ili9341_priv *priv = dev_get_drvdata(dev);
    char *kstr;
	size_t len;
    u16 fg;
	int ret;
    if (!count)
		return 0;
    kstr = kmalloc(count + 1, GFP_KERNEL);
    if (!kstr)
		return -ENOMEM;
    memcpy(kstr, buf, count);
    kstr[count] = '\0';
    len = strlen(kstr);
	while (len > 0 && (kstr[len - 1] == '\n' || kstr[len - 1] == '\r')) {
		kstr[len - 1] = '\0';
		len--;
	}
    fg = (priv->bg_color == 0xFFFF) ? 0x0000 : 0xFFFF;

    ret = ili9341_draw_string_font(priv, 10, 20, kstr,
				       &font_7x10, fg, priv->bg_color);
	kfree(kstr);

	if (ret)
		return ret;

	return count;
}

static DEVICE_ATTR_WO(text);

static struct attribute *ili9341_attrs[] = {
    &dev_attr_bg_color.attr,
    &dev_attr_status.attr,
    &dev_attr_clean.attr,
    &dev_attr_font_size.attr,
    &dev_attr_ch_color.attr,
    &dev_attr_text.attr,
    NULL,
};

static const struct attribute_group ili9341_attr_group = {
	.name = "ili9341",
	.attrs = ili9341_attrs,
};

int ili9341_sysfs_init(struct ili9341_priv *priv)
{
    int ret;
    ret = sysfs_create_group(&priv->spi->dev.kobj, &ili9341_attr_group);
    if (ret)
        dev_err(&priv->spi->dev, "failed to create sysfs group: %d\n", ret);
    return ret;
}
void ili9341_sysfs_exit(struct ili9341_priv *priv)
{
    sysfs_remove_group(&priv->spi->dev.kobj, &ili9341_attr_group);
}


