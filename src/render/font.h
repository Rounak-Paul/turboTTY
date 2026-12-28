#ifndef TURBOTTY_RENDER_FONT_H
#define TURBOTTY_RENDER_FONT_H

#include "render/canvas.h"

/**
 * Embedded block fonts. Canvases with two pixels per column use a bold 6x7 face,
 * all others a 3x5 face. Sizes and positions are in canvas units.
 */

/** Returns the width of `text` drawn at `scale`. */
int font_width(const char *text, int scale);

/** Returns the height of a line drawn at `scale`, rounded up. */
int font_height(const Canvas *canvas, int scale);

/** Draws uppercase letters, digits and '!' with their top-left corner at `x`,`y`. */
void font_draw(Canvas *canvas, int x, int y, int scale, Rgb color, const char *text);

/** Draws horizontally centered letters with a drop shadow. */
void font_draw_centered(Canvas *canvas, int y, int scale, Rgb color, Rgb shadow, const char *text);

/** Like font_draw_centered, with a highlight sweeping across the letters as `seconds` passes. */
void font_draw_shining(Canvas *canvas, int y, int scale, Rgb color, Rgb shadow, const char *text, float seconds);

#endif
