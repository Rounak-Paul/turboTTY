#ifndef TURBOTTY_PLATFORM_INPUT_H
#define TURBOTTY_PLATFORM_INPUT_H

#include <stddef.h>

#include "core/event.h"

typedef enum { INPUT_GROUND, INPUT_ESCAPE, INPUT_CSI, INPUT_SS3, INPUT_SKIP_ONE } InputState;

enum { INPUT_MAX_PARAMETERS = 48 };

/** Incremental decoder turning terminal bytes into bus events. */
typedef struct {
    const EventBus *bus;
    InputState state;
    char parameters[INPUT_MAX_PARAMETERS];
    size_t parameter_length;
} InputDecoder;

/** Prepares `decoder` to publish on `bus`. */
void input_init(InputDecoder *decoder, const EventBus *bus);

/** Decodes `length` bytes; sequences may be split across calls. */
void input_feed(InputDecoder *decoder, const unsigned char *bytes, size_t length);

/** Resolves a dangling escape byte as the Escape key once the line has gone quiet. */
void input_idle(InputDecoder *decoder);

#endif
