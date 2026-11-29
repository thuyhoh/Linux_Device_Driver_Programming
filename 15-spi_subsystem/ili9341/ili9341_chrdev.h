#ifndef __ILI9341_CHRDEV_H__
#define __ILI9341_CHRDEV_H__

#include "ili9341.h"

int ili9341_chrdev_init(struct ili9341_priv *priv);
void ili9341_chrdev_exit(struct ili9341_priv *priv);

#endif /* __ILI9341_CHRDEV_H__ */