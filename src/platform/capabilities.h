#ifndef TURBOTTY_PLATFORM_CAPABILITIES_H
#define TURBOTTY_PLATFORM_CAPABILITIES_H

#include <stdbool.h>

typedef enum { COLOR_MONO, COLOR_16, COLOR_256, COLOR_TRUE } ColorMode;

/** Pixel grid drawn inside one character cell: 1x2, 2x2 or 2x3. */
typedef enum { BLOCKS_HALF, BLOCKS_QUADRANT, BLOCKS_SEXTANT } BlockMode;

/** What the attached terminal can display and understand. */
typedef struct {
    ColorMode color;
    BlockMode blocks;
    bool unicode;
    bool extended_protocols;
    bool addressable;
} Capabilities;

/** Derives terminal capabilities from TERM, TERM_PROGRAM, COLORTERM, NO_COLOR and the locale variables. */
Capabilities capabilities_detect(void);

#endif
