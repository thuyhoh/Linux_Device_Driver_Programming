#ifndef __FONTS_H__
#define __FONTS_H__

#include <linux/types.h>

typedef struct {
    u8 width;
    u8 height;
    const u16 *data;
} font_def_t;

extern font_def_t font_7x10;
// extern font_def_t font_11x18;
// extern font_def_t font_16x26;

#endif /* __FONTS_H__ */