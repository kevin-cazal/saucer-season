/*
 * ui.h - Small immediate-mode widgets shared by menus and overlays.
 */
#ifndef SS_UI_H
#define SS_UI_H

#include "draw.h"

#include <stdbool.h>

typedef struct game game_t;

#define UI_NO_WIDGET (-1)

bool ui_contains(sfFloatRect rect, sfVector2f point);

/* Bordered rectangle. */
void ui_panel(draw_t *draw, sfFloatRect rect, sfColor border, sfColor fill);

/* Push button; swells and lights up while `hovered`. */
void ui_button(draw_t *draw, sfFloatRect rect, const char *label, bool hovered);

/*
 * Tells the game which widget is under the cursor this frame (or
 * UI_NO_WIDGET) so that it can play a blip when the hover changes.
 */
void ui_track_hover(game_t *game, int widget);

#endif /* SS_UI_H */
