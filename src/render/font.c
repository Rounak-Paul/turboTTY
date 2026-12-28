#include "render/font.h"

#include <math.h>
#include <string.h>

/* Each glyph is five octal digits, top row first; every digit holds three pixels. */
static const unsigned short small_letters[26] = {
    025755, 065656, 034443, 065556, 074647, 074644, 034553, 055755, 072227,
    011152, 055655, 044447, 057755, 065555, 075557, 065644, 025563, 065655,
    034216, 072222, 055557, 055552, 055775, 055255, 055222, 071247,
};
static const unsigned short small_digits[10] = {
    075557, 026227, 071747, 071317, 055711, 074717, 074757, 071222, 075757, 075717,
};


/* Bold face: seven rows per glyph, six pixels per row, the leftmost in the highest bit. */
static const unsigned char bold_letters[26][7] = {
    {0x1e, 0x33, 0x33, 0x3f, 0x33, 0x33, 0x33}, {0x3e, 0x33, 0x33, 0x3e, 0x33, 0x33, 0x3e}, {0x1f, 0x30, 0x30, 0x30, 0x30, 0x30, 0x1f},
    {0x3e, 0x33, 0x33, 0x33, 0x33, 0x33, 0x3e}, {0x3f, 0x30, 0x30, 0x3e, 0x30, 0x30, 0x3f}, {0x3f, 0x30, 0x30, 0x3e, 0x30, 0x30, 0x30},
    {0x1f, 0x30, 0x30, 0x37, 0x33, 0x33, 0x1f}, {0x33, 0x33, 0x33, 0x3f, 0x33, 0x33, 0x33}, {0x1e, 0x0c, 0x0c, 0x0c, 0x0c, 0x0c, 0x1e},
    {0x0f, 0x03, 0x03, 0x03, 0x03, 0x33, 0x1e}, {0x33, 0x36, 0x3c, 0x38, 0x3c, 0x36, 0x33}, {0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x3f},
    {0x21, 0x33, 0x3f, 0x3f, 0x33, 0x33, 0x33}, {0x33, 0x3b, 0x3f, 0x3f, 0x37, 0x33, 0x33}, {0x1e, 0x33, 0x33, 0x33, 0x33, 0x33, 0x1e},
    {0x3e, 0x33, 0x33, 0x3e, 0x30, 0x30, 0x30}, {0x1e, 0x33, 0x33, 0x33, 0x37, 0x36, 0x1d}, {0x3e, 0x33, 0x33, 0x3e, 0x3c, 0x36, 0x33},
    {0x1f, 0x30, 0x30, 0x1e, 0x03, 0x03, 0x3e}, {0x3f, 0x0c, 0x0c, 0x0c, 0x0c, 0x0c, 0x0c}, {0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x1e},
    {0x33, 0x33, 0x33, 0x33, 0x33, 0x1e, 0x0c}, {0x33, 0x33, 0x33, 0x3f, 0x3f, 0x33, 0x21}, {0x33, 0x33, 0x1e, 0x0c, 0x1e, 0x33, 0x33},
    {0x33, 0x33, 0x33, 0x1e, 0x0c, 0x0c, 0x0c}, {0x3f, 0x03, 0x06, 0x0c, 0x18, 0x30, 0x3f},
};
static const unsigned char bold_digits[10][7] = {
    {0x1e, 0x33, 0x37, 0x3f, 0x3b, 0x33, 0x1e}, {0x0c, 0x1c, 0x3c, 0x0c, 0x0c, 0x0c, 0x3f}, {0x3e, 0x03, 0x03, 0x1e, 0x30, 0x30, 0x3f},
    {0x3e, 0x03, 0x03, 0x1e, 0x03, 0x03, 0x3e}, {0x33, 0x33, 0x33, 0x3f, 0x03, 0x03, 0x03}, {0x3f, 0x30, 0x3e, 0x03, 0x03, 0x03, 0x3e},
    {0x1e, 0x30, 0x30, 0x3e, 0x33, 0x33, 0x1e}, {0x3f, 0x03, 0x06, 0x0c, 0x18, 0x18, 0x18}, {0x1e, 0x33, 0x33, 0x1e, 0x33, 0x33, 0x1e},
    {0x1e, 0x33, 0x33, 0x1f, 0x03, 0x03, 0x1e},
};
static const unsigned char bold_exclamation[7] = {0x0c, 0x0c, 0x0c, 0x0c, 0x0c, 0x00, 0x0c};

enum { ADVANCE = 4, SMALL_WIDTH = 3, SMALL_HEIGHT = 5, BOLD_WIDTH = 6, BOLD_HEIGHT = 7 };

#define SHINE_PERIOD 3.5f
#define SHINE_SPEED 60.0f
#define SHINE_WIDTH 5.0f

/** Reports whether `canvas` has the horizontal resolution for the bold face. */
static bool is_fine(const Canvas *canvas)
{
    return canvas->sub_cols == 2;
}

/** Reports whether the small glyph of `character` covers `x`,`y`. */
static bool small_pixel(char character, int x, int y)
{
    unsigned glyph = 0;
    if (character >= 'A' && character <= 'Z')
        glyph = small_letters[character - 'A'];
    else if (character >= '0' && character <= '9')
        glyph = small_digits[character - '0'];
    else if (character == '!')
        glyph = 022202;
    return glyph >> (SMALL_WIDTH * SMALL_HEIGHT - 1 - y * SMALL_WIDTH - x) & 1;
}

/** Reports whether the bold glyph of `character` covers `x`,`y`. */
static bool bold_pixel(char character, int x, int y)
{
    const unsigned char *glyph = NULL;
    if (character >= 'A' && character <= 'Z')
        glyph = bold_letters[character - 'A'];
    else if (character >= '0' && character <= '9')
        glyph = bold_digits[character - '0'];
    else if (character == '!')
        glyph = bold_exclamation;
    return glyph && (glyph[y] >> (BOLD_WIDTH - 1 - x) & 1);
}

/** Returns the brightness of the sweeping highlight at `distance` units from its center. */
static float shine_at(float distance)
{
    return fmaxf(0, 1.0f - fabsf(distance) / SHINE_WIDTH);
}

/** Draws `text`; `shine` is the position of the highlight in units, relative to `x`. */
static void draw_text(Canvas *canvas, int x, int y, int scale, Rgb color, const char *text, float shine)
{
    bool fine = is_fine(canvas);
    int columns = fine ? BOLD_WIDTH : SMALL_WIDTH;
    int lines = fine ? BOLD_HEIGHT : SMALL_HEIGHT;
    int top = canvas_py(canvas, y);
    for (int i = 0; text[i]; i++) {
        int left = canvas_px(canvas, x + i * ADVANCE * scale);
        for (int line = 0; line < lines; line++)
            for (int column = 0; column < columns; column++) {
                if (!(fine ? bold_pixel(text[i], column, line) : small_pixel(text[i], column, line)))
                    continue;
                float across = (float)(i * ADVANCE * scale + column * scale / canvas->sub_cols + line * scale / 2);
                canvas_fill(canvas, left + column * scale, top + line * scale, scale, scale,
                            rgb_mix(color, (Rgb)RGB(0xffffff), shine_at(across - shine)));
            }
    }
}

int font_width(const char *text, int scale)
{
    int length = (int)strlen(text);
    return length ? (length * ADVANCE - 1) * scale : 0;
}

int font_height(const Canvas *canvas, int scale)
{
    if (!is_fine(canvas))
        return SMALL_HEIGHT * scale;
    return (BOLD_HEIGHT * scale * 2 + canvas->sub_rows - 1) / canvas->sub_rows;
}

void font_draw(Canvas *canvas, int x, int y, int scale, Rgb color, const char *text)
{
    draw_text(canvas, x, y, scale, color, text, -SHINE_WIDTH);
}

void font_draw_centered(Canvas *canvas, int y, int scale, Rgb color, Rgb shadow, const char *text)
{
    font_draw_shining(canvas, y, scale, color, shadow, text, 0);
}

void font_draw_shining(Canvas *canvas, int y, int scale, Rgb color, Rgb shadow, const char *text, float seconds)
{
    int x = (canvas->cols - font_width(text, scale)) / 2;
    draw_text(canvas, x + 1, canvas->coarse ? y : y + 1, scale, shadow, text, -SHINE_WIDTH);
    draw_text(canvas, x, y, scale, color, text, fmodf(seconds, SHINE_PERIOD) * SHINE_SPEED - SHINE_WIDTH);
}
