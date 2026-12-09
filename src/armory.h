/*
 * armory.h - Second page of the shop: special weapons sold for scrap.
 *
 * The armory is the late-game money sink. It opens once the (expensive)
 * Arms License is bought, then sells weapons and magazines without limit.
 */
#ifndef SS_ARMORY_H
#define SS_ARMORY_H

#include "draw.h"
#include "weapon.h"

#define ARMORY_LICENSE_COST 800

/* What armory_hovered() returns over the license; weapons use their id. */
#define ARMORY_LICENSE 0

/* Screen areas, exposed for the autoplay bot. */
sfFloatRect armory_license_rect(void);
sfFloatRect armory_weapon_rect(weapon_id_t id);

/* Price of `id`: a full weapon, or a magazine when it is already held. */
int armory_price(const game_t *game, weapon_id_t id);

/* ARMORY_LICENSE, a weapon id, or UI_NO_WIDGET. */
int armory_hovered(const game_t *game);

/* Handles a click at the current mouse position. */
void armory_click(game_t *game);
void armory_draw(const game_t *game, draw_t *draw);

#endif /* SS_ARMORY_H */
