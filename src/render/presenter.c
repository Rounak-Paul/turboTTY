#include "render/presenter.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

enum { GLYPH_FULL = 0x2588, MAX_SUB_PIXELS = 6 };

static const uint32_t COLOR_UNSET = UINT32_MAX;
static const char LUMA_RAMP[] = " .:-=+*#%@";

static const Rgb ansi_colors[16] = {
    RGB(0x000000), RGB(0xaa0000), RGB(0x00aa00), RGB(0xaa5500),
    RGB(0x0000aa), RGB(0xaa00aa), RGB(0x00aaaa), RGB(0xaaaaaa),
    RGB(0x555555), RGB(0xff5555), RGB(0x55ff55), RGB(0xffff55),
    RGB(0x5555ff), RGB(0xff55ff), RGB(0x55ffff), RGB(0xffffff),
};

/** Returns the squared, eye-weighted distance between two colors. */
static int color_distance(Rgb a, Rgb b)
{
    int r = a.r - b.r;
    int g = a.g - b.g;
    int blue = a.b - b.b;
    return 3 * r * r + 5 * g * g + 2 * blue * blue;
}

/** Pushes `channel` away from the color's `mean` so that muted hues survive a tiny palette. */
static uint8_t saturate(int channel, int mean)
{
    int value = mean + (channel - mean) * 9 / 4;
    return (uint8_t)(value < 0 ? 0 : value > 255 ? 255 : value);
}

/** Returns the standard color that best preserves the hue of `color`. */
static uint8_t nearest_ansi(Rgb color)
{
    int mean = (color.r + color.g + color.b) / 3;
    color = (Rgb){saturate(color.r, mean), saturate(color.g, mean), saturate(color.b, mean)};
    int best = 0;
    int best_distance = INT_MAX;
    for (int i = 0; i < 16; i++) {
        int distance = color_distance(color, ansi_colors[i]);
        if (distance < best_distance) {
            best_distance = distance;
            best = i;
        }
    }
    return (uint8_t)best;
}

/** Returns the closest xterm 256-color cube or grayscale entry. */
static uint8_t nearest_xterm(Rgb color)
{
    static const uint8_t levels[6] = {0, 95, 135, 175, 215, 255};
    const uint8_t channels[3] = {color.r, color.g, color.b};
    int index[3];
    for (int channel = 0; channel < 3; channel++) {
        index[channel] = 0;
        for (int level = 1; level < 6; level++)
            if (abs(channels[channel] - levels[level]) < abs(channels[channel] - levels[index[channel]]))
                index[channel] = level;
    }
    Rgb cube = {levels[index[0]], levels[index[1]], levels[index[2]]};

    int step = (rgb_luma(color) - 8 + 5) / 10;
    step = step < 0 ? 0 : step > 23 ? 23 : step;
    uint8_t gray = (uint8_t)(8 + step * 10);
    if (color_distance(color, (Rgb){gray, gray, gray}) < color_distance(color, cube))
        return (uint8_t)(232 + step);
    return (uint8_t)(16 + 36 * index[0] + 6 * index[1] + index[2]);
}

void presenter_init(Presenter *presenter, Capabilities capabilities)
{
    memset(presenter, 0, sizeof *presenter);
    presenter->capabilities = capabilities;
    presenter->redraw = true;
    if (capabilities.color != COLOR_16 && capabilities.color != COLOR_256)
        return;
    for (int i = 0; i < 32768; i++) {
        int r = i >> 10, g = i >> 5 & 31, b = i & 31;
        Rgb color = {(uint8_t)(r << 3 | r >> 2), (uint8_t)(g << 3 | g >> 2), (uint8_t)(b << 3 | b >> 2)};
        presenter->palette[i] = capabilities.color == COLOR_16 ? nearest_ansi(color) : nearest_xterm(color);
    }
}

void presenter_free(Presenter *presenter)
{
    free(presenter->front);
    free(presenter->output);
    presenter->front = NULL;
    presenter->output = NULL;
    presenter->length = 0;
    presenter->capacity = 0;
}

void presenter_invalidate(Presenter *presenter)
{
    presenter->redraw = true;
}

void presenter_ring(Presenter *presenter)
{
    presenter->bell = true;
}

/** Appends `length` bytes to the output, recording allocation failure. */
static void append(Presenter *presenter, const char *data, size_t length)
{
    if (presenter->failed)
        return;
    if (presenter->length + length > presenter->capacity) {
        size_t capacity = presenter->capacity ? presenter->capacity * 2 : 16384;
        while (capacity < presenter->length + length)
            capacity *= 2;
        char *output = realloc(presenter->output, capacity);
        if (!output) {
            presenter->failed = true;
            return;
        }
        presenter->output = output;
        presenter->capacity = capacity;
    }
    memcpy(presenter->output + presenter->length, data, length);
    presenter->length += length;
}

/** Appends a NUL-terminated string. */
static void append_string(Presenter *presenter, const char *text)
{
    append(presenter, text, strlen(text));
}

/** Appends `value` in decimal. */
static void append_number(Presenter *presenter, uint32_t value)
{
    char buffer[10];
    size_t position = sizeof buffer;
    do {
        buffer[--position] = (char)('0' + value % 10);
        value /= 10;
    } while (value);
    append(presenter, buffer + position, sizeof buffer - position);
}

/** Converts `color` to the representation used by the active color mode. */
static uint32_t quantize(const Presenter *presenter, Rgb color)
{
    if (presenter->capabilities.color == COLOR_TRUE)
        return (uint32_t)color.r << 16 | (uint32_t)color.g << 8 | color.b;
    return presenter->palette[(color.r >> 3) << 10 | (color.g >> 3) << 5 | color.b >> 3];
}

/** Restricts a 16-color index to the eight that every terminal accepts as background. */
static uint32_t as_background(const Presenter *presenter, uint32_t color)
{
    return presenter->capabilities.color == COLOR_16 ? color & 7 : color;
}

/** Returns the block character whose filled parts are the set bits of `mask`, row by row from the top left. */
static uint32_t block_glyph(const Canvas *canvas, unsigned mask)
{
    static const uint16_t quadrants[16] = {
        ' ',    0x2598, 0x259d, 0x2580, 0x2596, 0x258c, 0x259e, 0x259b,
        0x2597, 0x259a, 0x2590, 0x259c, 0x2584, 0x2599, 0x259f, GLYPH_FULL,
    };
    if (canvas->sub_cols == 1)
        return mask == 1 ? 0x2580 : 0x2584;
    if (canvas->sub_rows == 2)
        return quadrants[mask];
    switch (mask) {
    case 0: return ' ';
    case 0x15: return 0x258c;
    case 0x2a: return 0x2590;
    case 0x3f: return GLYPH_FULL;
    default: return 0x1fb00 + mask - 1 - (mask > 0x15) - (mask > 0x2a);
    }
}

/** Returns the index of the entry of `pixels` farthest from `reference`. */
static int farthest_from(const Rgb *pixels, int count, Rgb reference)
{
    int best = 0;
    int best_distance = -1;
    for (int i = 0; i < count; i++) {
        int distance = color_distance(pixels[i], reference);
        if (distance > best_distance) {
            best_distance = distance;
            best = i;
        }
    }
    return best;
}

/** Returns the average of the `pixels` whose bit in `mask` is set; `mask` must not be 0. */
static Rgb average_of(const Rgb *pixels, int count, unsigned mask)
{
    int r = 0, g = 0, b = 0, used = 0;
    for (int i = 0; i < count; i++) {
        if (!(mask >> i & 1))
            continue;
        r += pixels[i].r;
        g += pixels[i].g;
        b += pixels[i].b;
        used++;
    }
    return (Rgb){(uint8_t)(r / used), (uint8_t)(g / used), (uint8_t)(b / used)};
}

/**
 * Splits `pixels` into two groups around their most different colors. Returns
 * the mask of the group holding the first pixel; it is `all` for a flat cell.
 */
static unsigned split_colors(const Rgb *pixels, int count, unsigned all)
{
    Rgb far = pixels[farthest_from(pixels, count, pixels[0])];
    if (color_distance(far, pixels[0]) == 0)
        return all;
    Rgb near = pixels[farthest_from(pixels, count, far)];
    unsigned mask = 0;
    for (int i = 0; i < count; i++)
        if (color_distance(pixels[i], near) <= color_distance(pixels[i], far))
            mask |= 1u << i;
    return mask & 1 ? mask : all & ~mask;
}

/** Combines the pixels and the text of the cell at `col`,`row` into one terminal cell. */
static PresentedCell compose(const Presenter *presenter, const Canvas *canvas, int col, int row)
{
    Rgb pixels[MAX_SUB_PIXELS];
    int count = 0;
    for (int y = 0; y < canvas->sub_rows; y++) {
        const Rgb *line = canvas->pixels + (row * canvas->sub_rows + y) * canvas->width + col * canvas->sub_cols;
        for (int x = 0; x < canvas->sub_cols; x++)
            pixels[count++] = line[x];
    }
    TextCell text = canvas->text[row * canvas->cols + col];
    unsigned all = (1u << count) - 1;

    if (presenter->capabilities.color == COLOR_MONO) {
        int level = rgb_luma(average_of(pixels, count, all)) * (int)(sizeof LUMA_RAMP - 1) / 256;
        return (PresentedCell){0, 0, (unsigned char)(text.character ? text.character : LUMA_RAMP[level])};
    }
    bool has_text = text.character && text.character != ' ';
    if (has_text || !presenter->capabilities.unicode) {
        uint32_t background = as_background(presenter, quantize(presenter, average_of(pixels, count, all)));
        return (PresentedCell){has_text ? quantize(presenter, text.color) : background, background,
                               has_text ? (unsigned char)text.character : ' '};
    }

    unsigned mask = split_colors(pixels, count, all);
    uint32_t foreground = quantize(presenter, average_of(pixels, count, mask));
    uint32_t background = mask == all ? foreground : quantize(presenter, average_of(pixels, count, all & ~mask));
    bool limited = presenter->capabilities.color == COLOR_16;
    if (foreground == background)
        return limited && foreground > 7 ? (PresentedCell){foreground, 0, GLYPH_FULL}
                                         : (PresentedCell){foreground, foreground, ' '};
    if (limited && background > 7 && foreground <= 7)
        return (PresentedCell){background, foreground, block_glyph(canvas, all & ~mask)};
    return (PresentedCell){foreground, as_background(presenter, background), block_glyph(canvas, mask)};
}

/** Appends the parameters that select `color` for the foreground or background. */
static void append_color(Presenter *presenter, uint32_t color, bool background)
{
    switch (presenter->capabilities.color) {
    case COLOR_TRUE:
        append_string(presenter, background ? "48;2;" : "38;2;");
        append_number(presenter, color >> 16);
        append_string(presenter, ";");
        append_number(presenter, color >> 8 & 255);
        append_string(presenter, ";");
        append_number(presenter, color & 255);
        break;
    case COLOR_256:
        append_string(presenter, background ? "48;5;" : "38;5;");
        append_number(presenter, color);
        break;
    case COLOR_16:
        append_number(presenter, (background ? 40 : 30) + (color & 7) + (color > 7 ? 60 : 0));
        break;
    case COLOR_MONO:
        break;
    }
}

/** Appends code point `glyph` encoded as UTF-8. */
static void append_glyph(Presenter *presenter, uint32_t glyph)
{
    char bytes[4];
    size_t length = 0;
    if (glyph < 0x80) {
        bytes[length++] = (char)glyph;
    } else {
        if (glyph < 0x10000) {
            bytes[length++] = (char)(0xe0 | glyph >> 12);
        } else {
            bytes[length++] = (char)(0xf0 | glyph >> 18);
            bytes[length++] = (char)(0x80 | (glyph >> 12 & 0x3f));
        }
        bytes[length++] = (char)(0x80 | (glyph >> 6 & 0x3f));
        bytes[length++] = (char)(0x80 | (glyph & 0x3f));
    }
    append(presenter, bytes, length);
}

/** Matches the front buffer to the canvas dimensions. */
static bool resize_front(Presenter *presenter, const Canvas *canvas)
{
    if (presenter->front && presenter->cols == canvas->cols && presenter->rows == canvas->rows)
        return true;
    PresentedCell *front = calloc((size_t)canvas->cols * (size_t)canvas->rows, sizeof *front);
    if (!front)
        return false;
    free(presenter->front);
    presenter->front = front;
    presenter->cols = canvas->cols;
    presenter->rows = canvas->rows;
    presenter->redraw = true;
    return true;
}

/** Appends every cell that changed since the last frame. */
static void append_changes(Presenter *presenter, const Canvas *canvas)
{
    uint32_t foreground = COLOR_UNSET;
    uint32_t background = COLOR_UNSET;
    bool colored = presenter->capabilities.color != COLOR_MONO;

    for (int row = 0; row < canvas->rows; row++) {
        int cursor = -1;
        for (int col = 0; col < canvas->cols; col++) {
            int index = row * canvas->cols + col;
            PresentedCell cell = compose(presenter, canvas, col, row);
            PresentedCell *previous = &presenter->front[index];
            if (!presenter->redraw && cell.glyph == previous->glyph && cell.background == previous->background &&
                cell.foreground == previous->foreground)
                continue;
            *previous = cell;

            if (cursor != col) {
                append_string(presenter, "\033[");
                append_number(presenter, (uint32_t)row + 1);
                append_string(presenter, ";");
                append_number(presenter, (uint32_t)col + 1);
                append_string(presenter, "H");
            }
            cursor = col + 1;

            bool set_foreground = colored && cell.glyph != ' ' && cell.foreground != foreground;
            bool set_background = colored && cell.background != background;
            if (set_foreground || set_background) {
                append_string(presenter, "\033[");
                if (set_foreground)
                    append_color(presenter, foreground = cell.foreground, false);
                if (set_foreground && set_background)
                    append_string(presenter, ";");
                if (set_background)
                    append_color(presenter, background = cell.background, true);
                append_string(presenter, "m");
            }
            append_glyph(presenter, cell.glyph);
        }
    }
}

bool presenter_encode(Presenter *presenter, const Canvas *canvas)
{
    presenter->length = 0;
    presenter->failed = false;
    if (!resize_front(presenter, canvas))
        return false;

    bool synchronized = presenter->capabilities.extended_protocols;
    if (synchronized)
        append_string(presenter, "\033[?2026h");
    if (presenter->redraw)
        append_string(presenter, "\033[0m\033[2J");
    size_t prologue = presenter->length;
    append_changes(presenter, canvas);
    if (presenter->length == prologue && !presenter->redraw)
        presenter->length = 0;
    else if (synchronized)
        append_string(presenter, "\033[?2026l");
    if (presenter->bell)
        append_string(presenter, "\a");

    presenter->bell = false;
    presenter->redraw = presenter->failed;
    return !presenter->failed;
}
