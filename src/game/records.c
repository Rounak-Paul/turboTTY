#include "game/records.h"

#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define RECORDS_HEADER "turbotty-records 1"

enum { MAX_MILLISECONDS = 24 * 60 * 60 * 1000 };

/** Writes the default records location to `path`, leaving it empty when there is no home. */
static void default_path(char path[RECORDS_MAX_PATH])
{
    const char *data = getenv("XDG_DATA_HOME");
    const char *home = getenv("HOME");
    int length = 0;
    if (data && data[0] == '/')
        length = snprintf(path, RECORDS_MAX_PATH, "%s/turbotty/records", data);
    else if (home && home[0] == '/')
        length = snprintf(path, RECORDS_MAX_PATH, "%s/.local/share/turbotty/records", home);
    if (length <= 0 || length >= RECORDS_MAX_PATH)
        path[0] = '\0';
}

/** Creates every missing parent directory of `path`. */
static bool create_parents(const char *path)
{
    char buffer[RECORDS_MAX_PATH];
    snprintf(buffer, sizeof buffer, "%s", path);
    for (char *slash = strchr(buffer + 1, '/'); slash; slash = strchr(slash + 1, '/')) {
        *slash = '\0';
        if (mkdir(buffer, 0755) != 0 && errno != EEXIST && errno != EISDIR)
            return false;
        *slash = '/';
    }
    return true;
}

/** Converts stored milliseconds to seconds, rejecting implausible values. */
static double seconds_from(long milliseconds)
{
    return milliseconds > 0 && milliseconds < MAX_MILLISECONDS ? (double)milliseconds / 1000.0 : 0;
}

/** Reads the records file if it exists and has a known header. */
static void load(Records *records)
{
    FILE *file = records->path[0] ? fopen(records->path, "r") : NULL;
    if (!file)
        return;
    char line[128];
    if (fgets(line, sizeof line, file) && strncmp(line, RECORDS_HEADER, sizeof RECORDS_HEADER - 1) == 0) {
        while (fgets(line, sizeof line, file)) {
            char id[32];
            long lap, race;
            if (sscanf(line, "%31s %ld %ld", id, &lap, &race) != 3)
                continue;
            for (int i = 0; i < TRACK_COUNT; i++)
                if (strcmp(id, track_id(i)) == 0)
                    records->tracks[i] = (TrackRecord){seconds_from(lap), seconds_from(race)};
        }
    }
    fclose(file);
}

/** Stores `time` in `record` when it is an improvement and announces it. */
static void improve(Records *records, double *record, const Event *source)
{
    double time = source->data.race.time;
    if (time <= 0 || (*record > 0 && time >= *record))
        return;
    *record = time;
    records->save_failed = !records_save(records);
    event_bus_publish(records->bus, &(Event){.type = EVENT_RECORD_SET, .data.race = source->data.race});
}

/** Observes completed laps. */
static void on_lap(void *context, const Event *event)
{
    Records *records = context;
    if (event->data.race.car == 0)
        improve(records, &records->tracks[event->data.race.track].lap, event);
}

/** Observes finished cars. */
static void on_finish(void *context, const Event *event)
{
    Records *records = context;
    if (event->data.race.car == 0)
        improve(records, &records->tracks[event->data.race.track].race, event);
}

bool records_init(Records *records, EventBus *bus, const char *path)
{
    memset(records, 0, sizeof *records);
    records->bus = bus;
    if (!path)
        default_path(records->path);
    else if (snprintf(records->path, sizeof records->path, "%s", path) >= (int)sizeof records->path)
        records->path[0] = '\0';
    load(records);
    return event_bus_subscribe(bus, EVENT_LAP_COMPLETED, on_lap, records) &&
           event_bus_subscribe(bus, EVENT_CAR_FINISHED, on_finish, records);
}

bool records_save(const Records *records)
{
    char temporary[RECORDS_MAX_PATH + 32];
    if (!records->path[0] || !create_parents(records->path))
        return false;
    snprintf(temporary, sizeof temporary, "%s.%ld.tmp", records->path, (long)getpid());

    int descriptor = open(temporary, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
    FILE *file = descriptor >= 0 ? fdopen(descriptor, "w") : NULL;
    if (!file) {
        if (descriptor >= 0) {
            close(descriptor);
            unlink(temporary);
        }
        return false;
    }
    fprintf(file, "%s\n", RECORDS_HEADER);
    for (int i = 0; i < TRACK_COUNT; i++)
        fprintf(file, "%s %ld %ld\n", track_id(i), lround(records->tracks[i].lap * 1000.0),
                lround(records->tracks[i].race * 1000.0));
    bool written = !ferror(file);
    written = fclose(file) == 0 && written;
    if (written && rename(temporary, records->path) == 0)
        return true;
    unlink(temporary);
    return false;
}
