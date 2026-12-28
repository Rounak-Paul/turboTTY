#ifndef TURBOTTY_APP_APP_H
#define TURBOTTY_APP_APP_H

#include <stdbool.h>

#include "platform/capabilities.h"

/** Startup configuration; `frame_rate` 0 selects a default suited to the terminal. */
typedef struct {
    Capabilities capabilities;
    int frame_rate;
    bool bell;
} AppOptions;

/** Runs the game until the user quits. Returns a process exit status. */
int app_run(const AppOptions *options);

#endif
