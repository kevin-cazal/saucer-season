/*
 * shop.c - Between-wave shop where scrap buys permanent upgrades.
 */
#include "shop.h"

#include "armory.h"
#include "game.h"
#include "text.h"
#include "ui.h"

#include <stdio.h>

#define SHOP_COLUMNS   3
#define CARD_W         340.0f
#define CARD_H         60.0f
#define CARD_GAP_X     16.0f
#define CARD_GAP_Y     8.0f
#define CARDS_LEFT     114.0f
#define CARDS_TOP      162.0f
#define CARD_PADDING   9.0f
#define PIP_SIZE       9.0f
#define PIP_GAP        4.0f
#define PIP_MAX_SHOWN  5
#define REPLANT_LEVELS 99
#define LABEL_BUFFER   32
#define TAB_W          220.0f
#define TAB_H          34.0f
#define TAB_GAP        16.0f
#define TAB_TOP        116.0f

/* Widget ids: upgrade cards come first, numbered like upgrade_t. */
#define WIDGET_NEXT   UPGRADE_COUNT
#define WIDGET_TAB    (UPGRADE_COUNT + 1)
#define WIDGET_ARMORY (WIDGET_TAB + SHOP_PAGE_COUNT)

typedef struct {
    const char *name;
    const char *description;
    int base_cost;
    int max_level;
    bool needs_shop; /* Pointless in the modes that have no shop. */
} upgrade_info_t;

static const upgrade_info_t UPGRADE_INFOS[UPGRADE_COUNT] = {
    [UPGRADE_CLIP] = {"BIGGER DRUM", "+2 SHELLS PER CLIP", 60, 4, false},
    [UPGRADE_RELOAD] = {"QUICK HANDS", "RELOAD 20% FASTER", 60, 4, false},
    [UPGRADE_BLAST] = {"WIDE BORE", "BIGGER BLAST RADIUS", 80, 4, false},
    [UPGRADE_DAMAGE] = {"HEAVY SLUGS", "+1 DAMAGE PER SHOT", 200, 2, false},
    [UPGRADE_CRIT] = {"HOLLOW POINTS", "+12% TRIPLE DAMAGE", 100, 4, false},
    [UPGRADE_AUTOLOADER] = {"AUTOLOADER", "KILLS MAY REFUND SHELL", 90, 3,
                            false},
    [UPGRADE_ARC] = {"ARC ROUNDS", "KILLS ZAP A NEIGHBOUR", 110, 3, false},
    [UPGRADE_GUARD] = {"COMBO GUARD", "FORGIVES 1 MISS A WAVE", 90, 3, false},
    [UPGRADE_FRENZY] = {"FRENZY", "COMBO CAP +2", 120, 3, false},
    [UPGRADE_CAPACITOR] = {"CAPACITOR", "THUNDER CHARGES FASTER", 90, 3, false},
    [UPGRADE_STORM] = {"STORM CELL", "THUNDER HITS 2 MORE", 110, 3, false},
    [UPGRADE_DYNAMO] = {"DYNAMO", "WAVES START CHARGED", 80, 4, false},
    [UPGRADE_LUCK] = {"LUCKY CHARM", "MORE SUPPLY DROPS", 70, 3, false},
    [UPGRADE_FUSE] = {"LONG FUSE", "POWER-UPS LAST LONGER", 70, 4, false},
    [UPGRADE_MAGNET] = {"SCRAP MAGNET", "+25% SCRAP PER KILL", 80, 4, true},
    [UPGRADE_SAVINGS] = {"PIGGY BANK", "10% INTEREST ON SCRAP", 100, 3, true},
    [UPGRADE_SCARECROW] = {"SCARECROW", "SLOWER TRACTOR BEAMS", 90, 3, false},
    [UPGRADE_REPLANT] = {"REPLANT", "REGROW A LOST PUMPKIN", 150,
                         REPLANT_LEVELS, true},
};

static const sfColor OVERLAY = {8, 10, 24, 200};
static const sfColor CARD_FILL = {30, 36, 64, 240};
static const sfColor CARD_HOVER = {52, 62, 104, 250};
static const sfColor AVAILABLE = {120, 240, 130, 255};
static const sfColor UNAVAILABLE = {120, 124, 140, 255};
static const sfColor TITLE_COLOR = {255, 210, 90, 255};
static const sfColor DESCRIPTION = {200, 208, 235, 255};
static const sfColor PIP_EMPTY = {60, 66, 90, 255};

int shop_cost(const player_t *player, upgrade_t upgrade)
{
    return UPGRADE_INFOS[upgrade].base_cost * (player->upgrades[upgrade] + 1);
}

sfFloatRect shop_card_rect(upgrade_t upgrade)
{
    int column = (int)upgrade % SHOP_COLUMNS;
    int row = (int)upgrade / SHOP_COLUMNS;
    sfFloatRect rect = {CARDS_LEFT + (float)column * (CARD_W + CARD_GAP_X),
                        CARDS_TOP + (float)row * (CARD_H + CARD_GAP_Y), CARD_W,
                        CARD_H};

    return rect;
}

sfFloatRect shop_next_button_rect(void)
{
    sfFloatRect rect = {SCREEN_W * 0.5f - 210.0f, 578.0f, 420.0f, 64.0f};

    return rect;
}

sfFloatRect shop_tab_rect(shop_page_t page)
{
    sfFloatRect rect = {CARDS_LEFT + (float)page * (TAB_W + TAB_GAP), TAB_TOP,
                        TAB_W, TAB_H};

    return rect;
}

/* Why `upgrade` cannot be bought right now, or NULL when it can. */
static const char *blocked_reason(const game_t *game, upgrade_t upgrade)
{
    const player_t *player = &game->player;

    if (upgrade == UPGRADE_REPLANT && field_is_full(&game->field)) {
        return "PATCH FULL";
    }
    if (player->upgrades[upgrade] >= UPGRADE_INFOS[upgrade].max_level) {
        return "MAXED OUT";
    }
    if (player->scrap < shop_cost(player, upgrade)) {
        return "TOO DEAR";
    }
    return NULL;
}

static void buy(game_t *game, upgrade_t upgrade)
{
    player_t *player = &game->player;
    sfFloatRect card = shop_card_rect(upgrade);

    if (blocked_reason(game, upgrade) != NULL) {
        game_play_sound(game, SFX_DENY, 1.0f);
        return;
    }
    player->scrap -= shop_cost(player, upgrade);
    player->upgrades[upgrade]++;
    if (upgrade == UPGRADE_REPLANT) {
        field_replant(&game->field);
    }
    if (upgrade == UPGRADE_CLIP) {
        player->ammo = player_clip_size(player);
    }
    game_play_sound(game, SFX_BUY, 1.0f);
    fx_popup(&game->fx, vec2(card.left + card.width * 0.5f, card.top),
             "UPGRADED!", 3.0f, AVAILABLE);
}

void shop_grant_random(game_t *game)
{
    player_t *player = &game->player;
    int start = rng_int(&game->rng, 0, UPGRADE_COUNT - 1);
    char text[LABEL_BUFFER];

    for (int i = 0; i < UPGRADE_COUNT; i++) {
        upgrade_t upgrade = (upgrade_t)((start + i) % UPGRADE_COUNT);

        if (UPGRADE_INFOS[upgrade].needs_shop ||
            player->upgrades[upgrade] >= UPGRADE_INFOS[upgrade].max_level) {
            continue;
        }
        player->upgrades[upgrade]++;
        if (upgrade == UPGRADE_CLIP) {
            player->ammo = player_clip_size(player);
        }
        snprintf(text, sizeof(text), "FREE: %s", UPGRADE_INFOS[upgrade].name);
        fx_callout(&game->fx, text, AVAILABLE);
        game_play_sound(game, SFX_BUY, 1.0f);
        return;
    }
}

int shop_hovered(const game_t *game)
{
    int armory = armory_hovered(game);

    for (int i = 0; i < SHOP_PAGE_COUNT; i++) {
        if (ui_contains(shop_tab_rect((shop_page_t)i), game->mouse)) {
            return WIDGET_TAB + i;
        }
    }
    if (ui_contains(shop_next_button_rect(), game->mouse)) {
        return WIDGET_NEXT;
    }
    if (game->shop_page == SHOP_PAGE_ARMORY) {
        return (armory == UI_NO_WIDGET) ? UI_NO_WIDGET : WIDGET_ARMORY + armory;
    }
    for (int i = 0; i < UPGRADE_COUNT; i++) {
        if (ui_contains(shop_card_rect((upgrade_t)i), game->mouse)) {
            return i;
        }
    }
    return UI_NO_WIDGET;
}

void shop_click(game_t *game)
{
    int widget = shop_hovered(game);

    if (widget == WIDGET_NEXT) {
        game_next_wave(game);
    } else if (widget >= WIDGET_ARMORY) {
        armory_click(game);
    } else if (widget >= WIDGET_TAB) {
        game->shop_page = widget - WIDGET_TAB;
        game_play_sound(game, SFX_TICK, 1.0f);
    } else if (widget != UI_NO_WIDGET) {
        buy(game, (upgrade_t)widget);
    }
}

/* Draws the level pips right-aligned on the description line. */
static void draw_pips(draw_t *draw, sfFloatRect card, int level, int max_level)
{
    float right = card.left + card.width - CARD_PADDING;

    if (max_level > PIP_MAX_SHOWN) {
        return;
    }
    for (int i = 0; i < max_level; i++) {
        float offset = (float)(max_level - i) * (PIP_SIZE + PIP_GAP) - PIP_GAP;
        sfFloatRect pip = {right - offset, card.top + 39.0f, PIP_SIZE,
                           PIP_SIZE};

        draw_rect(draw, pip, (i < level) ? TITLE_COLOR : PIP_EMPTY);
    }
}

static void draw_card(const game_t *game, draw_t *draw, upgrade_t upgrade)
{
    const upgrade_info_t *info = &UPGRADE_INFOS[upgrade];
    const char *reason = blocked_reason(game, upgrade);
    sfFloatRect card = shop_card_rect(upgrade);
    bool hovered = ui_contains(card, game->mouse);
    bool priced =
        (reason == NULL || game->player.upgrades[upgrade] < info->max_level);
    sfColor accent = (reason == NULL) ? AVAILABLE : UNAVAILABLE;
    sfVector2f origin = vec2(card.left + CARD_PADDING, card.top + CARD_PADDING);
    float right = card.left + card.width - CARD_PADDING;
    char label[LABEL_BUFFER];

    snprintf(label, sizeof(label), "%d SCRAP",
             shop_cost(&game->player, upgrade));
    if (upgrade == UPGRADE_REPLANT && field_is_full(&game->field)) {
        priced = false;
    }
    ui_panel(draw, card, accent, hovered ? CARD_HOVER : CARD_FILL);
    text_draw(draw, info->name, origin, text_style(2.5f, sfWhite, TEXT_LEFT));
    text_draw(draw, priced ? label : reason, vec2(right, origin.y + 2.0f),
              text_style(2.0f, accent, TEXT_RIGHT));
    text_draw(draw, info->description, vec2(origin.x, origin.y + 27.0f),
              text_style(2.0f, DESCRIPTION, TEXT_LEFT));
    draw_pips(draw, card, game->player.upgrades[upgrade], info->max_level);
}

/* Page tabs and the player's wallet, between the title and the cards. */
static void draw_header(const game_t *game, draw_t *draw)
{
    static const char *const names[SHOP_PAGE_COUNT] = {"UPGRADES", "ARMORY"};
    float right =
        CARDS_LEFT + SHOP_COLUMNS * (CARD_W + CARD_GAP_X) - CARD_GAP_X;
    char label[LABEL_BUFFER];

    text_draw(draw, "FARM SUPPLY", vec2(SCREEN_W * 0.5f, 44.0f),
              text_style(7.0f, TITLE_COLOR, TEXT_CENTER));
    for (int i = 0; i < SHOP_PAGE_COUNT; i++) {
        sfFloatRect tab = shop_tab_rect((shop_page_t)i);

        ui_button(draw, tab, names[i],
                  i == game->shop_page || ui_contains(tab, game->mouse));
    }
    snprintf(label, sizeof(label), "%d SCRAP", game->player.scrap);
    text_draw(draw, label, vec2(right, TAB_TOP + 6.0f),
              text_style(3.0f, TITLE_COLOR, TEXT_RIGHT));
}

void shop_draw(const game_t *game, draw_t *draw)
{
    sfFloatRect screen = {0.0f, 0.0f, SCREEN_W, SCREEN_H};
    sfFloatRect button = shop_next_button_rect();
    bool hovered = ui_contains(button, game->mouse);
    char label[LABEL_BUFFER];

    draw_rect(draw, screen, OVERLAY);
    draw_header(game, draw);
    if (game->shop_page == SHOP_PAGE_ARMORY) {
        armory_draw(game, draw);
    } else {
        for (int i = 0; i < UPGRADE_COUNT; i++) {
            draw_card(game, draw, (upgrade_t)i);
        }
    }
    ui_panel(draw, button, TITLE_COLOR, hovered ? CARD_HOVER : CARD_FILL);
    snprintf(label, sizeof(label), "START WAVE %d", game->wave.number + 1);
    text_draw(draw, label, vec2(SCREEN_W * 0.5f, button.top + 18.0f),
              text_style(4.0f, sfWhite, TEXT_CENTER));
    text_draw(draw, "OR PRESS SPACE", vec2(SCREEN_W * 0.5f, 654.0f),
              text_style(2.0f, UNAVAILABLE, TEXT_CENTER));
}
