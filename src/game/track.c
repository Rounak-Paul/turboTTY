#include "game/track.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

/** Stretch of road in segments; `climb` is the height gained over its whole length. */
typedef struct {
    int enter;
    int hold;
    int leave;
    float curve;
    float climb;
} Section;

enum { MAX_SECTIONS = 16, CLOSING_SEGMENTS = 50, SIGN_INTERVAL = 5 };

typedef struct {
    const char *id;
    const char *name;
    Theme theme;
    SpriteId plants[3];
    float density;
    bool lamps;
    Section sections[MAX_SECTIONS];
} TrackPlan;

static const TrackPlan plans[TRACK_COUNT] = {
    {
        .id = "coast", .name = "PALM COAST",
        .theme = {
            .sky_top = RGB(0x2a7fd8), .sky_bottom = RGB(0xbfe6f5), .sun = RGB(0xfff4b8), .backdrop = RGB(0x5a9ab8),
            .ground = {RGB(0xe0c884), RGB(0xd2b870)}, .road = {RGB(0x6a6c74), RGB(0x62646c)},
            .rumble = {RGB(0xe03030), RGB(0xf4f4f4)}, .lane = RGB(0xf4f4f4), .haze = RGB(0xc4dfe0),
            .backdrop_style = BACKDROP_MOUNTAINS,
        },
        .plants = {SPRITE_PALM, SPRITE_PALM, SPRITE_ROCK}, .density = 0.16f,
        .sections = {
            {20, 40, 20, 0, 0}, {25, 30, 25, 0.004f, 6}, {20, 25, 20, -0.005f, -4}, {15, 20, 15, 0, 10},
            {25, 40, 25, 0.006f, -8}, {20, 20, 20, -0.007f, 0}, {20, 30, 20, 0, 8}, {25, 35, 25, -0.004f, -10},
        },
    },
    {
        .id = "desert", .name = "MESA RUN",
        .theme = {
            .sky_top = RGB(0x4a3a8c), .sky_bottom = RGB(0xffa860), .sun = RGB(0xffe08a), .backdrop = RGB(0xa0503c),
            .ground = {RGB(0xc87840), RGB(0xba6a34)}, .road = {RGB(0x645a5c), RGB(0x5c5254)},
            .rumble = {RGB(0xf0e0c0), RGB(0x8a3020)}, .lane = RGB(0xffd860), .haze = RGB(0xeca068),
            .backdrop_style = BACKDROP_DUNES,
        },
        .plants = {SPRITE_CACTUS, SPRITE_CACTUS, SPRITE_ROCK}, .density = 0.13f,
        .sections = {
            {20, 60, 20, 0, 12}, {20, 25, 20, -0.008f, 0}, {20, 40, 20, 0, -14}, {25, 40, 25, 0.005f, 8},
            {15, 15, 15, 0.010f, 0}, {20, 50, 20, 0, 10}, {20, 30, 20, -0.006f, -12}, {15, 20, 15, 0.008f, 0},
        },
    },
    {
        .id = "alpine", .name = "ALPINE PASS",
        .theme = {
            .sky_top = RGB(0x3a78c0), .sky_bottom = RGB(0xe4eef6), .sun = RGB(0xffffff), .backdrop = RGB(0x7c92b0),
            .ground = {RGB(0x4c9448), RGB(0x44883f)}, .road = {RGB(0x606268), RGB(0x585a60)},
            .rumble = {RGB(0xe03030), RGB(0xf4f4f4)}, .lane = RGB(0xf4f4f4), .haze = RGB(0xc2d6dc),
            .backdrop_style = BACKDROP_MOUNTAINS,
        },
        .plants = {SPRITE_PINE, SPRITE_PINE, SPRITE_PINE}, .density = 0.30f,
        .sections = {
            {20, 30, 20, 0, 14}, {20, 20, 20, 0.009f, 12}, {15, 15, 15, -0.010f, 10}, {15, 20, 15, 0, -8},
            {20, 25, 20, -0.007f, 14}, {15, 15, 15, 0.011f, 0}, {15, 15, 15, -0.011f, -10}, {25, 40, 25, 0, -16},
            {25, 30, 25, 0.006f, -12},
        },
    },
    {
        .id = "city", .name = "NEON CITY",
        .theme = {
            .sky_top = RGB(0x080a20), .sky_bottom = RGB(0x4a2060), .sun = RGB(0xe8e8ff), .backdrop = RGB(0x1c1838),
            .ground = {RGB(0x24283a), RGB(0x1e2232)}, .road = {RGB(0x42444f), RGB(0x3b3d48)},
            .rumble = {RGB(0x20d0e0), RGB(0xe030a0)}, .lane = RGB(0xf0e880), .haze = RGB(0x34204c),
            .backdrop_style = BACKDROP_SKYLINE, .stars = true,
        },
        .plants = {SPRITE_BUILDING, SPRITE_BUILDING, SPRITE_BUILDING}, .density = 0.22f, .lamps = true,
        .sections = {
            {20, 50, 20, 0, 0}, {12, 14, 12, 0.012f, 0}, {15, 35, 15, 0, 6}, {12, 14, 12, 0.012f, 0},
            {15, 25, 15, -0.006f, -6}, {12, 14, 12, -0.012f, 0}, {20, 50, 20, 0, 5}, {20, 30, 20, 0.007f, -5},
            {12, 14, 12, -0.010f, 0},
        },
    },
    {
        .id = "summit", .name = "SUMMIT STORM",
        .theme = {
            .sky_top = RGB(0x586478), .sky_bottom = RGB(0xc8d0dc), .sun = RGB(0xe8ecf4), .backdrop = RGB(0x8c98ac),
            .ground = {RGB(0xeef2f8), RGB(0xdce4ee)}, .road = {RGB(0x545a66), RGB(0x4c525e)},
            .rumble = {RGB(0x2050c0), RGB(0xf4f4f4)}, .lane = RGB(0xffc040), .haze = RGB(0xc4ccd8),
            .backdrop_style = BACKDROP_MOUNTAINS,
        },
        .plants = {SPRITE_PINE, SPRITE_ROCK, SPRITE_PINE}, .density = 0.24f,
        .sections = {
            {15, 20, 15, 0, 16}, {15, 20, 15, -0.010f, 12}, {12, 12, 12, 0.013f, 0}, {15, 15, 15, -0.012f, 14},
            {20, 30, 20, 0.007f, -10}, {15, 25, 15, 0, 18}, {12, 12, 12, 0.013f, -6}, {12, 12, 12, -0.013f, -6},
            {25, 40, 25, -0.005f, -20}, {15, 15, 15, 0.011f, 0},
        },
    },
};

/** Advances the scenery random sequence and returns a value in [0, 1). */
static float next_random(uint32_t *state)
{
    *state ^= *state << 13;
    *state ^= *state >> 17;
    *state ^= *state << 5;
    return (float)(*state >> 8) / 16777216.0f;
}

/** Eases `t` in 0..1 with zero slope at both ends. */
static float smooth(float t)
{
    return t * t * (3.0f - 2.0f * t);
}

/** Appends `section` to `track`, starting at `height`, and returns the resulting height. */
static float add_section(Track *track, const Section *section, float height)
{
    int total = section->enter + section->hold + section->leave;
    for (int i = 0; i < total && track->segment_count < TRACK_MAX_SEGMENTS; i++) {
        float strength = 1.0f;
        if (i < section->enter)
            strength = smooth((float)i / (float)section->enter);
        else if (i >= section->enter + section->hold)
            strength = smooth((float)(total - i) / (float)section->leave);
        track->segments[track->segment_count++] = (Segment){
            .curve = section->curve * strength,
            .height = height + section->climb * smooth((float)i / (float)total),
        };
    }
    return height + section->climb;
}

/** Computes per-segment heading, spreading the residual turn so the loop closes seamlessly. */
static void compute_headings(Track *track)
{
    float heading = 0;
    for (int i = 0; i < track->segment_count; i++) {
        track->segments[i].heading = heading;
        heading += track->segments[i].curve * SEGMENT_LENGTH;
    }
    for (int i = 0; i < track->segment_count; i++)
        track->segments[i].heading -= heading * (float)i / (float)track->segment_count;
}

/** Places corner signs, lamps and plants along the road. */
static void place_scenery(Track *track, const TrackPlan *plan)
{
    uint32_t random = 0x9e3779b9u + (uint32_t)track->index * 7919u;
    for (int i = 8; i < track->segment_count; i++) {
        Segment *segment = &track->segments[i];
        bool sharp = fabsf(segment->curve) > 0.0065f;
        for (int side = 0; side < 2; side++) {
            float direction = side == 0 ? -1.0f : 1.0f;
            float roll = next_random(&random);
            float spread = next_random(&random);
            int choice = (int)(next_random(&random) * 3.0f);
            Scenery *scenery = &segment->scenery[side];
            float width, height;

            if (sharp && segment->curve * direction < 0) {
                if (i % SIGN_INTERVAL == 0)
                    *scenery = (Scenery){true, SPRITE_SIGN, direction * (ROAD_HALF_WIDTH + 2.6f)};
            } else if (plan->lamps && i % 12 == 0) {
                *scenery = (Scenery){true, SPRITE_LAMP, direction * (ROAD_HALF_WIDTH + 2.4f)};
            } else if (roll < plan->density) {
                SpriteId plant = plan->plants[choice];
                scenery_size(plant, &width, &height);
                *scenery = (Scenery){true, plant, direction * (ROAD_HALF_WIDTH + 2.5f + width / 2 + spread * 18.0f)};
            }
        }
    }
}

const char *track_name(int index)
{
    return plans[index].name;
}

const char *track_id(int index)
{
    return plans[index].id;
}

void track_build(Track *track, int index)
{
    const TrackPlan *plan = &plans[index];
    memset(track, 0, sizeof *track);
    track->index = index;
    track->id = plan->id;
    track->name = plan->name;
    track->theme = &plan->theme;
    track->laps = 3;

    float height = 0;
    for (int i = 0; i < MAX_SECTIONS && plan->sections[i].enter > 0; i++)
        height = add_section(track, &plan->sections[i], height);
    add_section(track, &(Section){15, CLOSING_SEGMENTS - 30, 15, 0, -height}, height);

    track->length = (float)track->segment_count * SEGMENT_LENGTH;
    compute_headings(track);
    place_scenery(track, plan);
}

float track_wrap(const Track *track, double progress)
{
    double wrapped = fmod(progress, track->length);
    if (wrapped < 0)
        wrapped += track->length;
    float position = (float)wrapped;
    return position >= track->length ? 0.0f : position;
}

const Segment *track_segment(const Track *track, double progress)
{
    int index = (int)(track_wrap(track, progress) / SEGMENT_LENGTH);
    return &track->segments[index % track->segment_count];
}

float track_height(const Track *track, double progress)
{
    float position = track_wrap(track, progress) / SEGMENT_LENGTH;
    int index = (int)position % track->segment_count;
    float near = track->segments[index].height;
    float far = track->segments[(index + 1) % track->segment_count].height;
    return near + (far - near) * (position - floorf(position));
}

void scenery_size(SpriteId sprite, float *width, float *height)
{
    static const float sizes[SPRITE_COUNT][2] = {
        [SPRITE_CAR] = {2.3f, 1.3f},  [SPRITE_PINE] = {4.5f, 8.0f},       [SPRITE_PALM] = {6.0f, 8.0f},
        [SPRITE_CACTUS] = {2.4f, 3.4f}, [SPRITE_ROCK] = {3.4f, 2.0f},     [SPRITE_BUILDING] = {11.0f, 20.0f},
        [SPRITE_LAMP] = {2.6f, 7.0f}, [SPRITE_SIGN] = {2.4f, 2.6f},
    };
    *width = sizes[sprite][0];
    *height = sizes[sprite][1];
}
