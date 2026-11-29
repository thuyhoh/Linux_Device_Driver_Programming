#include <linux/fs.h>
#include <linux/kernel.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/uaccess.h>

#include "fonts.h"
#include "ili9341.h"
#include "ili9341_chrdev.h"

static int ili9341_chrdev_open(struct inode *inode, struct file *file)
{
	struct miscdevice *mdev = file->private_data;
	struct ili9341_priv *priv = container_of(mdev, struct ili9341_priv, mdev);

	file->private_data = priv;
	return 0;
}

static ssize_t ili9341_chrdev_write(struct file *file,
				    const char __user *buf,
				    size_t count, loff_t *ppos)
{
	struct ili9341_priv *priv = file->private_data;
	char *kbuf;
	size_t done = 0;
	u16 fg;
	int ret = 0;

	if (!count)
		return 0;

	kbuf = kmalloc(ILI9341_CHUNK_SIZE + 1, GFP_KERNEL);
	if (!kbuf)
		return -ENOMEM;

	fg = (priv->bg_color == 0xFFFF) ? 0x0000 : 0xFFFF;

	while (done < count) {
		size_t chunk = min_t(size_t, count - done, ILI9341_CHUNK_SIZE);
		size_t len;

		if (copy_from_user(kbuf, buf + done, chunk)) {
			ret = -EFAULT;
			goto out_free;
		}
		kbuf[chunk] = '\0';

		len = strlen(kbuf);
		while (len > 0 && (kbuf[len - 1] == '\n' || kbuf[len - 1] == '\r')) {
			kbuf[len - 1] = '\0';
			len--;
		}

		ret = ili9341_draw_string_font(priv, 10, 20, kbuf,
					       &font_7x10, fg, priv->bg_color);
		if (ret)
			goto out_free;

		done += chunk;
	}

	*ppos += done;
	kfree(kbuf);
	return done;

out_free:
	kfree(kbuf);
	return done ? (ssize_t)done : ret;
}

static const struct file_operations ili9341_fops = {
    .owner = THIS_MODULE,
    .open = ili9341_chrdev_open,
    .write = ili9341_chrdev_write,
};

int ili9341_chrdev_init(struct ili9341_priv *priv)
{
	priv->mdev.minor = MISC_DYNAMIC_MINOR;
	priv->mdev.name = "ili9341";
	priv->mdev.fops = &ili9341_fops;
	priv->mdev.parent = &priv->spi->dev;

	return misc_register(&priv->mdev);
}

void ili9341_chrdev_exit(struct ili9341_priv *priv)
{
	misc_deregister(&priv->mdev);
}


