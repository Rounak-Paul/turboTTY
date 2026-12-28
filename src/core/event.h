#ifndef TURBOTTY_CORE_EVENT_H
#define TURBOTTY_CORE_EVENT_H

#include <stdbool.h>

typedef enum {
    KEY_NONE,
    KEY_UP,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_CONFIRM,
    KEY_BOOST,
    KEY_BACK,
    KEY_PAUSE,
    KEY_INTERRUPT,
    KEY_SUSPEND,
    KEY_COUNT
} Key;

typedef enum { KEY_ACTION_PRESS, KEY_ACTION_REPEAT, KEY_ACTION_RELEASE } KeyAction;

typedef enum {
    EVENT_KEY,
    EVENT_KEY_RELEASE_AVAILABLE,
    EVENT_FOCUS_LOST,
    EVENT_COUNTDOWN,
    EVENT_RACE_STARTED,
    EVENT_LAP_COMPLETED,
    EVENT_CAR_FINISHED,
    EVENT_COLLISION,
    EVENT_BOOST,
    EVENT_RECORD_SET,
    EVENT_TYPE_COUNT
} EventType;

/** Payload of EVENT_KEY. */
typedef struct {
    Key key;
    KeyAction action;
} KeyEvent;

/** Payload of race events; `lap` is 1-based and 0 when the whole race is meant. */
typedef struct {
    int track;
    int car;
    int lap;
    int count;
    double time;
} RaceEvent;

typedef struct {
    EventType type;
    union {
        KeyEvent key;
        RaceEvent race;
    } data;
} Event;

typedef void (*EventHandler)(void *context, const Event *event);

enum { EVENT_MAX_SUBSCRIBERS = 6 };

typedef struct {
    EventHandler handler;
    void *context;
} EventSubscriber;

/** Synchronous observer registry. Subscribers run in subscription order. */
typedef struct {
    EventSubscriber subscribers[EVENT_TYPE_COUNT][EVENT_MAX_SUBSCRIBERS];
    int counts[EVENT_TYPE_COUNT];
} EventBus;

/** Clears every subscription of `bus`. */
void event_bus_init(EventBus *bus);

/**
 * Registers `handler` for events of `type`; `context` is passed back to it.
 * Returns false when the arguments are invalid or the type has no free slot.
 */
bool event_bus_subscribe(EventBus *bus, EventType type, EventHandler handler, void *context);

/** Delivers `event` to its subscribers. A NULL `bus` discards the event. */
void event_bus_publish(const EventBus *bus, const Event *event);

#endif
