#include "game/race.h"

#include <math.h>
#include <string.h>

#define STEER_SPEED 10.0f
#define STEER_FULL_GRIP_SPEED 18.0f
#define STEER_RESPONSE 7.0f
#define CENTRIFUGAL 0.25f
#define ENGINE_ACCELERATION 22.0f
#define BOOST_ACCELERATION 20.0f
#define BRAKE_DECELERATION 45.0f
#define COAST_DECELERATION 7.0f
#define OVERSPEED_DECELERATION 10.0f
#define OFF_ROAD_SPEED 28.0f
#define OFF_ROAD_DECELERATION 40.0f
#define BOOST_RECHARGE_SECONDS 16.0f
#define DRAFT_DISTANCE 32.0f
#define DRAFT_BONUS 4.0f
#define CAR_LENGTH 4.4f
#define CAR_WIDTH 2.1f
#define CAR_LIMIT_X (ROAD_HALF_WIDTH * 2.4f)
#define CRASH_SPEED 8.0f
#define CONTACT_COOLDOWN 0.6f
#define GRID_SPACING 7.0f

static const float difficulty_pace[DIFFICULTY_COUNT] = {0.80f, 0.88f, 0.95f};

/** Limits `value` to `low`..`high`. */
static float clampf(float value, float low, float high)
{
    return value < low ? low : value > high ? high : value;
}

/** Publishes a race event about car `car`. */
static void publish(const Race *race, EventType type, int car, int lap, double time)
{
    event_bus_publish(race->bus, &(Event){
        .type = type,
        .data.race = {.track = race->track->index, .car = car, .lap = lap, .time = time},
    });
}

/** Returns the signed on-track distance from `b` to `a`, ignoring lap differences. */
static float wrapped_gap(const Race *race, const Car *a, const Car *b)
{
    float gap = track_wrap(race->track, a->progress - b->progress);
    return gap > race->track->length / 2 ? gap - race->track->length : gap;
}

/** Returns the form of rival `car` on track `track`: 0 is the fastest of the field. */
static int rival_form(int car, int track)
{
    enum { RIVALS = RACE_MAX_CARS - 1 };
    return ((car - 1) * (track % (RIVALS - 1) + 1) + track * 2) % RIVALS;
}

void race_init(Race *race, const RaceSetup *setup)
{
    memset(race, 0, sizeof *race);
    race->track = setup->track;
    race->bus = setup->bus;
    race->car_count = setup->car_count < 1 ? 1 : setup->car_count > RACE_MAX_CARS ? RACE_MAX_CARS : setup->car_count;
    race->phase = setup->demo ? RACE_RUNNING : RACE_COUNTDOWN;
    race->clock = setup->demo ? 0 : -(double)COUNTDOWN_SECONDS - 0.5;

    for (int i = 0; i < race->car_count; i++) {
        Car *car = &race->cars[i];
        int slot = i == PLAYER_CAR ? race->car_count - 1 : i - 1;
        int form = i == PLAYER_CAR ? 0 : rival_form(i, race->track->index);
        car->progress = -6.0 - (double)slot * GRID_SPACING;
        car->x = (slot % 2 ? 1.0f : -1.0f) * ROAD_HALF_WIDTH * 0.4f;
        car->autopilot = setup->demo || i != PLAYER_CAR;
        car->pace = difficulty_pace[setup->difficulty] * (1.03f - 0.012f * (float)form);
        car->preferred_x = ROAD_HALF_WIDTH * (0.55f - 0.18f * (float)i);
        car->boost_charge = 1.0f;
    }
}

/** Returns the fastest speed at which full steering still holds the coming road. */
static float cornering_limit(const Race *race, const Car *car)
{
    float sharpest = 0.0001f;
    float lookahead = 10.0f + car->speed * 0.9f;
    for (float distance = 0; distance <= lookahead; distance += SEGMENT_LENGTH)
        sharpest = fmaxf(sharpest, fabsf(track_segment(race->track, car->progress + distance)->curve));
    return sqrtf(STEER_SPEED / (CENTRIFUGAL * sharpest));
}

/** Steers toward a free lane and adapts speed to the road and to traffic. */
static void drive_autopilot(const Race *race, Car *car, float dt)
{
    const Car *player = &race->cars[PLAYER_CAR];
    float pace = car->pace;
    if (car != player && !player->autopilot)
        pace *= 1.0f - 0.05f * clampf((float)(car->progress - player->progress) / 300.0f, -1.0f, 1.0f);

    float target_speed = fminf(CAR_TOP_SPEED, cornering_limit(race, car)) * pace;
    float curve = track_segment(race->track, car->progress + car->speed * 0.6)->curve;
    float target_x = car->preferred_x + clampf(curve * 350.0f, -3.0f, 3.0f);

    float nearest = 10.0f + car->speed * 0.5f;
    for (int i = 0; i < race->car_count; i++) {
        const Car *other = &race->cars[i];
        float gap = other == car ? -1.0f : wrapped_gap(race, other, car);
        if (gap <= 0 || gap >= nearest || fabsf(other->x - car->x) > CAR_WIDTH + 0.7f || other->speed > car->speed + 2.0f)
            continue;
        nearest = gap;
        float side = car->x >= other->x ? 1.0f : -1.0f;
        if (fabsf(other->x + side * 3.2f) > ROAD_HALF_WIDTH - 1.2f)
            side = -side;
        target_x = other->x + side * 3.2f;
        if (gap < CAR_LENGTH + 3.0f)
            target_speed = fminf(target_speed, other->speed * 0.96f);
    }
    target_x = clampf(target_x, -(ROAD_HALF_WIDTH - 1.2f), ROAD_HALF_WIDTH - 1.2f);

    float lateral = clampf(target_x - car->x, -5.0f * dt, 5.0f * dt) * clampf(car->speed / 10.0f, 0, 1);
    car->x += lateral;
    car->steer += clampf(clampf(target_x - car->x, -1, 1) - car->steer, -4.0f * dt, 4.0f * dt);

    float ratio = clampf(car->speed / CAR_TOP_SPEED, 0, 1);
    float change = target_speed - car->speed;
    car->braking = change < -1.0f;
    car->speed += clampf(change, -30.0f * dt, ENGINE_ACCELERATION * (1.0f - ratio * ratio) * dt);
}

/** Reports whether `car` runs in the slipstream of another car. */
static bool is_drafting(const Race *race, const Car *car)
{
    for (int i = 0; i < race->car_count; i++) {
        const Car *other = &race->cars[i];
        if (other == car || fabsf(other->x - car->x) > 1.7f || car->speed < 35.0f)
            continue;
        float gap = wrapped_gap(race, other, car);
        if (gap > CAR_LENGTH && gap < DRAFT_DISTANCE)
            return true;
    }
    return false;
}

/** Applies player `input` to `car`. */
static void drive_player(const Race *race, Car *car, const DriverInput *input, float dt)
{
    car->drafting = is_drafting(race, car);
    if (input->boost && car->boost_charge >= 1.0f && car->boost_time <= 0) {
        car->boost_charge = 0;
        car->boost_time = BOOST_DURATION;
        publish(race, EVENT_BOOST, PLAYER_CAR, 0, race->clock);
    }
    bool boosting = car->boost_time > 0;
    car->boost_time = fmaxf(0, car->boost_time - dt);
    if (!boosting)
        car->boost_charge = fminf(1.0f, car->boost_charge + dt * (car->drafting ? 3.0f : 1.0f) / BOOST_RECHARGE_SECONDS);

    float top_speed = (boosting ? BOOST_TOP_SPEED : CAR_TOP_SPEED) + (car->drafting ? DRAFT_BONUS : 0);
    float ratio = clampf(car->speed / top_speed, 0, 1);
    float acceleration = -COAST_DECELERATION;
    if (input->brake > 0)
        acceleration = -BRAKE_DECELERATION * input->brake;
    else if (car->speed > top_speed)
        acceleration = -OVERSPEED_DECELERATION;
    else if (boosting)
        acceleration = BOOST_ACCELERATION + ENGINE_ACCELERATION * (1.0f - ratio * ratio);
    else if (input->throttle > 0)
        acceleration = ENGINE_ACCELERATION * input->throttle * (1.0f - ratio * ratio);

    car->off_road = fabsf(car->x) > ROAD_HALF_WIDTH + 0.4f;
    if (car->off_road && car->speed > OFF_ROAD_SPEED)
        acceleration = fminf(acceleration, 0) - OFF_ROAD_DECELERATION;
    car->speed = clampf(car->speed + acceleration * dt, 0, BOOST_TOP_SPEED + DRAFT_BONUS);
    car->braking = input->brake > 0;

    car->steer += clampf(input->steer - car->steer, -STEER_RESPONSE * dt, STEER_RESPONSE * dt);
    float grip = clampf(car->speed / STEER_FULL_GRIP_SPEED, 0, 1);
    float curve = track_segment(race->track, car->progress)->curve;
    float drift = CENTRIFUGAL * curve * car->speed * car->speed;
    car->x = clampf(car->x + (car->steer * STEER_SPEED * grip - drift) * dt, -CAR_LIMIT_X, CAR_LIMIT_X);
}

/** Stops the player car when it entered a segment whose scenery it overlaps. */
static void hit_scenery(const Race *race, Car *car, const Segment *before)
{
    const Segment *segment = track_segment(race->track, car->progress);
    if (segment == before || car->speed < CRASH_SPEED)
        return;
    for (int side = 0; side < 2; side++) {
        const Scenery *scenery = &segment->scenery[side];
        if (!scenery->present)
            continue;
        float width, height;
        scenery_size(scenery->sprite, &width, &height);
        float solid = scenery->sprite == SPRITE_BUILDING ? width / 2 : 0.7f;
        if (fabsf(car->x - scenery->offset) < solid + CAR_WIDTH / 2) {
            car->speed = CRASH_SPEED;
            car->boost_time = 0;
            car->contact_cooldown = CONTACT_COOLDOWN;
            car->x -= (scenery->offset > 0 ? 1.0f : -1.0f) * 1.5f;
            publish(race, EVENT_COLLISION, PLAYER_CAR, 0, race->clock);
            return;
        }
    }
}

/** Counts a crossed finish line, interpolating the exact crossing time. */
static void complete_lap(Race *race, int index)
{
    Car *car = &race->cars[index];
    double line = (double)(car->laps_completed + 1) * race->track->length;
    if (car->progress < line)
        return;

    double crossed_at = race->clock - (car->speed > 1.0f ? (car->progress - line) / car->speed : 0);
    car->last_lap = crossed_at - car->lap_started_at;
    car->lap_started_at = crossed_at;
    car->laps_completed++;
    if (car->best_lap <= 0 || car->last_lap < car->best_lap)
        car->best_lap = car->last_lap;
    publish(race, EVENT_LAP_COMPLETED, index, car->laps_completed, car->last_lap);

    if (car->finished || car->laps_completed < race->track->laps)
        return;
    car->finished = true;
    car->finish_time = crossed_at;
    if (index == PLAYER_CAR) {
        car->autopilot = true;
        car->boost_time = 0;
        car->drafting = false;
        car->off_road = false;
        race->phase = RACE_FINISHED;
    }
    publish(race, EVENT_CAR_FINISHED, index, 0, crossed_at);
}

/** Separates cars `a_index` and `b_index` when they overlap and exchanges their momentum. */
static void resolve_contact(Race *race, int a_index, int b_index)
{
    Car *a = &race->cars[a_index];
    Car *b = &race->cars[b_index];
    float along = wrapped_gap(race, a, b);
    float across = a->x - b->x;
    if (fabsf(along) >= CAR_LENGTH || fabsf(across) >= CAR_WIDTH)
        return;

    Car *front = along >= 0 ? a : b;
    Car *rear = along >= 0 ? b : a;
    float closing = rear->speed - front->speed;
    if (closing > 0 && fabsf(along) > CAR_LENGTH * 0.45f) {
        float front_speed = front->speed;
        front->speed = fminf(BOOST_TOP_SPEED, front_speed + closing * 0.4f);
        rear->speed = front_speed * 0.92f;
        rear->progress -= CAR_LENGTH - fabsf(along);
    } else {
        float push = (CAR_WIDTH - fabsf(across)) / 2 * (across >= 0 ? 1.0f : -1.0f);
        a->x = clampf(a->x + push, -CAR_LIMIT_X, CAR_LIMIT_X);
        b->x = clampf(b->x - push, -CAR_LIMIT_X, CAR_LIMIT_X);
    }

    Car *player = &race->cars[PLAYER_CAR];
    if ((a == player || b == player) && player->contact_cooldown <= 0) {
        player->contact_cooldown = CONTACT_COOLDOWN;
        publish(race, EVENT_COLLISION, PLAYER_CAR, 0, race->clock);
    }
}

/** Advances the start sequence and announces each remaining second. */
static void step_countdown(Race *race, float dt)
{
    int before = (int)ceil(-race->clock);
    race->clock += dt;
    int after = (int)ceil(-race->clock);
    if (race->clock >= 0) {
        race->clock = 0;
        race->phase = RACE_RUNNING;
        publish(race, EVENT_RACE_STARTED, PLAYER_CAR, 0, 0);
    } else if (after != before && after <= COUNTDOWN_SECONDS) {
        event_bus_publish(race->bus, &(Event){.type = EVENT_COUNTDOWN, .data.race = {.count = after}});
    }
}

void race_step(Race *race, const DriverInput *input, float dt)
{
    if (race->phase == RACE_COUNTDOWN) {
        step_countdown(race, dt);
        return;
    }
    race->clock += dt;

    for (int i = 0; i < race->car_count; i++) {
        Car *car = &race->cars[i];
        const Segment *before = track_segment(race->track, car->progress);
        car->contact_cooldown = fmaxf(0, car->contact_cooldown - dt);
        if (car->autopilot)
            drive_autopilot(race, car, dt);
        else
            drive_player(race, car, input, dt);
        car->progress += (double)car->speed * dt;
        if (!car->autopilot)
            hit_scenery(race, car, before);
        complete_lap(race, i);
    }
    for (int i = 0; i < race->car_count; i++)
        for (int j = i + 1; j < race->car_count; j++)
            resolve_contact(race, i, j);
}

/** Reports whether car `a` is classified ahead of car `b`. */
static bool is_ahead(const Car *a, const Car *b)
{
    if (a->finished && b->finished)
        return a->finish_time < b->finish_time;
    if (a->finished != b->finished)
        return a->finished;
    return a->progress > b->progress;
}

int race_position(const Race *race, int car)
{
    int position = 1;
    for (int i = 0; i < race->car_count; i++)
        if (i != car && is_ahead(&race->cars[i], &race->cars[car]))
            position++;
    return position;
}

void race_order(const Race *race, int order[RACE_MAX_CARS])
{
    for (int i = 0; i < race->car_count; i++) {
        int slot = i;
        for (; slot > 0 && is_ahead(&race->cars[i], &race->cars[order[slot - 1]]); slot--)
            order[slot] = order[slot - 1];
        order[slot] = i;
    }
}

int race_current_lap(const Race *race, int car)
{
    int lap = race->cars[car].laps_completed + 1;
    return lap > race->track->laps ? race->track->laps : lap;
}

const char *race_driver_name(int car)
{
    static const char *const names[RACE_MAX_CARS] = {"YOU", "VEGA", "KAITO", "BLITZ", "NOVA", "RUSTY", "ECHO", "DIESEL"};
    return names[car];
}

Rgb race_car_color(int car)
{
    static const Rgb colors[RACE_MAX_CARS] = {
        RGB(0xe02828), RGB(0x2868e0), RGB(0xf0b820), RGB(0x9040d0),
        RGB(0x28c0b0), RGB(0xe87020), RGB(0xe8e8f0), RGB(0x40a840),
    };
    return colors[car];
}

const char *difficulty_name(Difficulty difficulty)
{
    static const char *const names[DIFFICULTY_COUNT] = {"EASY", "NORMAL", "HARD"};
    return names[difficulty];
}
