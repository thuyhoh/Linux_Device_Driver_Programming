#ifndef __ILI9341_H__
#define __ILI9341_H__

#include <linux/types.h>
#include <linux/workqueue.h>
#include <linux/mutex.h>
#include <linux/gpio/consumer.h>
#include <linux/spi/spi.h>
#include <linux/delay.h>
#include <linux/miscdevice.h>

#include "fonts.h"

#define ILI9341_WIDTH       240
#define ILI9341_HEIGHT      320
#define ILI9341_BPP         16
#define ILI9341_FB_BYTES    (ILI9341_WIDTH * ILI9341_HEIGHT * (ILI9341_BPP / 8))
#define ILI9341_CHUNK_SIZE  4096

#define ILI9341_CMD_SWRESET 0x01
#define ILI9341_CMD_SLPOUT  0x11
#define ILI9341_CMD_DISPON  0x29
#define ILI9341_CMD_CASET   0x2A
#define ILI9341_CMD_PASET   0x2B
#define ILI9341_CMD_RAMWR   0x2C
#define ILI9341_CMD_PIXFMT  0x3A

struct spi_device;
struct gpio_desc;
struct fb_info;

struct ili9341_priv {
    struct spi_device *spi;
    struct gpio_desc *dc;
    struct gpio_desc *reset;

	u16 bg_color;         
	u16 ch_color;

	struct miscdevice mdev;

    struct fb_info *info;
	u8 *vmem;               /* Buffer ảo cho Linux Framebuffer (Little-Endian) */
	u8 *tx_buf;             /* Buffer DMA-safe (Big-Endian) đẩy ra SPI */
	u32 pseudo_palette[16]; /* Bảng màu giả cho fbcon */
	struct delayed_work flush_work;
	struct mutex io_lock;
};


/* ili9341.c */
int ili9341_send_cmd(struct ili9341_priv *priv, u8 cmd);
int ili9341_send_data(struct ili9341_priv *priv, const u8 *buf, unsigned int len);
int ili9341_set_addr_window(struct ili9341_priv *priv, u16 x0, u16 y0, u16 x1, u16 y1);
int ili9341_hw_init(struct ili9341_priv *priv);
int ili9341_fill_color_rgb565(struct ili9341_priv *priv, u16 color);
int ili9341_draw_string_font(struct ili9341_priv *priv, u16 x, u16 y,const char *str, const font_def_t *font, u16 fg, u16 bg);
int ili9341_draw_char_font(struct ili9341_priv *priv, u16 x, u16 y, char ch, const font_def_t *font, u16 fg, u16 bg);

#endif /* __ILI9341_H__ */