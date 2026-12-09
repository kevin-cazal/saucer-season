/*
 * controls.h - Controller screen: choose the button of each action.
 */
#ifndef SS_CONTROLS_H
#define SS_CONTROLS_H

#include "draw.h"
#include "pad.h"

typedef struct game game_t;

/* Rows of the screen: one per pad_action_t, then these. */
typedef enum {
    CONTROLS_SPEED = PAD_ACTION_COUNT,
    CONTROLS_ASSIST,
    CONTROLS_RESET,
    CONTROLS_BACK,
    CONTROLS_ROW_COUNT,
} controls_row_t;

sfFloatRect controls_row_rect(int row);

/* Row under the cursor, or UI_NO_WIDGET. */
int controls_hovered(const game_t *game);

/* Starts listening for a button, or changes the clicked setting. */
void controls_click(game_t *game);
void controls_draw(const game_t *game, draw_t *draw);

#endif /* SS_CONTROLS_H */
