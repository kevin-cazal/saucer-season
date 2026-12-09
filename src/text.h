/*
 * text.h - Built-in 5x7 pixel font; the game ships without any asset file.
 *
 * Supported characters are ASCII 32 to 90 (lowercase letters are drawn as
 * uppercase); anything else is rendered as '?'.
 */
#ifndef SS_TEXT_H
#define SS_TEXT_H

#include "draw.h"

#include <stdbool.h>

typedef enum {
    TEXT_LEFT,
    TEXT_CENTER,
    TEXT_RIGHT,
} text_align_t;

typedef struct {
    float scale; /* Size of one font pixel, in world units. */
    sfColor color;
    text_align_t align;
    bool shadow;
} text_style_t;

/* Shadowed style, the default look of every label in the game. */
text_style_t text_style(float scale, sfColor color, text_align_t align);

float text_width(const char *text, float scale);

/* Draws one line; `position` is the top of the anchor selected by align. */
void text_draw(draw_t *draw, const char *text, sfVector2f position,
               text_style_t style);

#endif /* SS_TEXT_H */
