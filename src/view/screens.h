#ifndef TURBOTTY_VIEW_SCREENS_H
#define TURBOTTY_VIEW_SCREENS_H

#include "game/championship.h"
#include "game/race.h"
#include "game/records.h"
#include "render/canvas.h"

enum { SCREEN_MIN_COLS = 60, SCREEN_MIN_ROWS = 20 };

typedef enum {
    MENU_CHAMPIONSHIP,
    MENU_SINGLE_RACE,
    MENU_TIME_TRIAL,
    MENU_TRACK,
    MENU_DIFFICULTY,
    MENU_RECORDS,
    MENU_CONTROLS,
    MENU_QUIT,
    MENU_ITEM_COUNT
} MenuItem;

/** Draws the animated title and the main menu over the current pixels; `seconds` drives the animation. */
void screen_menu(Canvas *canvas, MenuItem selected, int track, Difficulty difficulty, float seconds);

/** Draws the best times of every track. */
void screen_records(Canvas *canvas, const Records *records);

/** Draws key bindings; `release_events` tells whether held keys are detected. */
void screen_controls(Canvas *canvas, bool release_events);

/** Draws the pause menu with entry `selected` (0 resume, 1 restart, 2 leave). */
void screen_pause(Canvas *canvas, int selected, bool can_restart);

/** Draws the classification of `race`; `with_points` adds championship points. */
void screen_results(Canvas *canvas, const Race *race, const Records *records, bool with_points);

/** Draws the championship standings. */
void screen_standings(Canvas *canvas, const Championship *championship);

/** Draws a hint to enlarge the terminal; works at any size. */
void screen_too_small(Canvas *canvas);

#endif
