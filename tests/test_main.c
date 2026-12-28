#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "game/championship.h"
#include "game/controls.h"
#include "game/race.h"
#include "game/records.h"
#include "platform/input.h"
#include "render/presenter.h"
#include "view/road_view.h"
#include "view/screens.h"

static int failures;

#define CHECK(condition)                                                        \
    do {                                                                        \
        if (!(condition)) {                                                     \
            fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #condition); \
            failures++;                                                         \
        }                                                                       \
    } while (0)

/** Collects events for inspection. */
typedef struct {
    int count;
    Event last;
} Probe;

/** Observer storing the latest event in a Probe. */
static void on_probe(void *context, const Event *event)
{
    Probe *probe = context;
    probe->count++;
    probe->last = *event;
}

/** Decodes `bytes` one at a time and returns what was published. */
static Probe decode(const char *bytes, bool idle)
{
    EventBus bus;
    InputDecoder decoder;
    Probe probe = {0};
    event_bus_init(&bus);
    event_bus_subscribe(&bus, EVENT_KEY, on_probe, &probe);
    event_bus_subscribe(&bus, EVENT_KEY_RELEASE_AVAILABLE, on_probe, &probe);
    event_bus_subscribe(&bus, EVENT_FOCUS_LOST, on_probe, &probe);
    input_init(&decoder, &bus);
    for (; *bytes; bytes++)
        input_feed(&decoder, (const unsigned char *)bytes, 1);
    if (idle)
        input_idle(&decoder);
    return probe;
}

/** Checks that `bytes` decode to exactly one `key` event with `action`. */
static void check_key(const char *bytes, Key key, KeyAction action)
{
    Probe probe = decode(bytes, true);
    CHECK(probe.count == 1 && probe.last.type == EVENT_KEY);
    CHECK(probe.last.data.key.key == key && probe.last.data.key.action == action);
}

/** Covers legacy, application and extended key encodings. */
static void test_input(void)
{
    check_key("\033[A", KEY_UP, KEY_ACTION_PRESS);
    check_key("\033OD", KEY_LEFT, KEY_ACTION_PRESS);
    check_key("\033[1;1:3C", KEY_RIGHT, KEY_ACTION_RELEASE);
    check_key("\033[97;1:2u", KEY_LEFT, KEY_ACTION_REPEAT);
    check_key("\033[99;5u", KEY_INTERRUPT, KEY_ACTION_PRESS);
    check_key("\003", KEY_INTERRUPT, KEY_ACTION_PRESS);
    check_key("\033", KEY_BACK, KEY_ACTION_PRESS);
    check_key("D", KEY_RIGHT, KEY_ACTION_PRESS);
    CHECK(decode("\033[?11u", false).last.type == EVENT_KEY_RELEASE_AVAILABLE);
    CHECK(decode("\033[?0u", false).count == 0);
    CHECK(decode("\033[O", false).last.type == EVENT_FOCUS_LOST);
    CHECK(decode("\033[[A", true).count == 0);
    CHECK(decode("\033[1111111111111111111111111111111111111111111111111111111111111A", true).count == 0);
}

/** Covers press windows and true held keys. */
static void test_controls(void)
{
    EventBus bus;
    Controls controls;
    event_bus_init(&bus);
    CHECK(controls_init(&controls, &bus));
    Event left = {.type = EVENT_KEY, .data.key = {KEY_LEFT, KEY_ACTION_PRESS}};
    event_bus_publish(&bus, &left);
    DriverInput input = controls_read(&controls);
    CHECK(input.steer < 0 && input.throttle > 0);
    controls_advance(&controls, 0.5f);
    CHECK(controls_read(&controls).steer == 0);

    event_bus_publish(&bus, &(Event){.type = EVENT_KEY_RELEASE_AVAILABLE});
    event_bus_publish(&bus, &left);
    controls_advance(&controls, 5.0f);
    input = controls_read(&controls);
    CHECK(input.steer < 0 && input.throttle == 0);
    left.data.key.action = KEY_ACTION_RELEASE;
    event_bus_publish(&bus, &left);
    CHECK(controls_read(&controls).steer == 0);
}

/** Verifies that every track closes smoothly. */
static void test_tracks(void)
{
    static Track track;
    for (int i = 0; i < TRACK_COUNT; i++) {
        track_build(&track, i);
        const Segment *last = &track.segments[track.segment_count - 1];
        CHECK(track.segment_count > 300 && track.segment_count < TRACK_MAX_SEGMENTS);
        CHECK(fabsf(last->height - track.segments[0].height) < 0.5f);
        CHECK(fabsf(last->heading - track.segments[0].heading) < 0.1f);
        CHECK(track_wrap(&track, -1.0) > 0 && track_wrap(&track, track.length) == 0);
    }
}

/** Steers like an attentive human: holds the lane center and lifts for sharp bends. */
static DriverInput bot_input(const Race *race)
{
    const Car *car = &race->cars[PLAYER_CAR];
    float curve = 0;
    for (float ahead = 0; ahead < 70; ahead += SEGMENT_LENGTH)
        curve = fmaxf(curve, fabsf(track_segment(race->track, car->progress + ahead)->curve));
    float limit = sqrtf(40.0f / fmaxf(curve, 0.0001f)) * 0.95f;
    return (DriverInput){
        .steer = car->x > 0.5f ? -1.0f : car->x < -0.5f ? 1.0f : 0.0f,
        .throttle = car->speed < limit,
        .brake = car->speed > limit + 3.0f,
        .boost = curve < 0.002f,
    };
}

/** Drives every track at every difficulty to the flag. */
static void test_races(void)
{
    static Track track;
    static Race race;
    for (int index = 0; index < TRACK_COUNT; index++) {
        track_build(&track, index);
        for (int difficulty = 0; difficulty < DIFFICULTY_COUNT; difficulty++) {
            race_init(&race, &(RaceSetup){&track, NULL, RACE_MAX_CARS, (Difficulty)difficulty, false});
            CHECK(race_position(&race, PLAYER_CAR) == RACE_MAX_CARS);
            for (int step = 0; step < 120 * 600 && race.phase != RACE_FINISHED; step++) {
                DriverInput input = bot_input(&race);
                race_step(&race, &input, 1.0f / 120.0f);
            }
            const Car *player = &race.cars[PLAYER_CAR];
            CHECK(race.phase == RACE_FINISHED && player->laps_completed == track.laps);
            CHECK(player->best_lap > 0 && player->best_lap * track.laps <= player->finish_time + 0.001);
            int position = race_position(&race, PLAYER_CAR);
            int order[RACE_MAX_CARS];
            race_order(&race, order);
            CHECK(order[position - 1] == PLAYER_CAR);
            printf("%-13s %-7s bot P%d  race %.1fs  best lap %.1fs\n", track.name,
                   difficulty_name((Difficulty)difficulty), position, player->finish_time, player->best_lap);
        }
    }
}

/** Covers persistence, improvement rules and malformed files. */
static void test_records(void)
{
    char directory[] = "/tmp/turbotty-test-XXXXXX";
    char path[128];
    static Records records;
    EventBus bus;
    CHECK(mkdtemp(directory) != NULL);
    snprintf(path, sizeof path, "%s/a/records", directory);

    event_bus_init(&bus);
    CHECK(records_init(&records, &bus, path));
    Event lap = {.type = EVENT_LAP_COMPLETED, .data.race = {.track = 1, .lap = 1, .time = 41.25}};
    event_bus_publish(&bus, &lap);
    CHECK(!records.save_failed);
    lap.data.race.time = 50;
    event_bus_publish(&bus, &lap);
    lap.data.race.time = 10;
    lap.data.race.car = 3;
    event_bus_publish(&bus, &lap);

    event_bus_init(&bus);
    CHECK(records_init(&records, &bus, path));
    CHECK(fabs(records.tracks[1].lap - 41.25) < 0.001 && records.tracks[1].race <= 0);

    FILE *file = fopen(path, "w");
    CHECK(file != NULL);
    if (file) {
        fputs("turbotty-records 1\ncoast -5 x\ndesert\nalpine 99999999999 1000\n", file);
        fclose(file);
    }
    event_bus_init(&bus);
    CHECK(records_init(&records, &bus, path));
    CHECK(records.tracks[0].lap <= 0 && records.tracks[2].lap <= 0 && records.tracks[2].race > 0);

    unlink(path);
    snprintf(path, sizeof path, "%s/a", directory);
    rmdir(path);
    rmdir(directory);
}

/** Renders at extreme sizes in every color mode and checks that static frames cost nothing. */
static void test_rendering(void)
{
    static const int sizes[][2] = {{1, 1}, {7, 3}, {60, 20}, {80, 24}, {500, 40}, {61, 200}};
    static Track track;
    static Race race;
    static Presenter presenter;
    Canvas canvas;
    track_build(&track, 2);
    race_init(&race, &(RaceSetup){&track, NULL, RACE_MAX_CARS, DIFFICULTY_NORMAL, true});
    for (int run = 0; run < 12; run++) {
        int mode = run % 4;
        canvas_init(&canvas, run < 4 ? 1 : 2, run < 8 ? 2 : 3, mode == COLOR_MONO);
        presenter_init(&presenter, (Capabilities){.color = (ColorMode)mode, .unicode = mode != COLOR_256});
        for (size_t i = 0; i < sizeof sizes / sizeof *sizes; i++) {
            for (int step = 0; step < 240; step++)
                race_step(&race, &(DriverInput){0}, 1.0f / 60.0f);
            CHECK(canvas_resize(&canvas, sizes[i][0], sizes[i][1]));
            road_view_draw(&canvas, &race);
            screen_menu(&canvas, MENU_TRACK, 0, DIFFICULTY_EASY, 0.5f);
            CHECK(presenter_encode(&presenter, &canvas) && presenter.length > 0);
            CHECK(presenter_encode(&presenter, &canvas) && presenter.length == 0);
        }
        presenter_free(&presenter);
        canvas_free(&canvas);
    }
}

/** Checks that a cell with only the pixels of `mask` lit is encoded as `expected`. */
static void check_block(int sub_cols, int sub_rows, unsigned mask, const char *expected)
{
    static Presenter presenter;
    Canvas canvas;
    presenter_init(&presenter, (Capabilities){.color = COLOR_TRUE, .unicode = true});
    canvas_init(&canvas, sub_cols, sub_rows, false);
    CHECK(canvas_resize(&canvas, 1, 1));
    for (int i = 0; i < sub_cols * sub_rows; i++)
        if (mask >> i & 1)
            canvas.pixels[i] = (Rgb){255, 255, 255};
    CHECK(presenter_encode(&presenter, &canvas));
    size_t length = strlen(expected);
    CHECK(presenter.length > length && memcmp(presenter.output + presenter.length - length, expected, length) == 0);
    canvas_free(&canvas);
    presenter_free(&presenter);
}

/** Covers the block characters of every grid. */
static void test_blocks(void)
{
    check_block(1, 2, 0x01, "\u2580");
    check_block(2, 2, 0x01, "\u2598");
    check_block(2, 2, 0x09, "\u259a");
    check_block(2, 2, 0x07, "\u259b");
    check_block(2, 3, 0x01, "\U0001FB00");
    check_block(2, 3, 0x15, "\u258c");
    check_block(2, 3, 0x17, "\U0001FB15");
    check_block(2, 3, 0x2b, "\U0001FB28");
    check_block(2, 3, 0x3d, "\U0001FB3A");
    check_block(2, 3, 0x3f, "m ");
}

/** Covers scoring and season progress. */
static void test_championship(void)
{
    static Track track;
    static Race race;
    Championship championship;
    int order[RACE_MAX_CARS];
    track_build(&track, 0);
    race_init(&race, &(RaceSetup){&track, NULL, RACE_MAX_CARS, DIFFICULTY_NORMAL, false});
    championship_init(&championship);
    for (int round = 0; round < TRACK_COUNT; round++) {
        CHECK(!championship_complete(&championship));
        championship_score(&championship, &race);
    }
    CHECK(championship_complete(&championship));
    championship_order(&championship, order);
    CHECK(order[0] == 1 && order[RACE_MAX_CARS - 1] == PLAYER_CAR);
    CHECK(championship.points[1] == 10 * TRACK_COUNT);
}

int main(void)
{
    test_input();
    test_controls();
    test_tracks();
    test_races();
    test_records();
    test_rendering();
    test_blocks();
    test_championship();
    if (failures)
        fprintf(stderr, "%d checks failed\n", failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
