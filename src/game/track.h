#ifndef TURBOTTY_GAME_TRACK_H
#define TURBOTTY_GAME_TRACK_H

#include <stdbool.h>

#include "render/color.h"
#include "render/sprite.h"

#define SEGMENT_LENGTH 5.0f
#define ROAD_HALF_WIDTH 8.0f

enum { TRACK_COUNT = 5, TRACK_MAX_SEGMENTS = 1200 };

typedef enum { BACKDROP_MOUNTAINS, BACKDROP_DUNES, BACKDROP_SKYLINE } Backdrop;

typedef struct {
    Rgb sky_top;
    Rgb sky_bottom;
    Rgb sun;
    Rgb backdrop;
    Rgb ground[2];
    Rgb road[2];
    Rgb rumble[2];
    Rgb lane;
    Rgb haze;
    Backdrop backdrop_style;
    bool stars;
} Theme;

/** Roadside object; `offset` is its lateral distance from the road center in metres. */
typedef struct {
    bool present;
    SpriteId sprite;
    float offset;
} Scenery;

/** Slice of road; `curve` is curvature in 1/m (positive bends right), `height` is at the near edge. */
typedef struct {
    float curve;
    float height;
    float heading;
    Scenery scenery[2];
} Segment;

typedef struct {
    int index;
    const char *id;
    const char *name;
    const Theme *theme;
    int laps;
    int segment_count;
    float length;
    Segment segments[TRACK_MAX_SEGMENTS];
} Track;

/** Returns the display name of track `index`. */
const char *track_name(int index);

/** Returns the stable identifier of track `index`, used in saved records. */
const char *track_id(int index);

/** Builds track `index` (0..TRACK_COUNT-1) into `track`. The result is deterministic. */
void track_build(Track *track, int index);

/** Maps any progress value, including negative ones, onto 0..length. */
float track_wrap(const Track *track, double progress);

/** Returns the segment containing `progress`. */
const Segment *track_segment(const Track *track, double progress);

/** Returns the interpolated road height at `progress`. */
float track_height(const Track *track, double progress);

/** Returns the physical width and height in metres of a roadside sprite. */
void scenery_size(SpriteId sprite, float *width, float *height);

#endif
