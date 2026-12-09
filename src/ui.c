/*
 * ui.c - Small immediate-mode widgets shared by menus and overlays.
 */
#include "ui.h"

#include "game.h"
#include "text.h"

#define BORDER       4.0f
#define HOVER_GROWTH 6.0f
#define LABEL_SCALE  3.0f
#define LABEL_HEIGHT (7.0f * LABEL_SCALE)

static const sfColor BUTTON_BORDER = {255, 210, 90, 255};
static const sfColor BUTTON_IDLE = {30, 36, 64, 235};
static const sfColor BUTTON_HOT = {70, 84, 140, 250};

bool ui_contains(sfFloatRect rect, sfVector2f point)
{
    return sfFloatRect_contains(&rect, point.x, point.y) == sfTrue;
}

void ui_panel(draw_t *draw, sfFloatRect rect, sfColor border, sfColor fill)
{
    sfFloatRect inner = {rect.left + BORDER, rect.top + BORDER,
                         rect.width - BORDER * 2.0f,
                         rect.height - BORDER * 2.0f};

    draw_rect(draw, rect, border);
    draw_rect(draw, inner, fill);
}

void ui_button(draw_t *draw, sfFloatRect rect, const char *label, bool hovered)
{
    float growth = hovered ? HOVER_GROWTH : 0.0f;
    sfFloatRect shape = {rect.left - growth, rect.top - growth * 0.5f,
                         rect.width + growth * 2.0f, rect.height + growth};
    sfVector2f label_position =
        vec2(rect.left + rect.width * 0.5f,
             rect.top + (rect.height - LABEL_HEIGHT) * 0.5f);

    ui_panel(draw, shape, hovered ? sfWhite : BUTTON_BORDER,
             hovered ? BUTTON_HOT : BUTTON_IDLE);
    text_draw(draw, label, label_position,
              text_style(LABEL_SCALE, sfWhite, TEXT_CENTER));
}

void ui_track_hover(game_t *game, int widget)
{
    if (widget != game->hovered_widget && widget != UI_NO_WIDGET) {
        game_play_sound(game, SFX_HOVER, 1.0f);
    }
    game->hovered_widget = widget;
}
