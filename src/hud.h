/*
 * hud.h - In-run interface: score, combo, ammo, effects, banners, crosshair.
 */
#ifndef SS_HUD_H
#define SS_HUD_H

#include "draw.h"

typedef struct game game_t;

void hud_draw(const game_t *game, draw_t *draw);
void hud_draw_crosshair(const game_t *game, draw_t *draw);

#endif /* SS_HUD_H */
