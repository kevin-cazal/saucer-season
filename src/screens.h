/*
 * screens.h - Full-screen overlays: pause and game over.
 */
#ifndef SS_SCREENS_H
#define SS_SCREENS_H

#include "draw.h"

typedef struct game game_t;

void screens_draw_pause(draw_t *draw);
void screens_draw_game_over(const game_t *game, draw_t *draw);

#endif /* SS_SCREENS_H */
