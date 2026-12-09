/*
 * bot.c - Autoplay bot used by the `--autoplay` attract/soak-test mode.
 *
 * The bot wanders through every screen (modes, options, records, shop) so
 * that a long session exercises the whole game.
 */
#include "bot.h"

#include "armory.h"
#include "boss.h"
#include "controls.h"
#include "game.h"
#include "menu.h"
#include "options.h"
#include "ranks.h"
#include "shop.h"
#include "snapshot.h"

#include <math.h>

#define BOT_MIN_AIM_SPEED   500.0f
#define BOT_AIM_SPEED_RANGE 2600.0f
#define BOT_SLOW_CLICK      0.55f
#define BOT_CLICK_RANGE     0.4f
#define BOT_AIM_TOLERANCE   8.0f
#define BOT_SCREEN_DELAY    1.0f
#define BOT_MENU_DELAY      0.25f
#define BOT_SHOP_PURCHASES  8
#define BOT_TAB_CHOICES     6 /* Tabs are picked often, to visit the armory. */
#define BOT_SHOP_CHOICES    (UPGRADE_COUNT + BOT_TAB_CHOICES + WEAPON_COUNT)
#define BOT_OPTION_CLICKS   3
#define BOT_EDGE_MARGIN     20.0f
#define BOT_MAX_AIM_ERROR   140.0f /* Pixels, for a bot of skill 0. */
#define BOT_ABDUCTOR_BIAS   0.2f   /* Abductors look five times closer. */
#define BOT_THUNDER_THREATS 3
#define BOT_SWAP_CHANCE     0.04f /* Per shot. */

static bool is_on_screen(sfVector2f position)
{
    return position.x > BOT_EDGE_MARGIN &&
           position.x < SCREEN_W - BOT_EDGE_MARGIN &&
           position.y > BOT_EDGE_MARGIN;
}

static float distance_between(sfVector2f a, sfVector2f b)
{
    return hypotf(a.x - b.x, a.y - b.y);
}

/* Picks the closest shootable thing; returns false when the sky is empty. */
static bool find_target(const game_t *game, sfVector2f *target)
{
    float best = INFINITY;

    for (int i = 0; i < MAX_ENEMIES; i++) {
        const enemy_t *enemy = &game->enemies[i];
        float distance = distance_between(enemy->position, game->mouse);

        if (enemy->type == ENEMY_ABDUCTOR) {
            distance *= BOT_ABDUCTOR_BIAS;
        }
        if (enemy->type == ENEMY_BOSS &&
            (boss_deflects(enemy) || boss_is_hidden(enemy))) {
            continue;
        }
        if (enemy->active && is_on_screen(enemy->position) && distance < best) {
            best = distance;
            *target = enemy->position;
        }
    }
    for (int i = 0; i < MAX_PICKUPS; i++) {
        const pickup_t *pickup = &game->pickups[i];
        float distance = distance_between(pickup->position, game->mouse);

        if (pickup->active && distance < best) {
            best = distance;
            *target = pickup->position;
        }
    }
    return best < INFINITY;
}

static int count_threats(const game_t *game)
{
    int threats = 0;

    for (int i = 0; i < MAX_ENEMIES; i++) {
        if (enemy_is_threat(&game->enemies[i])) {
            threats++;
        }
    }
    return threats;
}

static void play(game_t *game, float dt)
{
    bot_t *bot = &game->bot;
    float step = (BOT_MIN_AIM_SPEED + BOT_AIM_SPEED_RANGE * bot->skill) * dt;
    sfVector2f target = game->mouse;

    if (game->player.thunder >= 1.0f &&
        count_threats(game) >= BOT_THUNDER_THREATS) {
        game_thunder(game);
    }
    if (!find_target(game, &target)) {
        return;
    }
    target = vec2(target.x + bot->error_x, target.y + bot->error_y);
    game->mouse.x = math_approach(game->mouse.x, target.x, step);
    game->mouse.y = math_approach(game->mouse.y, target.y, step);
    if (bot->cooldown <= 0.0f &&
        distance_between(game->mouse, target) < BOT_AIM_TOLERANCE) {
        float error = BOT_MAX_AIM_ERROR * (1.0f - bot->skill);

        if (rng_chance(&game->rng, BOT_SWAP_CHANCE)) {
            game_swap_weapon(game);
        }
        game_primary_action(game);
        bot->cooldown = BOT_SLOW_CLICK - BOT_CLICK_RANGE * bot->skill;
        bot->error_x = rng_range(&game->rng, -error, error);
        bot->error_y = rng_range(&game->rng, -error, error);
    }
}

/* Clicks in the middle of `area`. */
static void click(game_t *game, sfFloatRect area)
{
    game->mouse =
        vec2(area.left + area.width * 0.5f, area.top + area.height * 0.5f);
    game_primary_action(game);
    game->bot.cooldown = BOT_MENU_DELAY;
}

/* Area of a random shop widget: upgrade card, tab, license or weapon. */
static sfFloatRect pick_shop_widget(game_t *game)
{
    int choice = rng_int(&game->rng, 0, BOT_SHOP_CHOICES - 1);

    if (choice < UPGRADE_COUNT) {
        return shop_card_rect((upgrade_t)choice);
    }
    choice -= UPGRADE_COUNT;
    if (choice < BOT_TAB_CHOICES) {
        return shop_tab_rect((shop_page_t)(choice % SHOP_PAGE_COUNT));
    }
    choice -= BOT_TAB_CHOICES;
    if (choice == 0) {
        return armory_license_rect();
    }
    return armory_weapon_rect((weapon_id_t)choice);
}

static void go_shopping(game_t *game)
{
    bot_t *bot = &game->bot;

    if (bot->clicks >= BOT_SHOP_PURCHASES) {
        bot->clicks = 0;
        click(game, shop_next_button_rect());
    } else {
        bot->clicks++;
        click(game, pick_shop_widget(game));
    }
}

/* Changes a few harmless settings (never fullscreen), then leaves. */
static void tweak_options(game_t *game)
{
    bot_t *bot = &game->bot;
    int choice = rng_int(&game->rng, OPTION_VOLUME, OPTION_CONTROLLER);

    if (bot->clicks >= BOT_OPTION_CLICKS) {
        bot->clicks = 0;
        click(game, options_row_rect(OPTION_BACK));
    } else {
        bot->clicks++;
        click(game, options_row_rect((option_t)choice));
    }
}

static void use_menus(game_t *game)
{
    int choice = rng_int(&game->rng, MENU_CLASSIC, MENU_OPTIONS);

    if (game->bot.cooldown > 0.0f || game->state_time < BOT_MENU_DELAY) {
        return;
    }
    switch (game->state) {
    case STATE_MENU:
        click(game, menu_button_rect((menu_button_t)choice));
        break;
    case STATE_OPTIONS:
        tweak_options(game);
        break;
    case STATE_CONTROLS:
        click(game, controls_row_rect(CONTROLS_BACK));
        break;
    case STATE_RANKS:
        ranks_leave(game); /* Had a look: back to the title. */
        break;
    case STATE_SHOP:
        go_shopping(game);
        break;
    default:
        if (game->state_time > BOT_SCREEN_DELAY) {
            game_primary_action(game);
        }
        break;
    }
}

void bot_update(game_t *game, float dt)
{
    bot_t *bot = &game->bot;

    bot->remaining -= dt;
    bot->cooldown -= dt;
    if (game->paused) {
        return;
    }
    if (game->state == STATE_PLAYING) {
        play(game, dt);
    } else if (game->state != STATE_ONLINE) {
        use_menus(game);
    }
}
