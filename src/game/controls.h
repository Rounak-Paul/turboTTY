#ifndef TURBOTTY_GAME_CONTROLS_H
#define TURBOTTY_GAME_CONTROLS_H

#include "core/event.h"
#include "game/race.h"

/**
 * Turns key events into driver input. Terminals that report key releases get
 * true held keys; on all others a press is held for a short window that key
 * repeat keeps extending, and the throttle is applied automatically.
 */
typedef struct {
    bool release_events;
    bool boost_requested;
    bool held[KEY_COUNT];
    float window[KEY_COUNT];
    float idle[KEY_COUNT];
} Controls;

/** Resets `controls` and subscribes it to key events on `bus`. */
bool controls_init(Controls *controls, EventBus *bus);

/** Forgets every pressed key. */
void controls_release_all(Controls *controls);

/** Ages press windows by `dt` seconds. */
void controls_advance(Controls *controls, float dt);

/** Returns the current driver input and consumes a pending boost request. */
DriverInput controls_read(Controls *controls);

#endif
