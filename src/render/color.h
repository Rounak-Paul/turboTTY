#ifndef TURBOTTY_RENDER_COLOR_H
#define TURBOTTY_RENDER_COLOR_H

#include <stdint.h>

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} Rgb;

#define RGB(hex) {(uint8_t)((hex) >> 16), (uint8_t)((hex) >> 8), (uint8_t)(hex)}

/** Blends `a` toward `b`; `amount` 0 yields `a`, 1 yields `b`. */
static inline Rgb rgb_mix(Rgb a, Rgb b, float amount)
{
    int weight = (int)(amount * 256.0f);
    weight = weight < 0 ? 0 : weight > 256 ? 256 : weight;
    return (Rgb){
        (uint8_t)((a.r * (256 - weight) + b.r * weight) >> 8),
        (uint8_t)((a.g * (256 - weight) + b.g * weight) >> 8),
        (uint8_t)((a.b * (256 - weight) + b.b * weight) >> 8),
    };
}

/** Returns the perceived brightness of `color` in 0..255. */
static inline int rgb_luma(Rgb color)
{
    return (color.r * 77 + color.g * 150 + color.b * 29) >> 8;
}

#endif
