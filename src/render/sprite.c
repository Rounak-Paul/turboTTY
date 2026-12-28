#include "render/sprite.h"

#include <math.h>

typedef struct {
    int width;
    int height;
    const char *const *rows;
} SpriteArt;

static const char *const car_rows[] = {
    "......hhhhhhhhhhhhhhhhhhhh......",
    ".....hggggggggggggggGGGgggh.....",
    ".....hgggggggggggggggGGGggh.....",
    "....hgggggggggggggggggGGGggh....",
    "..BBBggggggggggggggggggGGggBBB..",
    ".BBBBBBBBBBBBBBBBBBBBBBBBBBBBBB.",
    "BhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhB",
    "BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB",
    "BRRRRRRBddddddddddddddddBRRRRRRB",
    "BROOORRBdddwwwwwwwwwwdddBRROOORB",
    "BRRRRRRBdddwwwwwwwwwwdddBRRRRRRB",
    "BBBBBBBBBBBBBBBBBBBBBBBBBBBBBBBB",
    "dddddddddddddddddddddddddddddddd",
    "kkkkkdddeeedddkkkkdddeeedddkkkkk",
    "kkkkkk.deeed........deeed.kkkkkk",
    "kkkkkk....................kkkkkk",
};
static const char *const pine_rows[] = {
    "....p....", "...ppp...", "...pPp...", "..ppPpp..", "...pPp...", "..ppPpp..", ".pppPppp.",
    "..ppPpp..", ".pppPppp.", "ppppPpppp", "....t....", "....t....", "....t....",
};
static const char *const palm_rows[] = {
    "...LL...LL...", ".LLLLLlLLLLL.", "LLL.LLlLL.LLL", "LL.LLLtLLL.LL", "L..LL.t.LL..L", "L..L..tt.L..L",
    "......tt.....", ".......t.....", ".......tt....", ".......tt....", ".......tt....", "......ttt....",
};
static const char *const cactus_rows[] = {
    "...cCc...", "...cCc...", "c..cCc...", "c..cCc..c", "cc.cCc..c", ".cccCc.cc",
    "...cCccc.", "...cCc...", "...cCc...", "...cCc...", "...cCc...",
};
static const char *const rock_rows[] = {
    "...sss....", "..sSSss...", ".sSSssssr.", "sSSssssrrr", "sSssssrrrr", "ssssrrrrrr",
};
static const char *const building_rows[] = {
    ".....u......", ".....u......", "uuuuuuuuuuuu", "uyuuyuyuuyuu", "uuuuuuuuuuuu", "uyuyuuuyuyuu", "uuuuuuuuuuuu",
    "uuuyuyuuuyuu", "uuuuuuuuuuuu", "uyuuuyuyuyuu", "uuuuuuuuuuuu", "uyuyuyuuuuuu", "uuuuuuuuuuuu", "uuuyuuuyuyuu",
    "uuuuuuuuuuuu", "uyuyuyuyuuuu", "uuuuuuuuuuuu", "uuuuuuuuuuuu",
};
static const char *const lamp_rows[] = {
    "YYYmmmm", "yyy...m", "......m", "......m", "......m", "......m", "......m",
    "......m", "......m", "......m", "......m", "......m", "......m", "......m",
};
static const char *const sign_rows[] = {
    "RRRRRRRRR", "RwwRRRRRR", "RRwwRRwwR", "RRRwwRRww", "RRwwRRwwR", "RwwRRRRRR", "RRRRRRRRR", "..m...m..", "..m...m..",
};

static const char *const light_rows[] = {
    "...BBBB...",
    ".BBhhBBBB.",
    ".BhhBBBBB.",
    "BBhBBBBBBB",
    "BBBBBBBBBB",
    "BBBBBBBBBB",
    "BBBBBBBBBd",
    ".BBBBBBBd.",
    ".BBBBBBdd.",
    "...BBdd...",
};
static const char *const trophy_rows[] = {
    "YYyyyyyyyyyo",
    "y.Yyyyyyyo.o",
    "y.Yyyyyyyo.o",
    "yyYyyyyyyooo",
    "..yyyyyyyo..",
    "...yyyyyo...",
    "....yyyo....",
    ".....yo.....",
    ".....yo.....",
    "...yyyyoo...",
    "..tttttttt..",
    "..tttttttt..",
};

static const SpriteArt sprites[SPRITE_COUNT] = {
    [SPRITE_CAR] = {32, 16, car_rows},          [SPRITE_PINE] = {9, 13, pine_rows},
    [SPRITE_PALM] = {13, 12, palm_rows},        [SPRITE_CACTUS] = {9, 11, cactus_rows},
    [SPRITE_ROCK] = {10, 6, rock_rows},         [SPRITE_BUILDING] = {12, 18, building_rows},
    [SPRITE_LAMP] = {7, 14, lamp_rows},         [SPRITE_SIGN] = {9, 9, sign_rows},
    [SPRITE_LIGHT] = {10, 10, light_rows},      [SPRITE_TROPHY] = {12, 12, trophy_rows},
};

/** Resolves an art character to its color for this draw. */
static Rgb art_color(char code, const SpriteDraw *draw)
{
    static const Rgb black = RGB(0x101014);
    static const Rgb white = RGB(0xffffff);
    switch (code) {
    case 'B': return draw->body;
    case 'h': return rgb_mix(draw->body, white, 0.35f);
    case 'd': return rgb_mix(draw->body, black, 0.55f);
    case 'g': return (Rgb)RGB(0x1c2a3c);
    case 'G': return (Rgb)RGB(0x7fa6c8);
    case 'R': return draw->braking ? (Rgb)RGB(0xff4030) : (Rgb)RGB(0xb01018);
    case 'O': return draw->braking ? (Rgb)RGB(0xffb090) : (Rgb)RGB(0xe03038);
    case 'o': return (Rgb)RGB(0xc08820);
    case 'w': return (Rgb)RGB(0xf0f0f0);
    case 'e': return (Rgb)RGB(0x9098a0);
    case 'p': return (Rgb)RGB(0x1f6b34);
    case 'P': return (Rgb)RGB(0x2f8f48);
    case 'L': return (Rgb)RGB(0x2da84a);
    case 'l': return (Rgb)RGB(0x1c7a34);
    case 't': return (Rgb)RGB(0x7a5230);
    case 'c': return (Rgb)RGB(0x3c8a3a);
    case 'C': return (Rgb)RGB(0x62b050);
    case 's': return (Rgb)RGB(0x8a8078);
    case 'S': return (Rgb)RGB(0xb4a89c);
    case 'r': return (Rgb)RGB(0x5c544e);
    case 'u': return (Rgb)RGB(0x2a2c48);
    case 'y': return (Rgb)RGB(0xffd866);
    case 'Y': return (Rgb)RGB(0xfff2b0);
    case 'm': return (Rgb)RGB(0x767c88);
    default: return black;
    }
}

/** Returns the art character at `x`,`y`, or '.' outside of the art. */
static char art_at(const SpriteArt *art, int x, int y)
{
    return x < 0 || y < 0 || x >= art->width || y >= art->height ? '.' : art->rows[y][x];
}

/**
 * Samples the art at double resolution using the Scale2x rule, which rounds
 * stair-stepped edges without inventing colors. `x` and `y` are in half pixels.
 */
static char sample_smooth(const SpriteArt *art, int x, int y)
{
    int column = x / 2, line = y / 2;
    int across = x % 2 ? 1 : -1, down = y % 2 ? 1 : -1;
    char side = art_at(art, column + across, line);
    char vertical = art_at(art, column, line + down);
    if (side == vertical && side != art_at(art, column, line - down) && vertical != art_at(art, column - across, line))
        return side;
    return art_at(art, column, line);
}

void sprite_draw(Canvas *canvas, SpriteId id, const SpriteDraw *draw)
{
    const SpriteArt *art = &sprites[id];
    if (draw->width < 0.6f || draw->height < 0.6f)
        return;
    float left = draw->center_x - draw->width / 2;
    float top = draw->base_y - draw->height;
    int first_y = (int)fmaxf(0, ceilf(top - 0.5f));
    int last_y = (int)fminf((float)(draw->clip_y < canvas->height ? draw->clip_y : canvas->height), roundf(draw->base_y));

    for (int y = first_y; y < last_y; y++) {
        float v = ((float)y + 0.5f - top) / draw->height;
        int art_y = (int)(v * (float)art->height * 2.0f);
        if (art_y < 0 || art_y >= art->height * 2)
            continue;
        float row_left = left + draw->lean * (1.0f - v);
        int first_x = (int)fmaxf(0, ceilf(row_left - 0.5f));
        int last_x = (int)fminf((float)canvas->width, ceilf(row_left + draw->width - 0.5f));
        for (int x = first_x; x < last_x; x++) {
            int art_x = (int)(((float)x + 0.5f - row_left) / draw->width * (float)art->width * 2.0f);
            if (art_x < 0 || art_x >= art->width * 2)
                continue;
            char code = sample_smooth(art, draw->mirrored ? art->width * 2 - 1 - art_x : art_x, art_y);
            if (code != '.')
                canvas->pixels[y * canvas->width + x] = rgb_mix(art_color(code, draw), draw->haze, draw->haze_amount);
        }
    }
}
