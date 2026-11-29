#ifndef __ILI9341_SYSFS_H__
#define __ILI9341_SYSFS_H__

#include "ili9341.h"

int ili9341_sysfs_init(struct ili9341_priv *priv);
void ili9341_sysfs_exit(struct ili9341_priv *priv);


#endif /* __ILI9341_SYSFS_H__ */