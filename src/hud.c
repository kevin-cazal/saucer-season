/*
 * hud.c - In-run interface: score, combo, ammo, effects, banners, crosshair.
 */
#include "hud.h"

#include "boss.h"
#include "game.h"
#include "text.h"

#include <math.h>
#include <stdio.h>

#define HUD_MARGIN       24.0f
#define HUD_BUFFER       48
#define COMBO_BAR_W      150.0f
#define COMBO_STEPS      3
#define SCORE_SCALE      5.0f
#define SCORE_PULSE      1.5f /* Extra font pixels at the peak of a pulse. */
#define SPECIAL_BAR_W    150.0f
#define SHELL_W          10.0f
#define SHELL_H          26.0f
#define SHELL_SPACING    15.0f
#define EFFECT_BAR_W     190.0f
#define EFFECT_ROW_H     34.0f
#define BOSS_BAR_W       600.0f
#define BOSS_BAR_H       16.0f
#define THUNDER_BAR_W    260.0f
#define BANNER_FADE      0.4f
#define CROSSHAIR_RADIUS 16.0f
#define CROSSHAIR_KICK   12.0f
#define MARKER_REACH     20.0f
#define BLINK_RATE       8.0f
#define VIGNETTE_DEPTH   170.0f
#define LOW_TIME         10.0f
#define SECONDS_PER_MIN  60

#define RIVAL_Y 134.0f

static const sfColor PARTNER = {120, 220, 255, 255};

static const sfColor LABEL = {190, 200, 230, 255};
static const sfColor GOLD = {255, 210, 90, 255};
static const sfColor COMBO = {120, 255, 220, 255};
static const sfColor DANGER = {255, 80, 80, 255};
static const sfColor HOT = {255, 150, 60, 255};
static const sfColor THUNDER = {150, 210, 255, 255};
static const sfColor BAR_BACK = {20, 24, 44, 200};
static const sfColor SHELL_BRASS = {230, 180, 70, 255};
static const sfColor SHELL_RED = {220, 60, 50, 255};
static const sfColor SHELL_SPENT = {50, 54, 74, 200};

static bool is_timed(const game_t *game)
{
    return mode_info(game->mode)->time_limit > 0.0f;
}

static void draw_bar(draw_t *draw, sfFloatRect rect, float fill, sfColor color)
{
    sfFloatRect inner = {rect.left + 2.0f, rect.top + 2.0f,
                         (rect.width - 4.0f) * math_clamp(fill, 0.0f, 1.0f),
                         rect.height - 4.0f};

    draw_rect(draw, rect, BAR_BACK);
    draw_rect(draw, inner, color);
}

static void draw_score(const game_t *game, draw_t *draw)
{
    const player_t *player = &game->player;
    int multiplier = player_multiplier(player);
    float progress = (float)(player->combo % COMBO_STEPS) / (float)COMBO_STEPS;
    float scale = SCORE_SCALE + SCORE_PULSE * player->score_pulse;
    sfFloatRect bar = {HUD_MARGIN + 60.0f, 100.0f, COMBO_BAR_W, 12.0f};
    char text[HUD_BUFFER];

    text_draw(draw, "SCORE", vec2(HUD_MARGIN, 16.0f),
              text_style(2.0f, LABEL, TEXT_LEFT));
    snprintf(text, sizeof(text), "%d", (int)player->shown_score);
    text_draw(draw, text, vec2(HUD_MARGIN, 36.0f),
              text_style(scale, color_lerp(sfWhite, GOLD, player->score_pulse),
                         TEXT_LEFT));
    snprintf(text, sizeof(text), "X%d", multiplier);
    text_draw(draw, text, vec2(HUD_MARGIN, 90.0f),
              text_style(4.0f, (multiplier > 1) ? COMBO : LABEL, TEXT_LEFT));
    draw_bar(draw, bar, progress, COMBO);
}

static void draw_clock(const game_t *game, draw_t *draw)
{
    int seconds = (int)ceilf(math_clamp(game->time_left, 0.0f, 5999.0f));
    bool low = (game->time_left < LOW_TIME);
    bool visible = !low || sinf(game->time * BLINK_RATE * 1.5f) > -0.4f;
    char text[HUD_BUFFER];

    snprintf(text, sizeof(text), "%d:%02d", seconds / SECONDS_PER_MIN,
             seconds % SECONDS_PER_MIN);
    if (visible) {
        text_draw(
            draw, text, vec2(SCREEN_W * 0.5f, 42.0f),
            text_style(low ? 6.0f : 5.0f, low ? DANGER : sfWhite, TEXT_CENTER));
    }
}

/* Boss name under its health bar, with advice on how to hurt it. */
static void draw_boss_label(draw_t *draw, const enemy_t *boss, float top)
{
    const char *name = boss_info((boss_kind_t)boss->variant)->name;
    const char *hint = boss_hint(boss);
    char text[HUD_BUFFER];

    snprintf(text, sizeof(text), (hint[0] == '\0') ? "%s" : "%s - %s", name,
             hint);
    text_draw(draw, text, vec2(SCREEN_W * 0.5f, top),
              text_style(2.0f, DANGER, TEXT_CENTER));
}

static void draw_wave_info(const game_t *game, draw_t *draw)
{
    const enemy_t *boss = enemies_find_boss(game);
    float bar_top = is_timed(game) ? 96.0f : 52.0f;
    sfFloatRect bar = {(SCREEN_W - BOSS_BAR_W) * 0.5f, bar_top, BOSS_BAR_W,
                       BOSS_BAR_H};
    char text[HUD_BUFFER];

    snprintf(text, sizeof(text), "%s - WAVE %d", mode_info(game->mode)->name,
             game->wave.number);
    text_draw(draw, text, vec2(SCREEN_W * 0.5f, 16.0f),
              text_style(2.5f, sfWhite, TEXT_CENTER));
    if (is_timed(game)) {
        draw_clock(game, draw);
    }
    if (boss != NULL) {
        draw_bar(draw, bar, (float)boss->hp / (float)boss->max_hp, DANGER);
        draw_boss_label(draw, boss, bar_top + 22.0f);
    }
}

static void draw_wallet(const game_t *game, draw_t *draw)
{
    char text[HUD_BUFFER];

    snprintf(text, sizeof(text), "SCRAP %d", game->player.scrap);
    text_draw(draw, text, vec2(SCREEN_W - HUD_MARGIN, 16.0f),
              text_style(3.0f, GOLD, TEXT_RIGHT));
    if (game->mode < MODE_SOLO_COUNT) { /* Online modes keep no record. */
        snprintf(text, sizeof(text), "BEST %d",
                 game->save.high_scores[game->mode]);
        text_draw(draw, text, vec2(SCREEN_W - HUD_MARGIN, 46.0f),
                  text_style(2.0f, LABEL, TEXT_RIGHT));
    }
    if (audio_is_muted(game->audio)) {
        text_draw(draw, "MUTED", vec2(SCREEN_W - HUD_MARGIN, 68.0f),
                  text_style(2.0f, DANGER, TEXT_RIGHT));
    }
}

static void draw_shell(draw_t *draw, sfVector2f position, bool loaded)
{
    sfFloatRect body = {position.x, position.y + 8.0f, SHELL_W, SHELL_H - 8.0f};
    sfFloatRect cap = {position.x, position.y, SHELL_W, 8.0f};

    draw_rect(draw, body, loaded ? SHELL_RED : SHELL_SPENT);
    draw_rect(draw, cap, loaded ? SHELL_BRASS : SHELL_SPENT);
}

/* What the swap key brings next, and how many weapons wait in the stack. */
static void draw_swap_hint(const game_t *game, draw_t *draw, float y)
{
    const weapon_info_t *next = weapon_info(weapon_next(game));
    int waiting = game->arsenal.stacked;
    char text[HUD_BUFFER];

    if (waiting > 0) {
        snprintf(text, sizeof(text), "Q: %s (%d STACKED)", next->name, waiting);
    } else {
        snprintf(text, sizeof(text), "Q: %s", next->name);
    }
    text_draw(draw, text, vec2(SCREEN_W - HUD_MARGIN, y),
              text_style(2.0f, next->color, TEXT_RIGHT));
}

/* Magazine of the special weapon in hand: name, rounds, spare magazines. */
static void draw_special_ammo(const game_t *game, draw_t *draw)
{
    const arsenal_t *arsenal = &game->arsenal;
    const weapon_info_t *info = weapon_info(arsenal->held);
    float y = SCREEN_H - HUD_MARGIN - 14.0f;
    sfFloatRect bar = {SCREEN_W - HUD_MARGIN - SPECIAL_BAR_W, y, SPECIAL_BAR_W,
                       14.0f};
    char text[HUD_BUFFER];

    if (arsenal->reload_timer > 0.0f) {
        snprintf(text, sizeof(text), "%s  RELOADING...", info->name);
    } else if (arsenal->spare > 0) {
        snprintf(text, sizeof(text), "%s  %d  +%d MAG", info->name,
                 arsenal->ammo, arsenal->spare);
    } else {
        snprintf(text, sizeof(text), "%s  %d", info->name, arsenal->ammo);
    }
    draw_bar(draw, bar, (float)arsenal->ammo / (float)info->clip, info->color);
    text_draw(
        draw, text,
        vec2(SCREEN_W - HUD_MARGIN, y - 24.0f - game->player.recoil * 4.0f),
        text_style(2.5f, info->color, TEXT_RIGHT));
    draw_swap_hint(game, draw, y - 46.0f);
}

static void draw_ammo(const game_t *game, draw_t *draw)
{
    const player_t *player = &game->player;
    int clip = player_clip_size(player);
    bool endless = player_has_effect(player, PICKUP_AMMO);
    float y = SCREEN_H - HUD_MARGIN - SHELL_H;
    const char *status = NULL;

    if (weapon_is_selected(game)) {
        draw_special_ammo(game, draw);
        return;
    }
    for (int i = 0; i < clip; i++) {
        float x = SCREEN_W - HUD_MARGIN - SHELL_W - (float)i * SHELL_SPACING;
        bool newest = (i == player->ammo - 1);

        /* The next shell to fire jumps with the recoil. */
        draw_shell(draw, vec2(x, y - (newest ? player->recoil * 8.0f : 0.0f)),
                   endless || i < player->ammo);
    }
    if (endless) {
        status = "ENDLESS AMMO";
    } else if (player->reload_timer > 0.0f) {
        status = "RELOADING...";
    } else if (player->ammo * 3 <= clip) {
        status = "R: RELOAD";
    }
    if (status != NULL) {
        text_draw(draw, status, vec2(SCREEN_W - HUD_MARGIN, y - 24.0f),
                  text_style(2.0f, LABEL, TEXT_RIGHT));
    }
    if (game->arsenal.held != WEAPON_NONE) {
        draw_swap_hint(game, draw, y - 46.0f);
    }
}

static void draw_thunder(const game_t *game, draw_t *draw)
{
    float charge = game->player.thunder;
    bool ready = (charge >= 1.0f);
    float glow = ready ? 0.6f + 0.4f * sinf(game->time * BLINK_RATE) : 1.0f;
    sfFloatRect bar = {(SCREEN_W - THUNDER_BAR_W) * 0.5f,
                       SCREEN_H - HUD_MARGIN - 14.0f, THUNDER_BAR_W, 14.0f};

    draw_bar(draw, bar, charge, color_fade(ready ? sfWhite : THUNDER, glow));
    text_draw(draw, ready ? "SPACE: THUNDER!" : "THUNDER",
              vec2(SCREEN_W * 0.5f, bar.top - 20.0f),
              text_style(2.0f, ready ? sfWhite : THUNDER, TEXT_CENTER));
}

static void draw_effects(const game_t *game, draw_t *draw)
{
    float y = SCREEN_H - HUD_MARGIN - 12.0f;

    for (int i = 0; i < PICKUP_TYPE_COUNT; i++) {
        const pickup_info_t *info = pickup_info((pickup_type_t)i);
        float left = game->player.effects[i];
        sfFloatRect bar = {HUD_MARGIN, y, EFFECT_BAR_W, 12.0f};

        if (left <= 0.0f) {
            continue;
        }
        draw_bar(draw, bar, left / info->duration, info->color);
        text_draw(draw, info->name, vec2(HUD_MARGIN, y - 18.0f),
                  text_style(2.0f, info->color, TEXT_LEFT));
        y -= EFFECT_ROW_H;
    }
}

static void draw_intro_banner(const game_t *game, draw_t *draw)
{
    const wave_t *wave = &game->wave;
    float opacity = math_clamp(wave->intro_timer / BANNER_FADE, 0.0f, 1.0f);
    char text[HUD_BUFFER];

    if (wave->intro_timer <= 0.0f) {
        return;
    }
    snprintf(text, sizeof(text), wave->boss ? "BOSS WAVE %d" : "WAVE %d",
             wave->number);
    text_draw(draw, text, vec2(SCREEN_W * 0.5f, 250.0f),
              text_style(10.0f, color_fade(wave->boss ? DANGER : GOLD, opacity),
                         TEXT_CENTER));
    text_draw(draw, wave_tip(wave->number), vec2(SCREEN_W * 0.5f, 350.0f),
              text_style(3.0f, color_fade(sfWhite, opacity), TEXT_CENTER));
}

static void draw_cleared_banner(const game_t *game, draw_t *draw)
{
    const wave_t *wave = &game->wave;
    char text[HUD_BUFFER];

    snprintf(text, sizeof(text), "WAVE %d CLEARED!", wave->number);
    text_draw(draw, text, vec2(SCREEN_W * 0.5f, 220.0f),
              text_style(8.0f, GOLD, TEXT_CENTER));
    snprintf(text, sizeof(text), "ACCURACY %d%%",
             player_wave_accuracy(&game->player));
    text_draw(draw, text, vec2(SCREEN_W * 0.5f, 310.0f),
              text_style(3.0f, sfWhite, TEXT_CENTER));
    snprintf(text, sizeof(text), "WAVE BONUS +%d", wave->bonus_score);
    text_draw(draw, text, vec2(SCREEN_W * 0.5f, 346.0f),
              text_style(3.0f, COMBO, TEXT_CENTER));
    if (wave->sharpshooter) {
        text_draw(draw, "SHARPSHOOTER!", vec2(SCREEN_W * 0.5f, 386.0f),
                  text_style(4.0f, GOLD, TEXT_CENTER));
    }
}

/* How urgently the screen edges should glow red, 0..1. */
static float danger_level(const game_t *game)
{
    const mode_info_t *mode = mode_info(game->mode);
    float pulse = 0.6f + 0.4f * sinf(game->time * BLINK_RATE);

    if (game->state != STATE_PLAYING) {
        return 0.0f;
    }
    if (is_timed(game) && game->time_left < LOW_TIME) {
        return pulse;
    }
    if (mode->pumpkins > 1 && field_alive_count(&game->field) == 1) {
        return pulse * 0.8f;
    }
    return field_under_attack(&game->field) ? pulse * 0.45f : 0.0f;
}

/* Red glow fading from the four screen edges toward the center. */
static void draw_vignette(draw_t *draw, float level)
{
    sfColor edge = color_fade(DANGER, level * 0.5f);
    sfColor none = color_fade(DANGER, 0.0f);
    sfVector2f outer[4] = {vec2(0.0f, 0.0f), vec2(SCREEN_W, 0.0f),
                           vec2(SCREEN_W, SCREEN_H), vec2(0.0f, SCREEN_H)};
    sfVector2f inner[4] = {
        vec2(VIGNETTE_DEPTH, VIGNETTE_DEPTH),
        vec2(SCREEN_W - VIGNETTE_DEPTH, VIGNETTE_DEPTH),
        vec2(SCREEN_W - VIGNETTE_DEPTH, SCREEN_H - VIGNETTE_DEPTH),
        vec2(VIGNETTE_DEPTH, SCREEN_H - VIGNETTE_DEPTH)};

    if (level <= 0.0f) {
        return;
    }
    for (int side = 0; side < 4; side++) {
        int next = (side + 1) % 4;
        sfVector2f points[4] = {outer[side], outer[next], inner[next],
                                inner[side]};
        sfColor colors[4] = {edge, edge, none, none};

        draw_quad_colors(draw, points, colors);
    }
}

static void draw_attack_warning(const game_t *game, draw_t *draw)
{
    bool visible = sinf(game->time * BLINK_RATE) > 0.0f;

    if (field_under_attack(&game->field) && visible) {
        text_draw(draw, "PUMPKIN UNDER ATTACK!", vec2(SCREEN_W * 0.5f, 130.0f),
                  text_style(3.0f, DANGER, TEXT_CENTER));
    }
}

/* Versus: what the rival is up to, and the raiders they sent our way. */
static void draw_rival(const game_t *game, draw_t *draw)
{
    const rival_t *rival = &game->net.rival;
    char text[HUD_BUFFER];

    if (!net_is_versus(game)) {
        return;
    }
    snprintf(text, sizeof(text), "RIVAL: %d PTS - PUMPKINS %d - WAVE %d",
             rival->score, rival->pumpkins, rival->wave);
    text_draw(draw, text, vec2(HUD_MARGIN, RIVAL_Y),
              text_style(2.0f, PARTNER, TEXT_LEFT));
    if (game->net.incoming > 0) {
        snprintf(text, sizeof(text), "RAIDERS INCOMING: %d",
                 game->net.incoming);
        text_draw(draw, text, vec2(HUD_MARGIN, RIVAL_Y + 22.0f),
                  text_style(2.0f, HOT, TEXT_LEFT));
    }
}

void hud_draw(const game_t *game, draw_t *draw)
{
    draw_vignette(draw, danger_level(game));
    draw_score(game, draw);
    draw_wave_info(game, draw);
    draw_wallet(game, draw);
    draw_ammo(game, draw);
    draw_thunder(game, draw);
    draw_effects(game, draw);
    draw_rival(game, draw);
    if (game->state == STATE_PLAYING) {
        draw_intro_banner(game, draw);
        draw_attack_warning(game, draw);
    } else if (game->state == STATE_CLEARED) {
        draw_cleared_banner(game, draw);
    }
}

static bool is_on_target(const game_t *game)
{
    float margin = player_blast_radius(&game->player);

    if (game->state != STATE_PLAYING) {
        return false;
    }
    for (int i = 0; i < MAX_ENEMIES; i++) {
        const enemy_t *enemy = &game->enemies[i];

        if (enemy_is_threat(enemy) &&
            enemy_contains(enemy, game->mouse, margin)) {
            return true;
        }
    }
    return false;
}

/* Four diagonal ticks that burst outward when a shot connects. */
static void draw_hit_marker(draw_t *draw, sfVector2f center, float strength)
{
    float near = 8.0f + (1.0f - strength) * 8.0f;
    float far = near + MARKER_REACH * strength;

    if (strength <= 0.0f) {
        return;
    }
    for (int i = 0; i < 4; i++) {
        float angle = PI_F * 0.25f + PI_F * 0.5f * (float)i;
        sfVector2f direction = vec2(cosf(angle), sinf(angle));

        draw_line(
            draw,
            vec2(center.x + direction.x * near, center.y + direction.y * near),
            vec2(center.x + direction.x * far, center.y + direction.y * far),
            4.0f, color_fade(sfWhite, strength));
    }
}

/* Co-op: a simpler sight where the other player is aiming. */
static void draw_partner_sight(const game_t *game, draw_t *draw)
{
    sfVector2f center = game->partner.mouse;
    float radius = CROSSHAIR_RADIUS + game->partner.recoil * CROSSHAIR_KICK;

    if (!net_is_coop(game)) {
        return;
    }
    draw_arc(draw, center, vec2(radius, 3.0f), vec2(0.0f, TAU_F), PARTNER);
    draw_circle(draw, center, 3.0f, PARTNER);
    draw_hit_marker(draw, center, game->partner.hit_marker);
}

void hud_draw_crosshair(const game_t *game, draw_t *draw)
{
    const player_t *player = &game->player;
    sfVector2f center = game->mouse;
    float radius = CROSSHAIR_RADIUS + player->recoil * CROSSHAIR_KICK;
    float reload = player->reload_timer / player_reload_time(player);
    sfColor color = is_on_target(game) ? HOT : sfWhite;

    draw_partner_sight(game, draw);
    if (player->reload_timer > 0.0f) {
        color = LABEL;
    }
    draw_arc(draw, center, vec2(radius, 3.0f), vec2(0.0f, TAU_F), color);
    for (int i = 0; i < 4; i++) {
        float angle = PI_F * 0.5f * (float)i;
        sfVector2f direction = vec2(cosf(angle), sinf(angle));
        sfVector2f from = vec2(center.x + direction.x * (radius - 5.0f),
                               center.y + direction.y * (radius - 5.0f));
        sfVector2f to = vec2(center.x + direction.x * (radius + 9.0f),
                             center.y + direction.y * (radius + 9.0f));

        draw_line(draw, from, to, 3.0f, color);
    }
    draw_circle(draw, center, 2.5f, DANGER);
    draw_hit_marker(draw, center, player->hit_marker);
    if (game->state == STATE_PLAYING && player->reload_timer > 0.0f) {
        draw_arc(draw, center, vec2(radius + 14.0f, 4.0f),
                 vec2(-PI_F * 0.5f, TAU_F * (1.0f - reload)), GOLD);
    }
}
