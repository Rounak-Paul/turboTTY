#include "app/app.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/clock.h"
#include "core/event.h"
#include "game/championship.h"
#include "game/controls.h"
#include "game/race.h"
#include "game/records.h"
#include "game/track.h"
#include "platform/input.h"
#include "platform/terminal.h"
#include "render/canvas.h"
#include "render/presenter.h"
#include "view/hud.h"
#include "view/road_view.h"
#include "view/screens.h"

#define SIMULATION_STEP (1.0 / 120.0)
#define MAX_FRAME_SECONDS 0.25
#define ESCAPE_TIMEOUT 0.05
#define FINISH_LAP_OF_HONOR 3.0f
#define RESULT_INPUT_GUARD 0.6f

enum { MAX_CANVAS_COLS = 500, MAX_CANVAS_ROWS = 200, DEFAULT_FPS_RICH = 60, DEFAULT_FPS_BASIC = 30 };

typedef enum {
    SCENE_MENU,
    SCENE_RECORDS,
    SCENE_CONTROLS,
    SCENE_RACE,
    SCENE_PAUSE,
    SCENE_RESULTS,
    SCENE_STANDINGS
} Scene;

typedef enum { MODE_CHAMPIONSHIP, MODE_SINGLE_RACE, MODE_TIME_TRIAL } GameMode;

typedef struct {
    EventBus bus;
    InputDecoder input;
    Controls controls;
    Records records;
    Hud hud;
    Canvas canvas;
    Presenter presenter;
    Track track;
    Race race;
    Championship championship;
    Scene scene;
    float scene_time;
    GameMode mode;
    MenuItem menu_item;
    int pause_item;
    int selected_track;
    Difficulty difficulty;
    double accumulator;
    double last_input;
    double frame_seconds;
    bool too_small;
    bool quit;
    bool suspend;
} App;

/** Switches to `scene` and restarts its clock. */
static void enter_scene(App *app, Scene scene)
{
    app->scene = scene;
    app->scene_time = 0;
}

/** Builds track `index` and puts a fresh grid on it; a demo publishes no events. */
static void load_race(App *app, int index, bool demo)
{
    track_build(&app->track, index);
    race_init(&app->race, &(RaceSetup){
        .track = &app->track,
        .bus = demo ? NULL : &app->bus,
        .car_count = !demo && app->mode == MODE_TIME_TRIAL ? 1 : RACE_MAX_CARS,
        .difficulty = app->difficulty,
        .demo = demo,
    });
    app->accumulator = 0;
}

/** Starts the race on track `index` in the current mode. */
static void start_race(App *app, int index)
{
    load_race(app, index, false);
    hud_reset(&app->hud);
    controls_release_all(&app->controls);
    enter_scene(app, SCENE_RACE);
}

/** Returns to the main menu with a self-driving race behind it. */
static void open_menu(App *app)
{
    load_race(app, app->selected_track, true);
    enter_scene(app, SCENE_MENU);
}

/** Pauses a running race. */
static void pause_race(App *app)
{
    if (app->scene != SCENE_RACE || app->race.phase == RACE_FINISHED)
        return;
    app->pause_item = 0;
    enter_scene(app, SCENE_PAUSE);
}

/** Changes the option on the current menu line by `direction`. */
static void adjust_option(App *app, int direction)
{
    if (app->menu_item == MENU_TRACK) {
        app->selected_track = (app->selected_track + direction + TRACK_COUNT) % TRACK_COUNT;
        load_race(app, app->selected_track, true);
    } else if (app->menu_item == MENU_DIFFICULTY) {
        app->difficulty = (Difficulty)(((int)app->difficulty + direction + DIFFICULTY_COUNT) % DIFFICULTY_COUNT);
    }
}

/** Runs the action of the current menu line. */
static void activate_menu_item(App *app)
{
    switch (app->menu_item) {
    case MENU_CHAMPIONSHIP:
        app->mode = MODE_CHAMPIONSHIP;
        championship_init(&app->championship);
        start_race(app, 0);
        break;
    case MENU_SINGLE_RACE:
        app->mode = MODE_SINGLE_RACE;
        start_race(app, app->selected_track);
        break;
    case MENU_TIME_TRIAL:
        app->mode = MODE_TIME_TRIAL;
        start_race(app, app->selected_track);
        break;
    case MENU_TRACK:
    case MENU_DIFFICULTY: adjust_option(app, 1); break;
    case MENU_RECORDS: enter_scene(app, SCENE_RECORDS); break;
    case MENU_CONTROLS: enter_scene(app, SCENE_CONTROLS); break;
    case MENU_QUIT: app->quit = true; break;
    case MENU_ITEM_COUNT: break;
    }
}

/** Handles `key` in the main menu. */
static void handle_menu_key(App *app, Key key)
{
    switch (key) {
    case KEY_UP: app->menu_item = (MenuItem)(((int)app->menu_item + MENU_ITEM_COUNT - 1) % MENU_ITEM_COUNT); break;
    case KEY_DOWN: app->menu_item = (MenuItem)(((int)app->menu_item + 1) % MENU_ITEM_COUNT); break;
    case KEY_LEFT: adjust_option(app, -1); break;
    case KEY_RIGHT: adjust_option(app, 1); break;
    case KEY_CONFIRM:
    case KEY_BOOST: activate_menu_item(app); break;
    case KEY_BACK: app->quit = true; break;
    default: break;
    }
}

/** Resumes the race without leftover input. */
static void resume_race(App *app)
{
    controls_release_all(&app->controls);
    enter_scene(app, SCENE_RACE);
}

/** Handles `key` in the pause menu. */
static void handle_pause_key(App *app, Key key)
{
    switch (key) {
    case KEY_UP: app->pause_item = (app->pause_item + 2) % 3; break;
    case KEY_DOWN: app->pause_item = (app->pause_item + 1) % 3; break;
    case KEY_PAUSE:
    case KEY_BACK: resume_race(app); break;
    case KEY_CONFIRM:
    case KEY_BOOST:
        if (app->pause_item == 0)
            resume_race(app);
        else if (app->pause_item == 2)
            open_menu(app);
        else if (app->mode != MODE_CHAMPIONSHIP)
            start_race(app, app->track.index);
        break;
    default: break;
    }
}

/** Leaves the results or standings screen toward whatever follows. */
static void continue_after_race(App *app)
{
    if (app->scene == SCENE_RESULTS && app->mode == MODE_CHAMPIONSHIP) {
        championship_score(&app->championship, &app->race);
        enter_scene(app, SCENE_STANDINGS);
    } else if (app->scene == SCENE_STANDINGS && !championship_complete(&app->championship)) {
        start_race(app, app->championship.round);
    } else {
        open_menu(app);
    }
}

/** Observes key events and routes them to the active scene. */
static void on_key(void *context, const Event *event)
{
    App *app = context;
    Key key = event->data.key.key;
    KeyAction action = event->data.key.action;
    if (action == KEY_ACTION_RELEASE)
        return;
    if (key == KEY_INTERRUPT) {
        app->quit = true;
        return;
    }
    if (key == KEY_SUSPEND) {
        app->suspend = true;
        return;
    }
    if (action == KEY_ACTION_REPEAT && key != KEY_UP && key != KEY_DOWN)
        return;
    if (app->too_small) {
        app->quit = key == KEY_BACK;
        return;
    }

    switch (app->scene) {
    case SCENE_MENU: handle_menu_key(app, key); break;
    case SCENE_RECORDS:
    case SCENE_CONTROLS:
        if (key == KEY_CONFIRM || key == KEY_BACK || key == KEY_BOOST)
            enter_scene(app, SCENE_MENU);
        break;
    case SCENE_RACE:
        if (key == KEY_PAUSE || key == KEY_BACK)
            pause_race(app);
        break;
    case SCENE_PAUSE: handle_pause_key(app, key); break;
    case SCENE_RESULTS:
    case SCENE_STANDINGS:
        if (key == KEY_CONFIRM && app->scene_time > RESULT_INPUT_GUARD)
            continue_after_race(app);
        break;
    }
}

/** Observes the terminal losing focus. */
static void on_focus_lost(void *context, const Event *event)
{
    (void)event;
    App *app = context;
    controls_release_all(&app->controls);
    pause_race(app);
}

/** Observes confirmation of the key-release protocol. */
static void on_release_available(void *context, const Event *event)
{
    (void)context;
    (void)event;
    terminal_confirm_key_protocol();
}

/** Observes events that are worth a terminal bell. */
static void on_audible(void *context, const Event *event)
{
    (void)event;
    presenter_ring(context);
}

/** Wires every observer to the bus. */
static bool subscribe_all(App *app, bool bell)
{
    static const EventType audible[] = {EVENT_COUNTDOWN, EVENT_RACE_STARTED, EVENT_COLLISION, EVENT_RECORD_SET};
    bool subscribed = controls_init(&app->controls, &app->bus) && hud_init(&app->hud, &app->bus) &&
                      records_init(&app->records, &app->bus, NULL) &&
                      event_bus_subscribe(&app->bus, EVENT_KEY, on_key, app) &&
                      event_bus_subscribe(&app->bus, EVENT_FOCUS_LOST, on_focus_lost, app) &&
                      event_bus_subscribe(&app->bus, EVENT_KEY_RELEASE_AVAILABLE, on_release_available, app);
    for (size_t i = 0; bell && subscribed && i < sizeof audible / sizeof *audible; i++)
        subscribed = event_bus_subscribe(&app->bus, audible[i], on_audible, &app->presenter);
    return subscribed;
}

/** Fits the canvas to the terminal. */
static bool fit_canvas(App *app)
{
    TerminalSize size = terminal_size();
    int cols = size.cols > MAX_CANVAS_COLS ? MAX_CANVAS_COLS : size.cols;
    int rows = size.rows > MAX_CANVAS_ROWS ? MAX_CANVAS_ROWS : size.rows;
    presenter_invalidate(&app->presenter);
    app->too_small = cols < SCREEN_MIN_COLS || rows < SCREEN_MIN_ROWS;
    if (app->too_small)
        pause_race(app);
    if (app->canvas.cols == cols && app->canvas.rows == rows)
        return true;
    return canvas_resize(&app->canvas, cols, rows);
}

/** Reacts to pending signals and suspend requests. Returns false on an unrecoverable error. */
static bool handle_signals(App *app)
{
    TerminalSignals signals = terminal_take_signals();
    if (signals.quit)
        app->quit = true;
    if (app->quit)
        return true;

    bool refit = signals.resized;
    if (signals.suspend || app->suspend) {
        app->suspend = false;
        pause_race(app);
        controls_release_all(&app->controls);
        if (!terminal_suspend())
            return false;
        refit = true;
    } else if (signals.continued) {
        pause_race(app);
        if (!terminal_reacquire())
            return false;
        refit = true;
    }
    return !refit || fit_canvas(app);
}

/** Reads and dispatches input until `deadline`. Returns false when the terminal is gone. */
static bool pump_input(App *app, double deadline)
{
    unsigned char buffer[256];
    double now = clock_now();
    do {
        int count = terminal_read(buffer, sizeof buffer, deadline - now);
        if (count < 0)
            return false;
        now = clock_now();
        if (count > 0) {
            app->last_input = now;
            input_feed(&app->input, buffer, (size_t)count);
        } else if (now - app->last_input > ESCAPE_TIMEOUT) {
            input_idle(&app->input);
        }
    } while (now < deadline && !app->quit && !app->suspend);
    return true;
}

/** Reports whether the simulation runs in the current scene. */
static bool is_simulating(const App *app)
{
    return !app->too_small && app->scene != SCENE_PAUSE;
}

/** Advances scene timers and the simulation by `elapsed` seconds. */
static void update(App *app, double elapsed)
{
    app->scene_time += (float)elapsed;
    controls_advance(&app->controls, (float)elapsed);
    if (!is_simulating(app))
        return;

    if (app->scene == SCENE_RACE)
        hud_advance(&app->hud, (float)elapsed);
    DriverInput input = controls_read(&app->controls);
    for (app->accumulator += elapsed; app->accumulator >= SIMULATION_STEP; app->accumulator -= SIMULATION_STEP) {
        race_step(&app->race, &input, (float)SIMULATION_STEP);
        input.boost = false;
    }
    if (app->scene == SCENE_RACE && app->race.phase == RACE_FINISHED &&
        app->race.clock - app->race.cars[PLAYER_CAR].finish_time > FINISH_LAP_OF_HONOR)
        enter_scene(app, SCENE_RESULTS);
}

/** Composes the current scene on the canvas. */
static void draw(App *app)
{
    Canvas *canvas = &app->canvas;
    if (app->too_small) {
        screen_too_small(canvas);
        return;
    }
    canvas_clear_text(canvas);
    road_view_draw(canvas, &app->race);

    switch (app->scene) {
    case SCENE_MENU: screen_menu(canvas, app->menu_item, app->selected_track, app->difficulty, app->scene_time); break;
    case SCENE_RECORDS: screen_records(canvas, &app->records); break;
    case SCENE_CONTROLS: screen_controls(canvas, app->controls.release_events); break;
    case SCENE_RACE: hud_draw(&app->hud, canvas, &app->race, app->records.tracks[app->track.index].lap); break;
    case SCENE_PAUSE: screen_pause(canvas, app->pause_item, app->mode != MODE_CHAMPIONSHIP); break;
    case SCENE_RESULTS: screen_results(canvas, &app->race, &app->records, app->mode == MODE_CHAMPIONSHIP); break;
    case SCENE_STANDINGS: screen_standings(canvas, &app->championship); break;
    }
}

/** Runs frames until the user quits. Returns NULL, or a description of what failed. */
static const char *run_loop(App *app)
{
    double previous = clock_now();
    double deadline = previous;
    while (true) {
        if (!handle_signals(app))
            return "cannot restore the game screen";
        if (app->quit)
            return NULL;

        double now = clock_now();
        double elapsed = now - previous;
        previous = now;
        update(app, elapsed > MAX_FRAME_SECONDS ? MAX_FRAME_SECONDS : elapsed);
        draw(app);
        if (!presenter_encode(&app->presenter, &app->canvas))
            return "out of memory";
        if (!terminal_write(app->presenter.output, app->presenter.length))
            return NULL;

        deadline += app->frame_seconds;
        now = clock_now();
        if (deadline < now)
            deadline = now;
        if (!pump_input(app, deadline))
            return NULL;
    }
}

int app_run(const AppOptions *options)
{
    App *app = calloc(1, sizeof *app);
    if (!app) {
        fputs("turbotty: out of memory\n", stderr);
        return EXIT_FAILURE;
    }
    int frame_rate = options->frame_rate;
    if (frame_rate <= 0)
        frame_rate = options->capabilities.color == COLOR_TRUE ? DEFAULT_FPS_RICH : DEFAULT_FPS_BASIC;
    app->frame_seconds = 1.0 / frame_rate;
    app->difficulty = DIFFICULTY_NORMAL;
    bool coarse = options->capabilities.color == COLOR_MONO || !options->capabilities.unicode;
    BlockMode blocks = coarse ? BLOCKS_HALF : options->capabilities.blocks;
    canvas_init(&app->canvas, blocks == BLOCKS_HALF ? 1 : 2, blocks == BLOCKS_SEXTANT ? 3 : 2, coarse);
    event_bus_init(&app->bus);
    presenter_init(&app->presenter, options->capabilities);
    input_init(&app->input, &app->bus);

    const char *error = NULL;
    if (!subscribe_all(app, options->bell))
        error = "cannot initialize";
    else if (!terminal_open(options->capabilities.extended_protocols))
        error = errno == ENOTTY ? "standard input and output must be a terminal" : strerror(errno);
    else {
        open_menu(app);
        error = fit_canvas(app) ? run_loop(app) : "out of memory";
    }

    terminal_close();
    canvas_free(&app->canvas);
    presenter_free(&app->presenter);
    free(app);
    if (error)
        fprintf(stderr, "turbotty: %s\n", error);
    return error ? EXIT_FAILURE : EXIT_SUCCESS;
}
