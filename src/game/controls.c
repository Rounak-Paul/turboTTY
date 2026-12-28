#include "game/controls.h"

#include <string.h>

#define FIRST_PRESS_WINDOW 0.25f
#define REPEAT_WINDOW 0.17f
#define REPEAT_GAP 0.6f

/** Returns the key whose effect contradicts `key`. */
static Key opposite(Key key)
{
    switch (key) {
    case KEY_LEFT: return KEY_RIGHT;
    case KEY_RIGHT: return KEY_LEFT;
    case KEY_UP: return KEY_DOWN;
    case KEY_DOWN: return KEY_UP;
    default: return KEY_NONE;
    }
}

/** Observes key events and updates held state or press windows. */
static void on_key(void *context, const Event *event)
{
    Controls *controls = context;
    Key key = event->data.key.key;
    KeyAction action = event->data.key.action;

    if (key == KEY_BOOST && action == KEY_ACTION_PRESS)
        controls->boost_requested = true;
    if (controls->release_events) {
        controls->held[key] = action != KEY_ACTION_RELEASE;
        return;
    }
    controls->window[key] = controls->idle[key] < REPEAT_GAP ? REPEAT_WINDOW : FIRST_PRESS_WINDOW;
    controls->idle[key] = 0;
    controls->window[opposite(key)] = 0;
}

/** Observes the terminal confirming key-release reporting. */
static void on_release_available(void *context, const Event *event)
{
    (void)event;
    Controls *controls = context;
    controls_release_all(controls);
    controls->release_events = true;
}

bool controls_init(Controls *controls, EventBus *bus)
{
    memset(controls, 0, sizeof *controls);
    controls_release_all(controls);
    return event_bus_subscribe(bus, EVENT_KEY, on_key, controls) &&
           event_bus_subscribe(bus, EVENT_KEY_RELEASE_AVAILABLE, on_release_available, controls);
}

void controls_release_all(Controls *controls)
{
    controls->boost_requested = false;
    for (int key = 0; key < KEY_COUNT; key++) {
        controls->held[key] = false;
        controls->window[key] = 0;
        controls->idle[key] = REPEAT_GAP;
    }
}

void controls_advance(Controls *controls, float dt)
{
    for (int key = 0; key < KEY_COUNT; key++) {
        controls->window[key] = controls->window[key] > dt ? controls->window[key] - dt : 0;
        controls->idle[key] = controls->idle[key] < REPEAT_GAP ? controls->idle[key] + dt : REPEAT_GAP;
    }
}

/** Reports whether `key` currently counts as pressed. */
static bool is_down(const Controls *controls, Key key)
{
    return controls->release_events ? controls->held[key] : controls->window[key] > 0;
}

DriverInput controls_read(Controls *controls)
{
    bool braking = is_down(controls, KEY_DOWN);
    bool accelerating = controls->release_events ? is_down(controls, KEY_UP) : !braking;
    DriverInput input = {
        .steer = (is_down(controls, KEY_RIGHT) ? 1.0f : 0.0f) - (is_down(controls, KEY_LEFT) ? 1.0f : 0.0f),
        .throttle = accelerating ? 1.0f : 0.0f,
        .brake = braking ? 1.0f : 0.0f,
        .boost = controls->boost_requested,
    };
    controls->boost_requested = false;
    return input;
}
