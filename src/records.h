/*
 * records.h - Records screen: best scores, lifetime stats, achievements.
 */
#ifndef SS_RECORDS_H
#define SS_RECORDS_H

#include "draw.h"

typedef struct game game_t;

void records_draw(const game_t *game, draw_t *draw);

#endif /* SS_RECORDS_H */
