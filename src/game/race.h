#ifndef TURBOTTY_GAME_RACE_H
#define TURBOTTY_GAME_RACE_H

#include <stdbool.h>

#include "core/event.h"
#include "game/track.h"

#define CAR_TOP_SPEED 83.0f
#define BOOST_TOP_SPEED 98.0f
#define BOOST_DURATION 2.2f
#define COUNTDOWN_SECONDS 3

enum { RACE_MAX_CARS = 8, PLAYER_CAR = 0 };

typedef enum { DIFFICULTY_EASY, DIFFICULTY_NORMAL, DIFFICULTY_HARD, DIFFICULTY_COUNT } Difficulty;

typedef enum { RACE_COUNTDOWN, RACE_RUNNING, RACE_FINISHED } RacePhase;

/** Player intent: `steer` in -1..1, `throttle` and `brake` in 0..1. */
typedef struct {
    float steer;
    float throttle;
    float brake;
    bool boost;
} DriverInput;

typedef struct {
    double progress;
    float x;
    float speed;
    float steer;
    float pace;
    float preferred_x;
    float boost_charge;
    float boost_time;
    float contact_cooldown;
    bool autopilot;
    bool braking;
    bool off_road;
    bool drafting;
    bool finished;
    int laps_completed;
    double lap_started_at;
    double last_lap;
    double best_lap;
    double finish_time;
} Car;

/** Complete simulation state; `clock` is negative during the countdown. */
typedef struct {
    const Track *track;
    const EventBus *bus;
    RacePhase phase;
    double clock;
    int car_count;
    Car cars[RACE_MAX_CARS];
} Race;

/** Describes a race to start. A demo has no countdown and drives the player car itself. */
typedef struct {
    const Track *track;
    const EventBus *bus;
    int car_count;
    Difficulty difficulty;
    bool demo;
} RaceSetup;

/** Places all cars on the grid. The player starts from the last slot. */
void race_init(Race *race, const RaceSetup *setup);

/** Advances the simulation by `dt` seconds using `input` for the player car. */
void race_step(Race *race, const DriverInput *input, float dt);

/** Returns the 1-based position of `car`. */
int race_position(const Race *race, int car);

/** Writes car indices to `order`, leader first. */
void race_order(const Race *race, int order[RACE_MAX_CARS]);

/** Returns the lap `car` is on, limited to 1..laps. */
int race_current_lap(const Race *race, int car);

/** Returns the driver name of `car`. */
const char *race_driver_name(int car);

/** Returns the livery color of `car`. */
Rgb race_car_color(int car);

/** Returns the display name of `difficulty`. */
const char *difficulty_name(Difficulty difficulty);

#endif
