#ifndef TURBOTTY_RENDER_CANVAS_H
#define TURBOTTY_RENDER_CANVAS_H

#include <stdbool.h>

#include "render/color.h"

typedef struct {
    char character;
    Rgb color;
} TextCell;

/**
 * Drawing surface made of a pixel grid and a text layer. Every terminal cell
 * holds `sub_cols` by `sub_rows` pixels and one text cell; a text cell with
 * character 0 is transparent. Interface elements are laid out in units instead
 * of pixels: a cell is always one unit wide and two units high.
 * `coarse` tells that all pixels of a cell will be shown as a single one.
 */
typedef struct {
    int cols;
    int rows;
    int sub_cols;
    int sub_rows;
    int width;
    int height;
    bool coarse;
    Rgb *pixels;
    TextCell *text;
} Canvas;

/** Prepares an empty `canvas` with `sub_cols` by `sub_rows` pixels per cell. */
void canvas_init(Canvas *canvas, int sub_cols, int sub_rows, bool coarse);

/** Resizes `canvas` to `cols` by `rows` cells. Returns false, leaving it intact, when out of memory. */
bool canvas_resize(Canvas *canvas, int cols, int rows);

/** Releases the memory held by `canvas`, keeping its cell layout. */
void canvas_free(Canvas *canvas);

/** Fills all pixels with `color` and clears the text layer. */
void canvas_clear(Canvas *canvas, Rgb color);

/** Clears only the text layer. */
void canvas_clear_text(Canvas *canvas);

/** Fills the pixel rectangle at `x`,`y`, clipped to the canvas. */
void canvas_fill(Canvas *canvas, int x, int y, int width, int height, Rgb color);

/** Blends the unit rectangle at `x`,`y` toward `color`; an `amount` of 1 fills it. */
void canvas_box(Canvas *canvas, int x, int y, int width, int height, Rgb color, float amount);

/** Writes `text` starting at cell `col`,`row`, clipped to the canvas. */
void canvas_text(Canvas *canvas, int col, int row, Rgb color, const char *text);

/** Writes `text` horizontally centered on `row`. */
void canvas_text_centered(Canvas *canvas, int row, Rgb color, const char *text);

/** Converts a horizontal position in units to pixels. */
static inline int canvas_px(const Canvas *canvas, int x)
{
    return x * canvas->sub_cols;
}

/** Converts a vertical position in units to pixels. */
static inline int canvas_py(const Canvas *canvas, int y)
{
    return y * canvas->sub_rows / 2;
}

/** Sets one pixel, ignoring positions outside the canvas. */
static inline void canvas_plot(Canvas *canvas, int x, int y, Rgb color)
{
    if (x >= 0 && y >= 0 && x < canvas->width && y < canvas->height)
        canvas->pixels[y * canvas->width + x] = color;
}

#endif
