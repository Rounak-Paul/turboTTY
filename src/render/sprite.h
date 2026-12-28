#ifndef TURBOTTY_RENDER_SPRITE_H
#define TURBOTTY_RENDER_SPRITE_H

#include <stdbool.h>

#include "render/canvas.h"

typedef enum {
    SPRITE_CAR,
    SPRITE_PINE,
    SPRITE_PALM,
    SPRITE_CACTUS,
    SPRITE_ROCK,
    SPRITE_BUILDING,
    SPRITE_LAMP,
    SPRITE_SIGN,
    SPRITE_LIGHT,
    SPRITE_TROPHY,
    SPRITE_COUNT
} SpriteId;

/** Placement and shading of one scaled sprite; positions are in pixels. */
typedef struct {
    float center_x;
    float base_y;
    float width;
    float height;
    int clip_y;
    float lean;
    bool mirrored;
    bool braking;
    Rgb body;
    Rgb haze;
    float haze_amount;
} SpriteDraw;

/** Draws sprite `id`, hiding rows at or below `clip_y`. */
void sprite_draw(Canvas *canvas, SpriteId id, const SpriteDraw *draw);

#endif
