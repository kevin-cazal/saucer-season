/*
 * shop.h - Between-wave shop where scrap buys permanent upgrades.
 */
#ifndef SS_SHOP_H
#define SS_SHOP_H

#include "draw.h"

#include "player.h"

typedef enum {
    SHOP_PAGE_UPGRADES,
    SHOP_PAGE_ARMORY, /* Weapons for scrap, behind the Arms License. */
    SHOP_PAGE_COUNT,
} shop_page_t;

/* Price of the next level of `upgrade` for this player. */
int shop_cost(const player_t *player, upgrade_t upgrade);

/* Gives a random upgrade for free (modes without a shop). */
void shop_grant_random(game_t *game);

/* Screen areas, exposed for the autoplay bot. */
sfFloatRect shop_card_rect(upgrade_t upgrade);
sfFloatRect shop_next_button_rect(void);
sfFloatRect shop_tab_rect(shop_page_t page);

/* Widget under the cursor (unique id per card, tab and button). */
int shop_hovered(const game_t *game);

/* Handles a click at the current mouse position. */
void shop_click(game_t *game);
void shop_draw(const game_t *game, draw_t *draw);

#endif /* SS_SHOP_H */
