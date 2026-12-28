#include "view/screens.h"

#include <stdio.h>
#include <string.h>

#include "render/font.h"
#include "render/sprite.h"
#include "view/hud.h"

static const Rgb white = RGB(0xffffff);
static const Rgb gray = RGB(0xb0b8c8);
static const Rgb yellow = RGB(0xffe040);
static const Rgb cyan = RGB(0x50e0ff);
static const Rgb red = RGB(0xff5050);
static const Rgb panel = RGB(0x080a14);
static const Rgb border = RGB(0xe03050);

/** Draws a centered panel of `cols` by `rows` cells and returns its top row. */
static int draw_panel(Canvas *canvas, int cols, int rows, int top)
{
    int left = (canvas->cols - cols) / 2;
    canvas_box(canvas, left, top * 2, cols, rows * 2, panel, 0.86f);
    canvas_box(canvas, left, top * 2, cols, 1, border, 1.0f);
    canvas_box(canvas, left, (top + rows) * 2 - 1, cols, 1, border, 1.0f);
    return top;
}

/** Draws a vertically centered panel with a title and returns the first content row. */
static int draw_titled_panel(Canvas *canvas, int cols, int content_rows, const char *title)
{
    int rows = content_rows + 6;
    int top = draw_panel(canvas, cols, rows, (canvas->rows - rows) / 2);
    canvas_text_centered(canvas, top + 1, yellow, title);
    return top + 3;
}

/** Draws a trophy on both sides of the title of a panel of `cols` cells whose content starts at `top`. */
static void draw_trophies(Canvas *canvas, int cols, int top)
{
    enum { WIDTH = 6, HEIGHT = 5 };
    if (canvas->coarse)
        return;
    for (int side = -1; side <= 1; side += 2)
        sprite_draw(canvas, SPRITE_TROPHY, &(SpriteDraw){
            .center_x = ((float)canvas->cols + (float)(side * (cols - WIDTH - 4))) / 2 * (float)canvas->sub_cols,
            .base_y = (float)canvas_py(canvas, top * 2),
            .width = (float)canvas_px(canvas, WIDTH),
            .height = (float)canvas_py(canvas, HEIGHT),
            .clip_y = canvas->height,
        });
}

/** Draws the key hint below `rows` content rows that start at `top`. */
static void draw_hint(Canvas *canvas, int top, int rows, const char *hint)
{
    canvas_text_centered(canvas, top + rows + 1, gray, hint);
}

void screen_menu(Canvas *canvas, MenuItem selected, int track, Difficulty difficulty, float seconds)
{
    static const char *const labels[MENU_ITEM_COUNT] = {
        "CHAMPIONSHIP", "SINGLE RACE", "TIME TRIAL", "TRACK", "RIVALS", "RECORDS", "CONTROLS", "QUIT",
    };
    int scale = canvas->rows >= 30 && canvas->cols >= 76 ? 2 : 1;
    if (canvas->rows >= 44 && canvas->cols >= 140)
        scale = 3;
    int menu_rows = MENU_ITEM_COUNT + 2;
    if (canvas->coarse && canvas->rows >= 22 && canvas->cols >= 76 && scale < 2)
        scale = 2;
    int title_height = font_height(canvas, scale);
    int title_rows = (title_height + 3) / 2;
    int title_top = (canvas->rows - title_rows - menu_rows - 3) / 2;
    int title_width = font_width("TURBOTTY", scale) + 8;
    canvas_box(canvas, (canvas->cols - title_width) / 2, title_top * 2 - 1, title_width, title_height + 3, panel, 0.7f);
    if (canvas->coarse && scale == 1)
        canvas_text_centered(canvas, title_top + 1, yellow, "T U R B O T T Y");
    else
        font_draw_shining(canvas, title_top * 2, scale, yellow, border, "TURBOTTY", seconds);

    int top = draw_panel(canvas, 40, menu_rows, title_top + title_rows + 1);
    for (int i = 0; i < MENU_ITEM_COUNT; i++) {
        char text[48];
        bool active = i == (int)selected;
        const char *value = i == MENU_TRACK ? track_name(track) : i == MENU_DIFFICULTY ? difficulty_name(difficulty) : NULL;
        if (value)
            snprintf(text, sizeof text, "%c %-10s < %-12s >", active ? '>' : ' ', labels[i], value);
        else
            snprintf(text, sizeof text, "%c %-27s", active ? '>' : ' ', labels[i]);
        canvas_text(canvas, (canvas->cols - 29) / 2, top + 1 + i, active ? cyan : white, text);
    }
    static const char hint[] = "ARROWS/WASD  ENTER SELECT  Q QUIT";
    int hint_row = top + menu_rows + 1;
    int hint_width = (int)sizeof hint + 1;
    canvas_box(canvas, (canvas->cols - hint_width) / 2, hint_row * 2, hint_width, 2, panel, 0.7f);
    canvas_text_centered(canvas, hint_row, gray, hint);
}

void screen_records(Canvas *canvas, const Records *records)
{
    int row = draw_titled_panel(canvas, 50, TRACK_COUNT + 1, "RECORDS");
    int left = (canvas->cols - 42) / 2;
    char text[64];
    canvas_text(canvas, left, row, gray, "TRACK            BEST LAP     BEST RACE");
    for (int i = 0; i < TRACK_COUNT; i++) {
        char lap[TIME_TEXT_SIZE], race[TIME_TEXT_SIZE];
        format_time(lap, records->tracks[i].lap);
        format_time(race, records->tracks[i].race);
        snprintf(text, sizeof text, "%-15s  %-11s  %s", track_name(i), lap, race);
        canvas_text(canvas, left, row + 1 + i, white, text);
    }
    draw_hint(canvas, row, TRACK_COUNT + 1, "ENTER BACK");
}

void screen_controls(Canvas *canvas, bool release_events)
{
    static const char *const lines[] = {
        "STEER       LEFT / RIGHT   or  A / D",
        "THROTTLE    UP             or  W",
        "BRAKE       DOWN           or  S",
        "NITRO       SPACE          or  N",
        "PAUSE       P / ESC / Q",
        "",
        "Draft behind rivals to refill nitro 3x.",
        "Brake or lift before arrow signs.",
    };
    enum { LINE_COUNT = sizeof lines / sizeof *lines };
    int row = draw_titled_panel(canvas, 54, LINE_COUNT + 2, "CONTROLS");
    int left = (canvas->cols - 44) / 2;
    for (int i = 0; i < LINE_COUNT; i++)
        canvas_text(canvas, left, row + i, i < 5 ? white : cyan, lines[i]);
    canvas_text(canvas, left, row + LINE_COUNT + 1, gray,
                release_events ? "Terminal reports held keys: full control." : "Basic terminal: throttle is automatic.");
    draw_hint(canvas, row, LINE_COUNT + 2, "ENTER BACK");
}

void screen_pause(Canvas *canvas, int selected, bool can_restart)
{
    const char *const labels[3] = {"RESUME", can_restart ? "RESTART" : "RESTART (NOT IN SEASON)", "LEAVE RACE"};
    int row = draw_titled_panel(canvas, 40, 3, "PAUSED");
    for (int i = 0; i < 3; i++) {
        char text[40];
        snprintf(text, sizeof text, "%c %s", i == selected ? '>' : ' ', labels[i]);
        canvas_text(canvas, (canvas->cols - 24) / 2, row + i, i == 1 && !can_restart ? gray : i == selected ? cyan : white, text);
    }
    draw_hint(canvas, row, 3, "ENTER SELECT");
}

void screen_results(Canvas *canvas, const Race *race, const Records *records, bool with_points)
{
    int order[RACE_MAX_CARS];
    race_order(race, order);
    char title[48];
    snprintf(title, sizeof title, "%s - RESULTS", race->track->name);
    int row = draw_titled_panel(canvas, 54, race->car_count + 1, title);
    int left = (canvas->cols - 46) / 2;
    if (order[0] == PLAYER_CAR && race->car_count > 1)
        draw_trophies(canvas, 54, row);
    double winner = race->cars[order[0]].finish_time;
    char text[80];

    canvas_text(canvas, left, row, gray, with_points ? "    DRIVER    TIME         BEST LAP     POINTS"
                                                     : "    DRIVER    TIME         BEST LAP");
    for (int i = 0; i < race->car_count; i++) {
        const Car *car = &race->cars[order[i]];
        char time[TIME_TEXT_SIZE], lap[TIME_TEXT_SIZE], points[16] = "";
        if (car->finished && i > 0 && car->finish_time - winner < 1000)
            snprintf(time, sizeof time, "+%.2f", car->finish_time - winner);
        else if (car->finished)
            format_time(time, car->finish_time);
        else
            snprintf(time, sizeof time, "RUNNING");
        format_time(lap, car->best_lap);
        if (with_points)
            snprintf(points, sizeof points, "+%d", championship_points_for(i + 1));
        snprintf(text, sizeof text, "%d   %-8s  %-11s  %-11s  %s", i + 1, race_driver_name(order[i]), time, lap, points);
        canvas_text(canvas, left, row + 1 + i, order[i] == PLAYER_CAR ? cyan : white, text);
    }
    draw_hint(canvas, row, race->car_count + 1, "ENTER CONTINUE");
    if (records->save_failed)
        canvas_text_centered(canvas, row + race->car_count + 1, red, "RECORDS COULD NOT BE SAVED");
}

void screen_standings(Canvas *canvas, const Championship *championship)
{
    int order[RACE_MAX_CARS];
    championship_order(championship, order);
    bool complete = championship_complete(championship);
    char text[64];
    if (complete)
        snprintf(text, sizeof text, "%s", order[0] == PLAYER_CAR ? "YOU ARE THE CHAMPION!" : "FINAL STANDINGS");
    else
        snprintf(text, sizeof text, "STANDINGS AFTER ROUND %d/%d", championship->round, TRACK_COUNT);
    int row = draw_titled_panel(canvas, 44, RACE_MAX_CARS + 1, text);
    int left = (canvas->cols - 26) / 2;
    if (complete && order[0] == PLAYER_CAR)
        draw_trophies(canvas, 44, row);
    for (int i = 0; i < RACE_MAX_CARS; i++) {
        snprintf(text, sizeof text, "%d   %-12s  %3d PTS", i + 1, race_driver_name(order[i]), championship->points[order[i]]);
        canvas_text(canvas, left, row + i, order[i] == PLAYER_CAR ? cyan : white, text);
    }
    if (!complete) {
        snprintf(text, sizeof text, "ENTER: NEXT RACE - %s", track_name(championship->round));
        draw_hint(canvas, row, RACE_MAX_CARS + 1, text);
    } else {
        draw_hint(canvas, row, RACE_MAX_CARS + 1, "ENTER MAIN MENU");
    }
}

void screen_too_small(Canvas *canvas)
{
    char text[48];
    canvas_clear(canvas, panel);
    snprintf(text, sizeof text, "NEED %dx%d", SCREEN_MIN_COLS, SCREEN_MIN_ROWS);
    canvas_text_centered(canvas, canvas->rows / 2, white, text);
    snprintf(text, sizeof text, "NOW %dx%d", canvas->cols, canvas->rows);
    canvas_text_centered(canvas, canvas->rows / 2 + 1, gray, text);
}
