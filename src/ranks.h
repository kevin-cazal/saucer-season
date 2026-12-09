/*
 * ranks.h - Leaderboard screen: online best runs and the player's name.
 */
#ifndef SS_RANKS_H
#define SS_RANKS_H

#include "draw.h"
#include "mode.h"

typedef struct game game_t;

/* Widgets: one tab per solo mode, then the back button. */
#define RANKS_BACK         MODE_SOLO_COUNT
#define RANKS_WIDGET_COUNT (MODE_SOLO_COUNT + 1)

sfFloatRect ranks_widget_rect(int widget);

/* Widget under the cursor, or UI_NO_WIDGET. */
int ranks_hovered(const game_t *game);

/* Opens the screen and asks the server for the table on display. */
void ranks_open(game_t *game);
void ranks_click(game_t *game);

/* Back to the menu; a name left empty goes back to the default. */
void ranks_leave(game_t *game);

/* Edits the player's name with a typed character (8 = backspace). */
void ranks_type(game_t *game, unsigned character);
void ranks_draw(const game_t *game, draw_t *draw);

#endif /* SS_RANKS_H */
