#ifndef TURBOTTY_VIEW_HUD_H
#define TURBOTTY_VIEW_HUD_H

#include "core/event.h"
#include "game/race.h"
#include "render/canvas.h"

enum { TIME_TEXT_SIZE = 16 };

/** In-race overlay; observes race events to show short announcements. */
typedef struct {
    char message[48];
    Rgb message_color;
    float message_time;
    float go_time;
} Hud;

/** Resets `hud` and subscribes it to race events on `bus`. */
bool hud_init(Hud *hud, EventBus *bus);

/** Removes pending announcements. */
void hud_reset(Hud *hud);

/** Ages announcements by `dt` seconds. */
void hud_advance(Hud *hud, float dt);

/** Draws the overlay for `race`; `best_lap` is the lap record or 0. */
void hud_draw(const Hud *hud, Canvas *canvas, const Race *race, double best_lap);

/** Formats `seconds` as m:ss.cc, or dashes when not positive. */
void format_time(char text[TIME_TEXT_SIZE], double seconds);

#endif
