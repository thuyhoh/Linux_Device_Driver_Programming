#include "ili9341.h"

int ili9341_send_cmd(struct ili9341_priv *priv, u8 cmd)
{
	gpiod_set_value_cansleep(priv->dc, 0);
	return spi_write_then_read(priv->spi, &cmd, 1, NULL, 0);
}

int ili9341_send_data(struct ili9341_priv *priv, const u8 *buf, unsigned int len)
{
	gpiod_set_value_cansleep(priv->dc, 1);
	return spi_write_then_read(priv->spi, buf, len, NULL, 0);
}

int ili9341_set_addr_window(struct ili9341_priv *priv,
				  u16 x0, u16 y0, u16 x1, u16 y1)
{
	u8 col_data[4] = { x0 >> 8, x0 & 0xff, x1 >> 8, x1 & 0xff };
	u8 row_data[4] = { y0 >> 8, y0 & 0xff, y1 >> 8, y1 & 0xff };
	int ret;

	ret = ili9341_send_cmd(priv, ILI9341_CMD_CASET);
	if (ret)
		return ret;

	ret = ili9341_send_data(priv, col_data, sizeof(col_data));
	if (ret)
		return ret;

	ret = ili9341_send_cmd(priv, ILI9341_CMD_PASET);
	if (ret)
		return ret;

	return ili9341_send_data(priv, row_data, sizeof(row_data));
}

static int ili9341_reset(struct ili9341_priv *priv)
{
	/*
	 * Descriptor values are logical:
	 *   1 = assert reset   -> physical LOW for GPIO_ACTIVE_LOW
	 *   0 = release reset  -> physical HIGH for GPIO_ACTIVE_LOW
	 */
	gpiod_set_value_cansleep(priv->reset, 1);
	msleep(20);
	gpiod_set_value_cansleep(priv->reset, 0);
	msleep(150);

	return 0;
}

int ili9341_hw_init(struct ili9341_priv *priv)
{
	int ret;

	if (priv->reset)
		ili9341_reset(priv);

	ret = ili9341_send_cmd(priv, ILI9341_CMD_SWRESET);
	if (ret)
		return ret;
	msleep(120);

	ret = ili9341_send_cmd(priv, ILI9341_CMD_SLPOUT);
	if (ret)
		return ret;
	msleep(120);

	{
		u8 pixfmt = 0x55;

		ret = ili9341_send_cmd(priv, ILI9341_CMD_PIXFMT);
		if (ret)
			return ret;
		ret = ili9341_send_data(priv, &pixfmt, 1);
		if (ret)
			return ret;
	}

	{
		u8 madctl = 0x48;

		ret = ili9341_send_cmd(priv, 0x36);
		if (ret)
			return ret;
		ret = ili9341_send_data(priv, &madctl, 1);
		if (ret)
			return ret;
	}

	return ili9341_send_cmd(priv, ILI9341_CMD_DISPON);
}

int ili9341_fill_color_rgb565(struct ili9341_priv *priv, u16 color)
{
	const size_t total_bytes = ILI9341_WIDTH * ILI9341_HEIGHT * 2;
	const size_t chunk_size = ILI9341_CHUNK_SIZE;
	size_t remaining = total_bytes;
	u16 be_color = cpu_to_be16(color);
	u8 *buf;
	size_t i;
	int ret;

	buf = kmalloc(chunk_size, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

	for (i = 0; i + 1 < chunk_size; i += 2) {
		buf[i] = (u8)((be_color >> 8) & 0xff);
		buf[i + 1] = (u8)(be_color & 0xff);
	}
	mutex_lock(&priv->io_lock);

	ret = ili9341_set_addr_window(priv, 0, 0, ILI9341_WIDTH - 1,  ILI9341_HEIGHT - 1);	

	if (ret)
		goto out_unlock;
	ret = ili9341_send_cmd(priv, ILI9341_CMD_RAMWR);
	if (ret)
		goto out_unlock;
	gpiod_set_value_cansleep(priv->dc, 1);
	while (remaining > 0) {
		size_t tx_len = min_t(size_t, remaining, chunk_size);

		ret = spi_write(priv->spi, buf, tx_len);
		if (ret)
			goto out_unlock;

		remaining -= tx_len;
	}

	ret = 0;
out_unlock:
	mutex_unlock(&priv->io_lock);
	kfree(buf);
	return ret;
}

int ili9341_draw_char_font(struct ili9341_priv *priv, u16 x, u16 y, char ch, const font_def_t *font, u16 fg, u16 bg)
{
	u16 w,h;
	size_t total_bytes, idx = 0;
	u8 *buf;
	u16 be_fg = cpu_to_be16(fg);
	u16 be_bg = cpu_to_be16(bg);
	unsigned int row, col, char_idx;
	int ret;
	if (!font || !font->data)
		return -EINVAL;
	if (ch < 32 || ch > 126)
		ch = ' ';
	w = font->width;
	h = font->height;
	if (x >= ILI9341_WIDTH || y >= ILI9341_HEIGHT)
		return 0;
	if (x + w > ILI9341_WIDTH)
		w = ILI9341_WIDTH - x;
	if (y + h > ILI9341_HEIGHT)
		h = ILI9341_HEIGHT - y;
	total_bytes = (size_t)w * h * 2;
	buf = kmalloc(total_bytes, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;
	char_idx = (unsigned int)(ch - 32) * h;

	for (row = 0; row < h; row++) {
		u16 line = font->data[char_idx + row];

		for (col = 0; col < w; col++) {
			bool set = !!(line & (1U << (15 - col)));
			u16 c = set ? be_fg : be_bg;

			buf[idx++] = (u8)((c >> 8) & 0xff);
			buf[idx++] = (u8)(c & 0xff);
		}
	}

	mutex_lock(&priv->io_lock);

	ret = ili9341_set_addr_window(priv, x, y, x + w - 1, y + h - 1);
	if (ret)
		goto out_unlock;
	ret = ili9341_send_cmd(priv, ILI9341_CMD_RAMWR);
	if (ret)
		goto out_unlock;

	gpiod_set_value_cansleep(priv->dc, 1);
	ret = spi_write(priv->spi, buf, idx);

out_unlock:
	mutex_unlock(&priv->io_lock);
	kfree(buf);
	return ret;
}

int ili9341_draw_string_font(struct ili9341_priv *priv, u16 x, u16 y,const char *str, const font_def_t *font, u16 fg, u16 bg)
{
	u16 cx = x;
	u16 cy = y;
	int ret = 0;

	if (!str || !font)
		return -EINVAL;

	while (*str) {
		if (*str == '\n') {
			cx = x;
			cy += font->height;
			str++;
			continue;
		}
		if (cx + font->width > ILI9341_WIDTH) {
			cx = x;
			cy += font->height;
		}
		if (cy + font->height > ILI9341_HEIGHT)
			break;

		ret = ili9341_draw_char_font(priv, cx, cy, *str, font, fg, bg);
		if (ret)
			return ret;

		cx += font->width;
		str++;
	}

	return 0;
}

