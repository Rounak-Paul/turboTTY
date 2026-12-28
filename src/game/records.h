#ifndef TURBOTTY_GAME_RECORDS_H
#define TURBOTTY_GAME_RECORDS_H

#include "core/event.h"
#include "game/track.h"

enum { RECORDS_MAX_PATH = 1024 };

/** Best player times in seconds; 0 means unset. */
typedef struct {
    double lap;
    double race;
} TrackRecord;

/** Persistent best times, updated by observing race events. */
typedef struct {
    EventBus *bus;
    char path[RECORDS_MAX_PATH];
    bool save_failed;
    TrackRecord tracks[TRACK_COUNT];
} Records;

/**
 * Loads records from `path`, or from the per-user data directory when `path` is
 * NULL, and subscribes to race events on `bus`. Missing or malformed data is
 * treated as unset. Returns false when the subscription failed.
 */
bool records_init(Records *records, EventBus *bus, const char *path);

/** Atomically saves the records. Returns false when they could not be stored. */
bool records_save(const Records *records);

#endif
