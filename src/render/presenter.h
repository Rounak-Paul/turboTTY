#ifndef TURBOTTY_RENDER_PRESENTER_H
#define TURBOTTY_RENDER_PRESENTER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "platform/capabilities.h"
#include "render/canvas.h"

/** Terminal cell in final, quantized form; `glyph` is a Unicode code point. */
typedef struct {
    uint32_t foreground;
    uint32_t background;
    uint32_t glyph;
} PresentedCell;

/** Encodes canvases as minimal escape sequences by diffing against the previous frame. */
typedef struct {
    Capabilities capabilities;
    int cols;
    int rows;
    PresentedCell *front;
    bool redraw;
    bool bell;
    bool failed;
    char *output;
    size_t length;
    size_t capacity;
    uint8_t palette[32768];
} Presenter;

/** Prepares `presenter` for a terminal with the given `capabilities`. */
void presenter_init(Presenter *presenter, Capabilities capabilities);

/** Releases the memory held by `presenter`. */
void presenter_free(Presenter *presenter);

/** Forces the next frame to repaint every cell. */
void presenter_invalidate(Presenter *presenter);

/** Rings the terminal bell together with the next frame. */
void presenter_ring(Presenter *presenter);

/**
 * Encodes the difference between `canvas` and the last frame into `output`/`length`.
 * Returns false when out of memory.
 */
bool presenter_encode(Presenter *presenter, const Canvas *canvas);

#endif
