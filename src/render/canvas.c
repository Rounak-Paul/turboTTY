#include "render/canvas.h"

#include <stdlib.h>
#include <string.h>

/** Clips a rectangle to the canvas. Returns false when nothing remains. */
static bool clip(const Canvas *canvas, int *x, int *y, int *width, int *height)
{
    int right = *x + *width;
    int bottom = *y + *height;
    *x = *x < 0 ? 0 : *x;
    *y = *y < 0 ? 0 : *y;
    right = right > canvas->width ? canvas->width : right;
    bottom = bottom > canvas->height ? canvas->height : bottom;
    *width = right - *x;
    *height = bottom - *y;
    return *width > 0 && *height > 0;
}

void canvas_init(Canvas *canvas, int sub_cols, int sub_rows, bool coarse)
{
    *canvas = (Canvas){.sub_cols = sub_cols, .sub_rows = sub_rows, .coarse = coarse};
}

bool canvas_resize(Canvas *canvas, int cols, int rows)
{
    size_t cells = (size_t)cols * (size_t)rows;
    Rgb *pixels = calloc(cells * (size_t)(canvas->sub_cols * canvas->sub_rows), sizeof *pixels);
    TextCell *text = calloc(cells, sizeof *text);
    if (!pixels || !text) {
        free(pixels);
        free(text);
        return false;
    }
    canvas_free(canvas);
    canvas->cols = cols;
    canvas->rows = rows;
    canvas->width = cols * canvas->sub_cols;
    canvas->height = rows * canvas->sub_rows;
    canvas->pixels = pixels;
    canvas->text = text;
    return true;
}

void canvas_free(Canvas *canvas)
{
    free(canvas->pixels);
    free(canvas->text);
    canvas_init(canvas, canvas->sub_cols, canvas->sub_rows, canvas->coarse);
}

void canvas_clear(Canvas *canvas, Rgb color)
{
    canvas_fill(canvas, 0, 0, canvas->width, canvas->height, color);
    canvas_clear_text(canvas);
}

void canvas_clear_text(Canvas *canvas)
{
    memset(canvas->text, 0, (size_t)canvas->cols * (size_t)canvas->rows * sizeof *canvas->text);
}

void canvas_fill(Canvas *canvas, int x, int y, int width, int height, Rgb color)
{
    if (!clip(canvas, &x, &y, &width, &height))
        return;
    for (int row = y; row < y + height; row++) {
        Rgb *line = canvas->pixels + row * canvas->width;
        for (int col = x; col < x + width; col++)
            line[col] = color;
    }
}

void canvas_box(Canvas *canvas, int x, int y, int width, int height, Rgb color, float amount)
{
    int right = canvas_px(canvas, x + width);
    int bottom = canvas_py(canvas, y + height);
    x = canvas_px(canvas, x);
    y = canvas_py(canvas, y);
    width = right - x;
    height = bottom - y;
    if (!clip(canvas, &x, &y, &width, &height))
        return;
    for (int row = y; row < y + height; row++) {
        Rgb *line = canvas->pixels + row * canvas->width;
        for (int col = x; col < x + width; col++)
            line[col] = rgb_mix(line[col], color, amount);
    }
}

void canvas_text(Canvas *canvas, int col, int row, Rgb color, const char *text)
{
    if (row < 0 || row >= canvas->rows)
        return;
    for (; *text && col < canvas->cols; text++, col++)
        if (col >= 0)
            canvas->text[row * canvas->cols + col] = (TextCell){*text, color};
}

void canvas_text_centered(Canvas *canvas, int row, Rgb color, const char *text)
{
    canvas_text(canvas, (canvas->cols - (int)strlen(text)) / 2, row, color, text);
}
