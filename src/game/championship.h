#ifndef TURBOTTY_GAME_CHAMPIONSHIP_H
#define TURBOTTY_GAME_CHAMPIONSHIP_H

#include "game/race.h"

/** Season state: one race per track, points accumulated per car. */
typedef struct {
    int round;
    int points[RACE_MAX_CARS];
} Championship;

/** Starts a new season. */
void championship_init(Championship *championship);

/** Returns the points awarded for 1-based `position`. */
int championship_points_for(int position);

/** Awards points for the classification of `race` and moves on to the next round. */
void championship_score(Championship *championship, const Race *race);

/** Reports whether every round has been driven. */
bool championship_complete(const Championship *championship);

/** Writes car indices to `order`, points leader first; ties favor the lower index. */
void championship_order(const Championship *championship, int order[RACE_MAX_CARS]);

#endif
