#include "view/road_view.h"

#include <math.h>

#define CAMERA_DISTANCE 5.0f
#define NEAR_DEPTH 0.8f
#define SCENERY_NEAR_DEPTH 4.0f
#define HORIZON_RATIO 0.46f
#define PLAYER_DROP_RATIO 0.42f
#define HAZE_DISTANCE 210.0f
#define PATTERN_FADE_DISTANCE 130.0f
#define RUMBLE_RATIO 1.13f
#define LANE_HALF_WIDTH 0.12f

enum { VIEW_SEGMENTS = 80, PATTERN_SEGMENTS = 3 };

typedef struct {
    float x;
    float y;
    float depth;
    float screen_x;
    float screen_y;
    float scale;
    float scale_y;
    int clip_y;
} RoadPoint;

typedef struct {
    float focal;
    float aspect;
    float center_x;
    float horizon;
    float height;
    float x;
    double progress;
    int base_segment;
    float base_offset;
    RoadPoint points[VIEW_SEGMENTS + 1];
} Camera;

/** Returns how strongly haze covers objects at `depth`. */
static float haze_at(float depth)
{
    float ratio = depth / HAZE_DISTANCE;
    return 1.0f - expf(-ratio * ratio);
}

/** Returns a repeatable pseudo-random value in [0, 1) for `n`. */
static float hash_unit(int n)
{
    unsigned value = (unsigned)n * 2654435761u;
    value ^= value >> 15;
    value *= 2246822519u;
    value ^= value >> 13;
    return (float)(value & 0xffff) / 65536.0f;
}

/** Projects a camera-relative road position onto the screen. */
static void project(const Camera *camera, RoadPoint *point)
{
    point->scale_y = camera->focal / fmaxf(point->depth, NEAR_DEPTH);
    point->scale = point->scale_y * camera->aspect;
    point->screen_x = camera->center_x + point->x * point->scale;
    point->screen_y = camera->horizon - point->y * point->scale_y;
}

/** Places the camera behind the player and projects the visible road. */
static void setup_camera(Camera *camera, const Canvas *canvas, const Race *race)
{
    const Car *player = &race->cars[PLAYER_CAR];
    const Track *track = race->track;
    float width = (float)canvas->width;
    float height = (float)canvas->height;

    camera->aspect = 2.0f * (float)canvas->sub_cols / (float)canvas->sub_rows;
    camera->focal = fminf(width / camera->aspect * 0.42f, height * 0.9f);
    camera->center_x = width / 2;
    camera->horizon = height * HORIZON_RATIO;
    camera->x = player->x * 0.92f;
    camera->progress = player->progress - CAMERA_DISTANCE;
    camera->height = track_height(track, player->progress) + height * PLAYER_DROP_RATIO * CAMERA_DISTANCE / camera->focal;
    if (player->off_road && player->speed > 5.0f)
        camera->horizon += sinf((float)race->clock * 55.0f) * height * 0.012f;
    if (player->contact_cooldown > 0) {
        float strength = player->contact_cooldown * height * 0.03f;
        camera->horizon += sinf((float)race->clock * 71.0f) * strength;
        camera->center_x += sinf((float)race->clock * 53.0f) * strength * camera->aspect;
    }

    float position = track_wrap(track, camera->progress) / SEGMENT_LENGTH;
    camera->base_segment = (int)position % track->segment_count;
    camera->base_offset = position - floorf(position);

    float x = 0;
    float slope = -track->segments[camera->base_segment].curve * SEGMENT_LENGTH * SEGMENT_LENGTH * camera->base_offset;
    for (int i = 0; i <= VIEW_SEGMENTS; i++) {
        const Segment *segment = &track->segments[(camera->base_segment + i) % track->segment_count];
        RoadPoint *point = &camera->points[i];
        point->x = x - camera->x;
        point->y = segment->height - camera->height;
        point->depth = ((float)i - camera->base_offset) * SEGMENT_LENGTH;
        project(camera, point);
        x += slope;
        slope += segment->curve * SEGMENT_LENGTH * SEGMENT_LENGTH;
    }
}

/** Returns the silhouette height, in fractions of the horizon, at panorama angle `angle`. */
static float backdrop_height(Backdrop style, float angle)
{
    switch (style) {
    case BACKDROP_DUNES: {
        float mesa = sinf(angle * 5.0f) + 0.6f * sinf(angle * 11.0f + 1.0f);
        return 0.07f + (mesa > 0.55f ? 0.20f : mesa > 0.35f ? 0.12f : 0.02f * (mesa + 1.6f));
    }
    case BACKDROP_SKYLINE: {
        int block = (int)floorf(angle * 14.0f);
        return 0.10f + 0.38f * hash_unit(block) * hash_unit(block + 77);
    }
    case BACKDROP_MOUNTAINS:
        break;
    }
    return 0.20f + 0.09f * sinf(angle * 3.0f) + 0.06f * sinf(angle * 7.3f + 2.0f) + 0.035f * sinf(angle * 17.0f + 0.5f);
}

/** Paints sky, sun or stars, and the distant silhouette. */
static void draw_backdrop(Canvas *canvas, const Camera *camera, const Race *race)
{
    const Theme *theme = race->track->theme;
    float heading = race->track->segments[camera->base_segment].heading +
                    race->track->segments[camera->base_segment].curve * SEGMENT_LENGTH * camera->base_offset;
    int horizon = (int)camera->horizon + 1;
    horizon = horizon > canvas->height ? canvas->height : horizon;

    for (int y = 0; y < horizon; y++)
        canvas_fill(canvas, 0, y, canvas->width, 1, rgb_mix(theme->sky_top, theme->sky_bottom, (float)y / camera->horizon));
    canvas_fill(canvas, 0, horizon, canvas->width, canvas->height - horizon, rgb_mix(theme->ground[0], theme->haze, 0.8f));

    if (theme->stars) {
        for (int i = 0; i < canvas->cols / 2; i++) {
            float angle = hash_unit(i) * 6.2831853f - heading;
            angle -= 6.2831853f * floorf(angle / 6.2831853f + 0.5f);
            canvas_plot(canvas, (int)(camera->center_x + angle * camera->focal * camera->aspect),
                        (int)(hash_unit(i + 5000) * camera->horizon * 0.7f), (Rgb)RGB(0xc8c8e8));
        }
    }

    float sun_x = camera->center_x + sinf(0.35f - heading) * camera->focal * camera->aspect * 1.6f;
    float sun_y = camera->horizon * 0.42f;
    float radius = camera->horizon * 0.15f;
    if (cosf(0.35f - heading) > 0)
        for (int y = (int)(sun_y - radius); y <= (int)(sun_y + radius); y++)
            for (int x = (int)(sun_x - radius * camera->aspect); x <= (int)(sun_x + radius * camera->aspect); x++) {
                float dx = ((float)x + 0.5f - sun_x) / camera->aspect, dy = (float)y + 0.5f - sun_y;
                if (dx * dx + dy * dy <= radius * radius)
                    canvas_plot(canvas, x, y, theme->sun);
            }

    for (int x = 0; x < canvas->width; x++) {
        float angle = heading + ((float)x - camera->center_x) / (camera->focal * camera->aspect);
        int top = (int)(camera->horizon * (1.0f - backdrop_height(theme->backdrop_style, angle)));
        for (int y = top < 0 ? 0 : top; y < horizon; y++) {
            float depth = (float)(y - top) / fmaxf(1.0f, camera->horizon - (float)top);
            Rgb color = rgb_mix(theme->backdrop, theme->haze, depth * 0.6f);
            int floor_line = y * 4 / canvas->sub_rows;
            if (theme->backdrop_style == BACKDROP_SKYLINE && y > top && floor_line % 4 < 2 &&
                hash_unit((int)floorf(angle * 60.0f) * 31 + floor_line / 4) > 0.72f)
                color = (Rgb)RGB(0xe8b850);
            canvas->pixels[y * canvas->width + x] = color;
        }
    }
}

/** Paints one pixel row of ground, rumble strips, road and lane marks. */
static void draw_road_row(Canvas *canvas, const Theme *theme, int y, float center, float scale, float depth, int segment)
{
    float haze = haze_at(depth);
    float fade = fminf(1.0f, depth / PATTERN_FADE_DISTANCE) * 0.5f;
    int band = segment / PATTERN_SEGMENTS % 2;
    float half = ROAD_HALF_WIDTH * scale;
    float rumble = fmaxf(half * RUMBLE_RATIO, half + 0.7f);
    float mark = fmaxf(LANE_HALF_WIDTH * scale, 0.5f);

    Rgb ground = rgb_mix(rgb_mix(theme->ground[band], theme->ground[!band], fade), theme->haze, haze);
    Rgb edge = rgb_mix(rgb_mix(theme->rumble[band], theme->rumble[!band], fade), theme->haze, haze);
    Rgb road = rgb_mix(rgb_mix(theme->road[band], theme->road[!band], fade), theme->haze, haze);
    Rgb lane = rgb_mix(rgb_mix(theme->lane, theme->road[0], fade), theme->haze, haze);

    Rgb *line = canvas->pixels + y * canvas->width;
    for (int x = 0; x < canvas->width; x++) {
        float offset = (float)x + 0.5f - center;
        float distance = fabsf(offset);
        if (distance > rumble)
            line[x] = ground;
        else if (distance > half)
            line[x] = edge;
        else if (segment == 0)
            line[x] = (int)floorf(offset / fmaxf(1.0f, scale * 0.8f)) & 1 ? (Rgb)RGB(0xf4f4f4) : (Rgb)RGB(0x181818);
        else if (band == 0 && depth < 160.0f && fabsf(distance - half / 3) <= mark)
            line[x] = lane;
        else
            line[x] = road;
    }
}

/** Paints the road surface front to back and records the clip line of every segment. */
static void draw_road(Canvas *canvas, Camera *camera, const Race *race)
{
    int clip = canvas->height;
    for (int i = 0; i < VIEW_SEGMENTS; i++) {
        RoadPoint *near = &camera->points[i];
        const RoadPoint *far = &camera->points[i + 1];
        near->clip_y = clip;
        if (far->depth <= NEAR_DEPTH || far->screen_y >= near->screen_y)
            continue;
        int first = (int)ceilf(far->screen_y - 0.5f);
        first = first < 0 ? 0 : first;
        for (int y = clip - 1; y >= first; y--) {
            float t = (near->screen_y - ((float)y + 0.5f)) / (near->screen_y - far->screen_y);
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            float scale = near->scale + (far->scale - near->scale) * t;
            float center = near->screen_x + (far->screen_x - near->screen_x) * t;
            draw_road_row(canvas, race->track->theme, y, center, scale, camera->focal * camera->aspect / scale,
                          (camera->base_segment + i) % race->track->segment_count);
        }
        clip = first < clip ? first : clip;
    }
    camera->points[VIEW_SEGMENTS].clip_y = clip;
}

/** Returns the projected road position `depth` metres ahead of the camera. */
static RoadPoint point_at_depth(const Camera *camera, float depth)
{
    float position = depth / SEGMENT_LENGTH + camera->base_offset;
    int index = (int)position;
    index = index < 0 ? 0 : index >= VIEW_SEGMENTS ? VIEW_SEGMENTS - 1 : index;
    float t = position - (float)index;
    const RoadPoint *near = &camera->points[index];
    const RoadPoint *far = near + 1;
    RoadPoint point = {
        .x = near->x + (far->x - near->x) * t,
        .y = near->y + (far->y - near->y) * t,
        .depth = depth,
        .clip_y = near->clip_y,
    };
    project(camera, &point);
    return point;
}

/** Draws the start gantry spanning the road at `point`. */
static void draw_gantry(Canvas *canvas, const RoadPoint *point, const Theme *theme)
{
    float haze = haze_at(point->depth);
    float half = ROAD_HALF_WIDTH * 1.2f * point->scale;
    int left = (int)roundf(point->screen_x - half);
    int right = (int)roundf(point->screen_x + half);
    int post = (int)fmaxf(1.0f, 0.4f * point->scale);
    int top = (int)roundf(point->screen_y - 6.5f * point->scale_y);
    int banner = (int)fmaxf(1.0f, 1.4f * point->scale_y);
    int bottom = (int)fminf((float)point->clip_y, roundf(point->screen_y));
    int check = (int)fmaxf(1.0f, 0.7f * point->scale);
    int check_y = (int)fmaxf(1.0f, 0.7f * point->scale_y);
    Rgb steel = rgb_mix((Rgb)RGB(0x8890a0), theme->haze, haze);

    canvas_fill(canvas, left, top, post, bottom - top, steel);
    canvas_fill(canvas, right - post, top, post, bottom - top, steel);
    for (int y = top < 0 ? 0 : top; y < top + banner && y < bottom && y < canvas->height; y++)
        for (int x = left < 0 ? 0 : left; x < right && x < canvas->width; x++) {
            bool light = ((x - left) / check + (y - top) / check_y) % 2 == 0;
            canvas_plot(canvas, x, y, rgb_mix(light ? (Rgb)RGB(0xf4f4f4) : (Rgb)RGB(0x202028), theme->haze, haze));
        }
}

/** Draws the scenery standing on visible segment `index`. */
static void draw_scenery(Canvas *canvas, const Camera *camera, const Race *race, int index)
{
    const RoadPoint *point = &camera->points[index];
    int number = (camera->base_segment + index) % race->track->segment_count;
    if (point->depth < SCENERY_NEAR_DEPTH)
        return;
    if (number == 0)
        draw_gantry(canvas, point, race->track->theme);
    for (int side = 0; side < 2; side++) {
        const Scenery *scenery = &race->track->segments[number].scenery[side];
        if (!scenery->present)
            continue;
        float width, height;
        scenery_size(scenery->sprite, &width, &height);
        sprite_draw(canvas, scenery->sprite, &(SpriteDraw){
            .center_x = point->screen_x + scenery->offset * point->scale,
            .base_y = point->screen_y,
            .width = width * point->scale,
            .height = height * point->scale_y,
            .clip_y = point->clip_y,
            .mirrored = scenery->offset > 0,
            .haze = race->track->theme->haze,
            .haze_amount = haze_at(point->depth),
        });
    }
}

/** Draws exhaust flames or off-road dust behind the player car. */
static void draw_player_effects(Canvas *canvas, const Race *race, float x, float base, float width, float height)
{
    const Car *player = &race->cars[PLAYER_CAR];
    int tick = (int)(race->clock * 30.0);
    int size = (int)fmaxf(1.0f, width / 12.0f);
    int size_y = (int)fmaxf(1.0f, height / 7.0f);
    if (player->boost_time > 0) {
        for (int side = -1; side <= 1; side += 2) {
            int flame = size_y + (int)(hash_unit(tick + side) * (float)size_y * 2.0f);
            int left = (int)(x + (float)side * width * 0.2f) - size / 2;
            canvas_fill(canvas, left - size / 2, (int)base - size_y, size * 2, size_y + flame, (Rgb)RGB(0xff8020));
            canvas_fill(canvas, left, (int)base - size_y, size, size_y + flame / 2, (Rgb)RGB(0x80d8ff));
        }
    } else if (player->off_road && player->speed > 5.0f) {
        Rgb dust = rgb_mix(race->track->theme->ground[1], (Rgb)RGB(0xffffff), 0.35f);
        for (int i = 0; i < 14; i++) {
            float across = hash_unit(tick * 31 + i) - 0.5f;
            float up = hash_unit(tick * 17 + i + 99);
            canvas_fill(canvas, (int)(x + across * width * 1.5f), (int)(base - up * height * 0.6f), size, size_y, dust);
        }
    }
}

/** Draws `car` at `depth` metres from the camera. */
static void draw_car(Canvas *canvas, const Camera *camera, const Race *race, int index, float depth)
{
    const Car *car = &race->cars[index];
    RoadPoint point = point_at_depth(camera, depth);
    float width, height;
    scenery_size(SPRITE_CAR, &width, &height);
    float x = point.screen_x + car->x * point.scale;

    sprite_draw(canvas, SPRITE_CAR, &(SpriteDraw){
        .center_x = x,
        .base_y = point.screen_y,
        .width = fmaxf(1.0f, width * point.scale),
        .height = fmaxf(1.0f, height * point.scale_y),
        .clip_y = point.clip_y,
        .lean = car->steer * width * point.scale * 0.12f,
        .braking = car->braking,
        .body = race_car_color(index),
        .haze = race->track->theme->haze,
        .haze_amount = haze_at(depth) * 0.7f,
    });
    if (index == PLAYER_CAR)
        draw_player_effects(canvas, race, x, point.screen_y, width * point.scale, height * point.scale_y);
}

/** Draws scenery and cars from back to front. */
static void draw_objects(Canvas *canvas, const Camera *camera, const Race *race)
{
    int visible[RACE_MAX_CARS];
    float depths[RACE_MAX_CARS];
    int count = 0;
    for (int i = 0; i < race->car_count; i++) {
        float depth = i == PLAYER_CAR ? CAMERA_DISTANCE : track_wrap(race->track, race->cars[i].progress - camera->progress);
        if (depth < 1.5f || depth >= (VIEW_SEGMENTS - 1) * SEGMENT_LENGTH)
            continue;
        int slot = count++;
        for (; slot > 0 && depths[slot - 1] < depth; slot--) {
            depths[slot] = depths[slot - 1];
            visible[slot] = visible[slot - 1];
        }
        depths[slot] = depth;
        visible[slot] = i;
    }

    int next = 0;
    for (int i = VIEW_SEGMENTS - 1; i >= 0; i--) {
        for (; next < count && depths[next] >= camera->points[i].depth; next++)
            draw_car(canvas, camera, race, visible[next], depths[next]);
        draw_scenery(canvas, camera, race, i);
    }
}

/** Draws streaks rushing outward from the vanishing point while the player boosts. */
static void draw_speed_lines(Canvas *canvas, const Camera *camera, const Race *race)
{
    enum { LINES = 18, STEPS = 24 };
    if (race->cars[PLAYER_CAR].boost_time <= 0)
        return;
    for (int i = 0; i < LINES; i++) {
        float phase = (float)race->clock * 2.5f + hash_unit(i);
        float angle = hash_unit(i * 7 + (int)phase) * 6.2831853f;
        float start = 0.55f + (phase - floorf(phase)) * 0.6f;
        for (int step = 0; step < STEPS; step++) {
            float radius = start + 0.14f * (float)step / STEPS;
            int x = (int)(camera->center_x + cosf(angle) * radius * (float)canvas->width * 0.6f);
            int y = (int)(camera->horizon + sinf(angle) * radius * (float)canvas->height * 0.7f);
            if (x >= 0 && y >= 0 && x < canvas->width && y < canvas->height) {
                Rgb *pixel = &canvas->pixels[y * canvas->width + x];
                *pixel = rgb_mix(*pixel, (Rgb)RGB(0xffffff), 0.45f);
            }
        }
    }
}

void road_view_draw(Canvas *canvas, const Race *race)
{
    Camera camera;
    setup_camera(&camera, canvas, race);
    draw_backdrop(canvas, &camera, race);
    draw_road(canvas, &camera, race);
    draw_objects(canvas, &camera, race);
    draw_speed_lines(canvas, &camera, race);
}
