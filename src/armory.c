/*
 * armory.c - Second page of the shop: special weapons sold for scrap.
 */
#include "armory.h"

#include "game.h"
#include "text.h"
#include "ui.h"

#include <stdio.h>

#define COLUMNS        3
#define CARD_W         340.0f
#define CARD_H         112.0f
#define CARD_GAP_X     16.0f
#define CARD_GAP_Y     8.0f
#define CARDS_LEFT     114.0f
#define CARDS_TOP      170.0f
#define CARD_PADDING   12.0f
#define MAGAZINE_SHARE 60 /* A magazine costs 60% of its weapon. */
#define LABEL_BUFFER   40
#define NOTE_Y         532.0f

static const sfColor CARD_FILL = {30, 36, 64, 240};
static const sfColor CARD_HOVER = {52, 62, 104, 250};
static const sfColor AVAILABLE = {120, 240, 130, 255};
static const sfColor UNAVAILABLE = {120, 124, 140, 255};
static const sfColor TITLE_COLOR = {255, 210, 90, 255};
static const sfColor DESCRIPTION = {200, 208, 235, 255};

sfFloatRect armory_license_rect(void)
{
    sfFloatRect rect = {240.0f, 200.0f, 800.0f, 300.0f};

    return rect;
}

sfFloatRect armory_weapon_rect(weapon_id_t id)
{
    int slot = (int)id - 1;
    int column = slot % COLUMNS;
    int row = slot / COLUMNS;
    sfFloatRect rect = {CARDS_LEFT + (float)column * (CARD_W + CARD_GAP_X),
                        CARDS_TOP + (float)row * (CARD_H + CARD_GAP_Y), CARD_W,
                        CARD_H};

    return rect;
}

int armory_price(const game_t *game, weapon_id_t id)
{
    int price = weapon_info(id)->price;

    return weapon_is_owned(game, id) ? price * MAGAZINE_SHARE / 100 : price;
}

int armory_hovered(const game_t *game)
{
    if (!game->player.licensed) {
        return ui_contains(armory_license_rect(), game->mouse) ? ARMORY_LICENSE
                                                               : UI_NO_WIDGET;
    }
    for (int id = WEAPON_NONE + 1; id < WEAPON_COUNT; id++) {
        if (ui_contains(armory_weapon_rect((weapon_id_t)id), game->mouse)) {
            return id;
        }
    }
    return UI_NO_WIDGET;
}

/* Takes `cost` scrap from the player; false (with a buzz) if too poor. */
static bool pay(game_t *game, int cost)
{
    if (game->player.scrap < cost) {
        game_play_sound(game, SFX_DENY, 1.0f);
        return false;
    }
    game->player.scrap -= cost;
    game_play_sound(game, SFX_BUY, 1.0f);
    return true;
}

static void buy_license(game_t *game)
{
    if (!pay(game, ARMORY_LICENSE_COST)) {
        return;
    }
    game->player.licensed = true;
    fx_callout(&game->fx, "ARMORY UNLOCKED!", TITLE_COLOR);
    fx_flash(&game->fx, TITLE_COLOR, 0.35f);
    game_play_sound(game, SFX_CALLOUT, 1.0f);
}

static void buy_weapon(game_t *game, weapon_id_t id)
{
    sfFloatRect card = armory_weapon_rect(id);
    bool spare = false;

    if (!pay(game, armory_price(game, id))) {
        return;
    }
    spare = weapon_grant(game, id);
    fx_popup(&game->fx, vec2(card.left + card.width * 0.5f, card.top),
             spare ? "+1 MAGAZINE" : "ARMED!", 3.0f, weapon_info(id)->color);
}

void armory_click(game_t *game)
{
    int widget = armory_hovered(game);

    if (widget == ARMORY_LICENSE) {
        buy_license(game);
    } else if (widget != UI_NO_WIDGET) {
        buy_weapon(game, (weapon_id_t)widget);
    }
}

static void draw_centered(draw_t *draw, const char *text, float y, float scale,
                          sfColor color)
{
    text_draw(draw, text, vec2(SCREEN_W * 0.5f, y),
              text_style(scale, color, TEXT_CENTER));
}

/* Locked armory: one big offer for the Arms License. */
static void draw_license(const game_t *game, draw_t *draw)
{
    sfFloatRect panel = armory_license_rect();
    bool hovered = ui_contains(panel, game->mouse);
    bool affordable = (game->player.scrap >= ARMORY_LICENSE_COST);
    sfColor accent = affordable ? AVAILABLE : UNAVAILABLE;
    char label[LABEL_BUFFER];

    snprintf(label, sizeof(label), "%d SCRAP", ARMORY_LICENSE_COST);
    ui_panel(draw, panel, accent, hovered ? CARD_HOVER : CARD_FILL);
    draw_centered(draw, "ARMS LICENSE", panel.top + 28.0f, 6.0f, TITLE_COLOR);
    draw_centered(draw, "OPENS THE ARMORY FOR THE REST OF THE RUN",
                  panel.top + 100.0f, 2.5f, DESCRIPTION);
    draw_centered(draw, "SPEND YOUR SCRAP ON SPECIAL WEAPONS AND MAGAZINES",
                  panel.top + 130.0f, 2.5f, DESCRIPTION);
    draw_centered(draw, label, panel.top + 184.0f, 5.0f, accent);
    draw_centered(draw, affordable ? "CLICK TO BUY" : "NOT ENOUGH SCRAP YET",
                  panel.top + 246.0f, 2.5f, accent);
}

/* Last line of a weapon card: what buying it does right now. */
static void describe_offer(const game_t *game, weapon_id_t id, char *text,
                           size_t size)
{
    const arsenal_t *arsenal = &game->arsenal;

    if (arsenal->held == id) {
        snprintf(text, size, "HELD: %d +%d MAG. BUY +1", arsenal->ammo,
                 arsenal->spare);
    } else if (weapon_is_owned(game, id)) {
        snprintf(text, size, "IN YOUR STACK. BUY +1 MAG");
    } else if (arsenal->held != WEAPON_NONE) {
        snprintf(text, size, "STACKS ON YOUR %s",
                 weapon_info(arsenal->held)->name);
    } else {
        snprintf(text, size, "COMES WITH 1 MAGAZINE");
    }
}

static void draw_weapon_card(const game_t *game, draw_t *draw, weapon_id_t id)
{
    const weapon_info_t *info = weapon_info(id);
    sfFloatRect card = armory_weapon_rect(id);
    int price = armory_price(game, id);
    bool hovered = ui_contains(card, game->mouse);
    sfColor accent = (game->player.scrap >= price) ? AVAILABLE : UNAVAILABLE;
    sfVector2f origin = vec2(card.left + CARD_PADDING, card.top + CARD_PADDING);
    float right = card.left + card.width - CARD_PADDING;
    char label[LABEL_BUFFER];

    ui_panel(draw, card, accent, hovered ? CARD_HOVER : CARD_FILL);
    text_draw(draw, info->name, origin,
              text_style(2.5f, info->color, TEXT_LEFT));
    snprintf(label, sizeof(label), "%d SCRAP", price);
    text_draw(draw, label, vec2(right, origin.y + 2.0f),
              text_style(2.5f, accent, TEXT_RIGHT));
    text_draw(draw, info->summary, vec2(origin.x, origin.y + 32.0f),
              text_style(2.0f, DESCRIPTION, TEXT_LEFT));
    snprintf(label, sizeof(label), "%d ROUNDS PER MAGAZINE", info->clip);
    text_draw(draw, label, vec2(origin.x, origin.y + 56.0f),
              text_style(2.0f, UNAVAILABLE, TEXT_LEFT));
    describe_offer(game, id, label, sizeof(label));
    text_draw(draw, label, vec2(origin.x, origin.y + 82.0f),
              text_style(2.0f, accent, TEXT_LEFT));
}

void armory_draw(const game_t *game, draw_t *draw)
{
    if (!game->player.licensed) {
        draw_license(game, draw);
        return;
    }
    for (int id = WEAPON_NONE + 1; id < WEAPON_COUNT; id++) {
        draw_weapon_card(game, draw, (weapon_id_t)id);
    }
    draw_centered(draw,
                  "WEAPONS STACK: AN EMPTY ONE GIVES WAY TO THE ONE BELOW",
                  NOTE_Y, 2.0f, DESCRIPTION);
    draw_centered(draw, "MAGAZINES STACK WITHOUT LIMIT - Q OR WHEEL SWAPS GUNS",
                  NOTE_Y + 22.0f, 2.0f, DESCRIPTION);
}
