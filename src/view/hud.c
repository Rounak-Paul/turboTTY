#include "view/hud.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "render/font.h"
#include "render/sprite.h"

#define MESSAGE_SECONDS 2.6f
#define GO_SECONDS 1.0f
#define SPEED_TO_KMH 3.6f

static const Rgb white = RGB(0xffffff);
static const Rgb gray = RGB(0xb8c0d0);
static const Rgb yellow = RGB(0xffe040);
static const Rgb green = RGB(0x50ff70);
static const Rgb red = RGB(0xff5050);
static const Rgb cyan = RGB(0x50e0ff);
static const Rgb panel = RGB(0x080a14);

void format_time(char text[TIME_TEXT_SIZE], double seconds)
{
    if (seconds <= 0 || seconds >= 6000) {
        snprintf(text, TIME_TEXT_SIZE, "-:--.--");
        return;
    }
    int hundredths = (int)(seconds * 100.0);
    snprintf(text, TIME_TEXT_SIZE, "%d:%02d.%02d", hundredths / 6000, hundredths / 100 % 60, hundredths % 100);
}

/** Shows `text` for a short while. */
static void announce(Hud *hud, Rgb color, const char *text)
{
    snprintf(hud->message, sizeof hud->message, "%s", text);
    hud->message_color = color;
    hud->message_time = MESSAGE_SECONDS;
}

/** Observes race events and turns the player's into announcements. */
static void on_race_event(void *context, const Event *event)
{
    Hud *hud = context;
    const RaceEvent *race = &event->data.race;
    char text[sizeof hud->message];
    char time[TIME_TEXT_SIZE];

    if (event->type == EVENT_RACE_STARTED) {
        hud->go_time = GO_SECONDS;
        return;
    }
    if (race->car != PLAYER_CAR)
        return;
    format_time(time, race->time);
    if (event->type == EVENT_LAP_COMPLETED) {
        snprintf(text, sizeof text, "LAP %d   %s", race->lap, time);
        announce(hud, white, text);
    } else if (event->type == EVENT_RECORD_SET) {
        snprintf(text, sizeof text, "%s RECORD   %s", race->lap ? "LAP" : "RACE", time);
        announce(hud, green, text);
    }
}

bool hud_init(Hud *hud, EventBus *bus)
{
    memset(hud, 0, sizeof *hud);
    return event_bus_subscribe(bus, EVENT_RACE_STARTED, on_race_event, hud) &&
           event_bus_subscribe(bus, EVENT_LAP_COMPLETED, on_race_event, hud) &&
           event_bus_subscribe(bus, EVENT_RECORD_SET, on_race_event, hud);
}

void hud_reset(Hud *hud)
{
    memset(hud, 0, sizeof *hud);
}

void hud_advance(Hud *hud, float dt)
{
    hud->message_time = fmaxf(0, hud->message_time - dt);
    hud->go_time = fmaxf(0, hud->go_time - dt);
}

/** Draws position, lap, times and the lap progress of every car along the top. */
static void draw_status(Canvas *canvas, const Race *race, double best_lap)
{
    const Car *player = &race->cars[PLAYER_CAR];
    char text[64];
    char time[TIME_TEXT_SIZE];
    canvas_box(canvas, 0, 0, canvas->cols, 4, panel, 0.75f);

    int spacing = canvas->cols / 4;
    if (race->car_count > 1)
        snprintf(text, sizeof text, "POS %d/%d", race_position(race, PLAYER_CAR), race->car_count);
    else
        snprintf(text, sizeof text, "TIME TRIAL");
    canvas_text(canvas, 1, 0, yellow, text);
    snprintf(text, sizeof text, "LAP %d/%d", race_current_lap(race, PLAYER_CAR), race->track->laps);
    canvas_text(canvas, 1 + spacing, 0, white, text);
    format_time(time, player->finished ? player->finish_time : race->clock);
    snprintf(text, sizeof text, "TIME %s", time);
    canvas_text(canvas, 1 + spacing * 2 - 3, 0, white, text);
    format_time(time, best_lap);
    snprintf(text, sizeof text, "BEST %s", time);
    canvas_text(canvas, canvas->cols - (int)strlen(text) - 1, 0, gray, text);

    canvas_box(canvas, 1, 3, canvas->cols - 2, 1, (Rgb)RGB(0x404858), 1.0f);
    for (int i = race->car_count - 1; i >= 0; i--) {
        float ratio = track_wrap(race->track, race->cars[i].progress) / race->track->length;
        canvas_box(canvas, 1 + (int)(ratio * (float)(canvas->cols - 3)), 2, i == PLAYER_CAR ? 2 : 1, 2, race_car_color(i), 1.0f);
    }
}

/** Draws the speedometer in the lower left corner. */
static void draw_speed(Canvas *canvas, const Car *player)
{
    static const float gear_tops[] = {17, 31, 45, 58, 71};
    char text[24];
    int gear = 1;
    for (size_t i = 0; i < sizeof gear_tops / sizeof *gear_tops && player->speed > gear_tops[i]; i++)
        gear++;

    if (canvas->coarse) {
        snprintf(text, sizeof text, "%3d KM/H  G%d", (int)(player->speed * SPEED_TO_KMH), gear);
        canvas_box(canvas, 0, canvas->rows * 2 - 2, 15, 2, panel, 0.8f);
        canvas_text(canvas, 1, canvas->rows - 1, white, text);
        return;
    }

    int scale = canvas->rows >= 45 && canvas->cols >= 140 ? 2 : 1;
    int digits_height = font_height(canvas, scale) + 1;
    int panel_height = digits_height + 3 + (digits_height + 1) % 2;
    int top = canvas->rows * 2 - panel_height;
    canvas_box(canvas, 0, top, 12 * scale + 3, panel_height, panel, 0.7f);
    snprintf(text, sizeof text, "%3d", (int)(player->speed * SPEED_TO_KMH));
    font_draw(canvas, 2, top + 1, scale, player->boost_time > 0 ? cyan : player->off_road ? red : white, text);
    snprintf(text, sizeof text, "KM/H  G%d", gear);
    canvas_text(canvas, 2, canvas->rows - 1, gray, text);
}

/** Draws the nitro gauge in the lower right corner. */
static void draw_boost(Canvas *canvas, const Car *player)
{
    int width = canvas->cols / 6 < 10 ? 10 : canvas->cols / 6;
    int left = canvas->cols - width - 2;
    float level = player->boost_time > 0 ? player->boost_time / BOOST_DURATION : player->boost_charge;
    bool ready = player->boost_charge >= 1.0f;
    canvas_box(canvas, left - 1, canvas->rows * 2 - 4, width + 3, 4, panel, 0.7f);
    canvas_text(canvas, left, canvas->rows - 2, player->drafting ? green : ready ? cyan : gray,
                player->drafting ? "DRAFT" : ready ? "NITRO OK" : "NITRO");
    canvas_box(canvas, left, canvas->rows * 2 - 2, width, 1, (Rgb)RGB(0x303848), 1.0f);
    canvas_box(canvas, left, canvas->rows * 2 - 2, (int)(level * (float)width), 1,
                player->boost_time > 0 ? (Rgb)RGB(0xff8020) : cyan, 1.0f);
}

/** Draws `text` on a darkened strip centered on `row`. */
static void draw_banner(Canvas *canvas, int row, Rgb color, const char *text)
{
    int width = (int)strlen(text) + 4;
    canvas_box(canvas, (canvas->cols - width) / 2, row * 2, width, 2, panel, 0.8f);
    canvas_text_centered(canvas, row, color, text);
}

/** Draws the start lights: one more red light per second, all green for the start. */
static void draw_start_lights(Canvas *canvas, int lit, bool go)
{
    enum { LIGHTS = 3 };
    int size = canvas->rows / 4;
    int gap = size / 4 + 1;
    int width = LIGHTS * size + (LIGHTS + 1) * gap;
    int left = (canvas->cols - width) / 2;
    int top = 9;
    canvas_box(canvas, left, top, width, size + gap * 2, panel, 0.85f);
    for (int i = 0; i < LIGHTS; i++) {
        float center = (float)(left + gap + i * (size + gap)) + (float)size / 2;
        sprite_draw(canvas, SPRITE_LIGHT, &(SpriteDraw){
            .center_x = center * (float)canvas->sub_cols,
            .base_y = (float)canvas_py(canvas, top + gap + size),
            .width = (float)canvas_px(canvas, size),
            .height = (float)canvas_py(canvas, size),
            .clip_y = canvas->height,
            .body = go ? green : i < lit ? red : (Rgb)RGB(0x303440),
        });
    }
}

void hud_draw(const Hud *hud, Canvas *canvas, const Race *race, double best_lap)
{
    const Car *player = &race->cars[PLAYER_CAR];
    draw_status(canvas, race, best_lap);
    draw_speed(canvas, player);
    draw_boost(canvas, player);

    int scale = canvas->rows / 10 < 2 ? 2 : canvas->rows / 10;
    int y = canvas->rows / 5 * 2;
    char text[24];
    if (race->phase == RACE_COUNTDOWN) {
        int remaining = (int)ceil(-race->clock);
        if (!canvas->coarse) {
            draw_start_lights(canvas, COUNTDOWN_SECONDS + 1 - remaining, false);
        } else if (remaining <= COUNTDOWN_SECONDS) {
            snprintf(text, sizeof text, "%d", remaining);
            font_draw_centered(canvas, y, scale, remaining == 1 ? yellow : red, panel, text);
        }
        draw_banner(canvas, 3, white, race->track->name);
        return;
    }
    if (hud->go_time > 0 && !canvas->coarse)
        draw_start_lights(canvas, 0, true);
    else if (hud->go_time > 0)
        font_draw_centered(canvas, y, scale, green, panel, "GO!");
    if (race->phase == RACE_FINISHED)
        font_draw_centered(canvas, y, scale, yellow, panel, "FINISH");
    if (hud->message_time > 0)
        draw_banner(canvas, 3, hud->message_color, hud->message);
    else if (player->off_road && race->phase == RACE_RUNNING)
        draw_banner(canvas, 3, red, "OFF ROAD");
}
