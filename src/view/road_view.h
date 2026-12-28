#ifndef TURBOTTY_VIEW_ROAD_VIEW_H
#define TURBOTTY_VIEW_ROAD_VIEW_H

#include "game/race.h"
#include "render/canvas.h"

/** Draws the race world as seen from behind the player car over the whole canvas. */
void road_view_draw(Canvas *canvas, const Race *race);

#endif
