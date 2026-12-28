#include "game/championship.h"

#include <string.h>

void championship_init(Championship *championship)
{
    memset(championship, 0, sizeof *championship);
}

int championship_points_for(int position)
{
    static const int points[RACE_MAX_CARS] = {10, 8, 6, 5, 4, 3, 2, 1};
    return position >= 1 && position <= RACE_MAX_CARS ? points[position - 1] : 0;
}

void championship_score(Championship *championship, const Race *race)
{
    for (int car = 0; car < race->car_count; car++)
        championship->points[car] += championship_points_for(race_position(race, car));
    championship->round++;
}

bool championship_complete(const Championship *championship)
{
    return championship->round >= TRACK_COUNT;
}

void championship_order(const Championship *championship, int order[RACE_MAX_CARS])
{
    for (int i = 0; i < RACE_MAX_CARS; i++) {
        int slot = i;
        for (; slot > 0 && championship->points[i] > championship->points[order[slot - 1]]; slot--)
            order[slot] = order[slot - 1];
        order[slot] = i;
    }
}
