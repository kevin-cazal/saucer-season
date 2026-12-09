/*
 * menu.h - Title screen: mode selection and access to the other screens.
 */
#ifndef SS_MENU_H
#define SS_MENU_H

#include "draw.h"

typedef struct game game_t;

typedef enum {
    MENU_CLASSIC,
    MENU_RUSH,
    MENU_LAST_STAND,
    MENU_RECORDS,
    MENU_RANKS,
    MENU_OPTIONS,
    MENU_ONLINE,
    MENU_QUIT,
    MENU_BUTTON_COUNT,
} menu_button_t;

sfFloatRect menu_button_rect(menu_button_t button);

/* Button under the cursor, or UI_NO_WIDGET. */
int menu_hovered(const game_t *game);

/* Handles a click at the current mouse position. */
void menu_click(game_t *game);
void menu_draw(const game_t *game, draw_t *draw);

#endif /* SS_MENU_H */
