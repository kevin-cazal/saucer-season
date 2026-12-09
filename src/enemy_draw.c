/*
 * enemy_draw.c - Rendering of saucers, balloons and the mothership.
 */
#include "enemy.h"

#include "boss.h"
#include "game.h"

#include <math.h>

#define HULL_FLATNESS  0.36f
#define DOME_WIDTH     0.5f
#define DOME_HEIGHT    0.6f
#define LIGHT_COUNT    5
#define LIGHT_BLINK    6.0f
#define BEAM_TOP_WIDTH 14.0f
#define BEAM_LOW_WIDTH 46.0f
#define SHIELD_SCALE   1.45f
#define BOMB_MARK_Y    (GROUND_Y + 50.0f)
#define BOMB_BLINK     14.0f

static const sfColor LIGHT_ON = {255, 250, 180, 255};
static const sfColor LIGHT_OFF = {90, 80, 60, 255};
static const sfColor BEAM = {140, 255, 200, 90};
static const sfColor ARMOR = {50, 60, 55, 255};
static const sfColor BASKET = {130, 90, 50, 255};
static const sfColor STRING = {230, 230, 230, 200};
static const sfColor SHIELD = {120, 220, 255, 255};
static const sfColor FROST = {190, 235, 255, 255};
static const sfColor BOMB_MARK = {255, 60, 50, 255};

/* Lightens a color toward white while the enemy flashes from a hit. */
static sfColor flashed(sfColor color, float hit_flash)
{
    return color_lerp(color, sfWhite, hit_flash);
}

static sfColor darker(sfColor color)
{
    return color_lerp(color, sfBlack, 0.35f);
}

static void draw_lights(draw_t *draw, const enemy_t *enemy, float radius,
                        int count)
{
    int lit = (int)(enemy->age * LIGHT_BLINK);
    float opacity = enemy_opacity(enemy);

    for (int i = 0; i < count; i++) {
        float spread = ((float)i / (float)(count - 1)) * 2.0f - 1.0f;
        float drop = sqrtf(1.0f - spread * spread * 0.64f);
        sfVector2f position =
            vec2(enemy->position.x + spread * radius * 0.8f,
                 enemy->position.y + drop * radius * HULL_FLATNESS * 0.55f);
        bool on = ((lit + i) % 3 == 0);

        draw_circle(draw, position, radius * 0.065f + 1.0f,
                    color_fade(on ? LIGHT_ON : LIGHT_OFF, opacity));
    }
}

/* Generic flying saucer: glow, glass dome, two-tone hull and lights. */
static void draw_saucer(draw_t *draw, const enemy_t *enemy, float radius)
{
    const enemy_info_t *info = enemy_info(enemy->type);
    float opacity = enemy_opacity(enemy);
    sfColor hull = color_fade(flashed(info->hull, enemy->hit_flash), opacity);
    sfColor dome = color_fade(flashed(info->dome, enemy->hit_flash), opacity);
    sfVector2f center = enemy->position;
    sfVector2f hull_radii = vec2(radius, radius * HULL_FLATNESS);
    sfVector2f dome_center = vec2(center.x, center.y - radius * 0.1f);
    sfVector2f shine =
        vec2(center.x - radius * 0.18f, center.y - radius * 0.4f);

    draw_glow(draw, vec2(center.x, center.y + radius * 0.3f), radius * 1.2f,
              color_fade(dome, 0.3f));
    draw_sector(draw, dome_center,
                vec2(radius * DOME_WIDTH, radius * DOME_HEIGHT),
                vec2(PI_F, PI_F), dome);
    draw_ellipse(draw, shine, vec2(radius * 0.12f, radius * 0.08f),
                 color_fade(sfWhite, 0.7f * opacity));
    draw_ellipse(draw, vec2(center.x, center.y + radius * 0.1f), hull_radii,
                 color_fade(darker(hull), opacity));
    draw_ellipse(draw, center, hull_radii, hull);
    draw_lights(draw, enemy, radius, LIGHT_COUNT);
}

static void draw_shield(draw_t *draw, const enemy_t *enemy)
{
    float radius = enemy_info(ENEMY_SHIELDED)->radius * SHIELD_SCALE;
    float pulse = 0.7f + 0.3f * sinf(enemy->age * 6.0f);
    sfVector2f radii = vec2(radius, radius * 0.8f);

    if (!enemy_is_shielded(enemy)) {
        return;
    }
    draw_ellipse(draw, enemy->position, radii, color_fade(SHIELD, 0.22f));
    draw_arc(draw, enemy->position, vec2(radius * 0.9f, 3.0f),
             vec2(enemy->age * 2.0f, PI_F * 1.5f), color_fade(SHIELD, pulse));
}

static void draw_bomb_bay(draw_t *draw, const enemy_t *enemy)
{
    float radius = enemy_info(ENEMY_BOMBER)->radius;
    sfFloatRect bay = {enemy->position.x - radius * 0.3f,
                       enemy->position.y + radius * 0.2f, radius * 0.6f,
                       radius * 0.3f};

    draw_rect(draw, bay, flashed(ARMOR, enemy->hit_flash));
}

/* Falling bomb with fins, plus a blinking mark where it will land. */
static void draw_bomb(draw_t *draw, const enemy_t *bomb)
{
    const enemy_info_t *info = enemy_info(ENEMY_BOMB);
    sfVector2f center = bomb->position;
    bool blink = sinf(bomb->age * BOMB_BLINK) > 0.0f;
    sfVector2f fins[3] = {vec2(center.x, center.y - info->radius * 0.6f),
                          vec2(center.x + info->radius, center.y - 26.0f),
                          vec2(center.x - info->radius, center.y - 26.0f)};
    sfVector2f mark = vec2(center.x, BOMB_MARK_Y);

    draw_ellipse(draw, mark, vec2(48.0f, 12.0f),
                 color_fade(BOMB_MARK, blink ? 0.6f : 0.25f));
    draw_triangle(draw, fins, darker(info->hull));
    draw_ellipse(draw, center, vec2(info->radius, info->radius * 1.3f),
                 info->hull);
    draw_circle(draw, vec2(center.x, center.y + 4.0f), 4.0f,
                blink ? info->dome : darker(info->dome));
}

static void draw_tank_armor(draw_t *draw, const enemy_t *enemy)
{
    float radius = enemy_info(ENEMY_TANK)->radius;

    for (int i = 0; i < enemy->hp; i++) {
        float x = enemy->position.x + ((float)i - 1.0f) * radius * 0.5f;
        sfFloatRect plate = {x - radius * 0.2f,
                             enemy->position.y - radius * 0.16f, radius * 0.4f,
                             radius * 0.2f};

        draw_rect(draw, plate, flashed(ARMOR, enemy->hit_flash));
    }
}

static void draw_darter_fins(draw_t *draw, const enemy_t *enemy)
{
    float radius = enemy_info(ENEMY_DARTER)->radius;
    float back = (enemy->velocity.x > 0.0f) ? -1.0f : 1.0f;
    sfVector2f center = enemy->position;
    sfVector2f fin[3] = {
        vec2(center.x + back * radius * 0.7f, center.y - radius * 0.1f),
        vec2(center.x + back * radius * 1.7f, center.y - radius * 0.5f),
        vec2(center.x + back * radius * 1.1f, center.y + radius * 0.15f)};

    draw_triangle(draw, fin, enemy_info(ENEMY_DARTER)->dome);
}

static void draw_gold_sparkle(draw_t *draw, const enemy_t *enemy)
{
    float angle = enemy->age * 4.0f;
    float reach = enemy_info(ENEMY_GOLD)->radius * 1.6f;
    sfVector2f center = enemy->position;

    for (int i = 0; i < 2; i++) {
        sfVector2f arm = vec2(cosf(angle + PI_F * 0.5f * (float)i) * reach,
                              sinf(angle + PI_F * 0.5f * (float)i) * reach);

        draw_line(draw, vec2(center.x - arm.x, center.y - arm.y),
                  vec2(center.x + arm.x, center.y + arm.y), 2.0f,
                  color_fade(sfWhite, 0.6f));
    }
}

static void draw_abductor_beam(draw_t *draw, const game_t *game,
                               const enemy_t *enemy)
{
    sfVector2f top = vec2(enemy->position.x, enemy->position.y + 8.0f);
    float low_y = target_home(game, enemy->pumpkin).y + 14.0f;
    float flicker = 0.75f + 0.25f * sinf(enemy->age * 30.0f);
    sfVector2f beam[4] = {vec2(top.x - BEAM_TOP_WIDTH, top.y),
                          vec2(top.x + BEAM_TOP_WIDTH, top.y),
                          vec2(top.x + BEAM_LOW_WIDTH, low_y),
                          vec2(top.x - BEAM_LOW_WIDTH, low_y)};

    if (enemy->state == ABDUCT_BEAM) {
        draw_quad(draw, beam, color_fade(BEAM, flicker));
    }
}

static void draw_balloon(draw_t *draw, const enemy_t *enemy)
{
    const enemy_info_t *info = enemy_info(ENEMY_BALLOON);
    sfVector2f center =
        vec2(enemy->position.x, enemy->position.y - info->radius * 0.3f);
    sfVector2f basket = vec2(center.x, center.y + info->radius * 1.5f);
    sfFloatRect box = {basket.x - 11.0f, basket.y, 22.0f, 16.0f};
    sfFloatRect band = {center.x - info->radius * 0.94f, center.y - 5.0f,
                        info->radius * 1.88f, 10.0f};
    sfVector2f radii = vec2(info->radius, info->radius * 1.1f);

    draw_line(draw, vec2(center.x - 16.0f, center.y + 22.0f),
              vec2(box.left, box.top), 2.0f, STRING);
    draw_line(draw, vec2(center.x + 16.0f, center.y + 22.0f),
              vec2(box.left + box.width, box.top), 2.0f, STRING);
    draw_ellipse(draw, center, radii, info->hull);
    draw_rect(draw, band, info->dome);
    draw_ellipse(draw, vec2(center.x - 9.0f, center.y - 14.0f),
                 vec2(6.0f, 9.0f), color_fade(sfWhite, 0.5f));
    draw_rect(draw, box, BASKET);
}

static void draw_enemy(const game_t *game, draw_t *draw, const enemy_t *enemy)
{
    float radius = enemy_info(enemy->type)->radius;

    switch (enemy->type) {
    case ENEMY_BALLOON:
        draw_balloon(draw, enemy);
        return;
    case ENEMY_BOSS:
    case ENEMY_GENERATOR:
    case ENEMY_DECOY:
        boss_draw(game, draw, enemy);
        return;
    case ENEMY_BOMB:
        draw_bomb(draw, enemy);
        return;
    case ENEMY_ABDUCTOR:
        draw_abductor_beam(draw, game, enemy);
        break;
    case ENEMY_DARTER:
        draw_darter_fins(draw, enemy);
        break;
    case ENEMY_GOLD:
        draw_gold_sparkle(draw, enemy);
        break;
    default:
        break;
    }
    draw_saucer(draw, enemy, radius);
    if (enemy->type == ENEMY_TANK) {
        draw_tank_armor(draw, enemy);
    } else if (enemy->type == ENEMY_BOMBER) {
        draw_bomb_bay(draw, enemy);
    } else if (enemy->type == ENEMY_SHIELDED) {
        draw_shield(draw, enemy);
    }
}

/* Ice shell around an enemy frozen by the Cryo Cannon. */
static void draw_frost(draw_t *draw, const enemy_t *enemy)
{
    const enemy_info_t *info = enemy_info(enemy->type);
    float melt = math_clamp(enemy->frozen, 0.0f, 1.0f);
    sfVector2f radii =
        vec2(info->radius * 1.15f, info->radius * info->aspect * 1.3f + 6.0f);

    draw_ellipse(draw, enemy->position, radii, color_fade(FROST, 0.45f * melt));
    draw_ellipse(draw,
                 vec2(enemy->position.x - radii.x * 0.3f,
                      enemy->position.y - radii.y * 0.35f),
                 vec2(radii.x * 0.3f, radii.y * 0.2f),
                 color_fade(sfWhite, 0.6f * melt));
}

void enemies_draw(const game_t *game, draw_t *draw)
{
    for (int i = 0; i < MAX_ENEMIES; i++) {
        const enemy_t *enemy = &game->enemies[i];

        if (!enemy->active) {
            continue;
        }
        draw_enemy(game, draw, enemy);
        if (enemy->frozen > 0.0f) {
            draw_frost(draw, enemy);
        }
    }
}
