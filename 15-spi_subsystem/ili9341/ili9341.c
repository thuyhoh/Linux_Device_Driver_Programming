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

	return ili9341_send_cmd(priv, ILI9341_CMD_DISPON);
}

int ili9341_fill_red(struct ili9341_priv *priv)
{
	const size_t total_bytes = ILI9341_WIDTH * ILI9341_HEIGHT * 2;
	const size_t chunk_size = ILI9341_CHUNK_SIZE;
	size_t remaining = total_bytes;
	size_t i;
	u8 pixfmt = 0x55;
	u8 *buf;
	int ret;

	/*
	 * Keep a small kmalloc buffer for chunked pixel transfers.
	 */
	buf = kmalloc(chunk_size, GFP_KERNEL);
	if (!buf)
		return -ENOMEM;

	for (i = 0; i < chunk_size; i += 2) {
		buf[i] = 0xf8;
		buf[i + 1] = 0x00;
	}

	ret = ili9341_send_cmd(priv, ILI9341_CMD_PIXFMT);
	if (ret)
		goto out_free;

	ret = ili9341_send_data(priv, &pixfmt, sizeof(pixfmt));
	if (ret)
		goto out_free;

	ret = ili9341_set_addr_window(priv, 0, 0,
				      ILI9341_WIDTH - 1,
				      ILI9341_HEIGHT - 1);
	if (ret)
		goto out_free;

	ret = ili9341_send_cmd(priv, ILI9341_CMD_RAMWR);
	if (ret)
		goto out_free;

	gpiod_set_value_cansleep(priv->dc, 1);

	/*
	 * ILI9341 permits CS to go high between complete bytes.
	 * There are no concurrent display writers in this probe-only demo.
	 */
	while (remaining) {
		size_t tx_len = min(remaining, chunk_size);

		ret = spi_write(priv->spi, buf, tx_len);
		if (ret)
			goto out_free;

		remaining -= tx_len;
	}

	ret = 0;

out_free:
	kfree(buf);
	return ret;
}