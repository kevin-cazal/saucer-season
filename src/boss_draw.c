/*
 * boss_draw.c - Rendering of the bosses, their generators and decoys.
 */
#include "boss.h"

#include "game.h"

#include <math.h>

#define LIGHT_COUNT   11
#define LIGHT_BLINK   6.0f
#define HULL_FLATNESS 0.3f
#define BEAM_TOP      28.0f
#define BEAM_BOTTOM   52.0f
#define PLATE_COUNT   5

static const sfColor LIGHT_ON = {255, 250, 180, 255};
static const sfColor LIGHT_OFF = {90, 80, 60, 255};
static const sfColor RAGE = {255, 60, 50, 255};
static const sfColor ARMOR = {58, 62, 60, 255};

/* Colors and measurements shared by the parts of one boss drawing. */
typedef struct {
    sfVector2f center;
    float radius;
    float opacity;
    float age;
    sfColor hull;
    sfColor dome;
} look_t;

static sfColor shade(sfColor color, float opacity)
{
    return color_fade(color_lerp(color, sfBlack, 0.35f), opacity);
}

/* Works out how `enemy` (a boss or a decoy) looks this frame. */
static look_t make_look(const game_t *game, const enemy_t *enemy,
                        boss_kind_t kind)
{
    const boss_info_t *info = boss_info(kind);
    float rage = (enemy->state == BOSS_RAGE) ? 0.45f : 0.0f;
    float opacity = boss_opacity(game, enemy);
    sfColor hull = color_lerp(info->hull, RAGE, rage);
    look_t look = {
        enemy->position,
        enemy_info(ENEMY_BOSS)->radius,
        opacity,
        enemy->age,
        color_fade(color_lerp(hull, sfWhite, enemy->hit_flash), opacity),
        color_fade(color_lerp(info->dome, sfWhite, enemy->hit_flash), opacity),
    };

    return look;
}

/* Two-tone flying-saucer hull with a row of blinking lights. */
static void draw_hull(draw_t *draw, const look_t *look)
{
    sfVector2f center = look->center;
    sfVector2f radii = vec2(look->radius, look->radius * HULL_FLATNESS);
    int lit = (int)(look->age * LIGHT_BLINK);

    draw_ellipse(draw, vec2(center.x, center.y + 14.0f), radii,
                 shade(look->hull, look->opacity));
    draw_ellipse(draw, center, radii, look->hull);
    for (int i = 0; i < LIGHT_COUNT; i++) {
        float spread = ((float)i / (float)(LIGHT_COUNT - 1)) * 2.0f - 1.0f;
        float drop = sqrtf(1.0f - spread * spread * 0.64f);
        sfVector2f position = vec2(center.x + spread * look->radius * 0.8f,
                                   center.y + drop * look->radius * 0.17f);
        bool on = ((lit + i) % 3 == 0);

        draw_circle(draw, position, 8.0f,
                    color_fade(on ? LIGHT_ON : LIGHT_OFF, look->opacity));
    }
}

static void draw_dome(draw_t *draw, const look_t *look, float offset,
                      float size)
{
    draw_sector(draw, vec2(look->center.x + offset, look->center.y - 14.0f),
                vec2(size, size * 1.1f), vec2(PI_F, PI_F), look->dome);
}

static void draw_core_light(draw_t *draw, const look_t *look, float rate)
{
    float pulse = 0.6f + 0.4f * sinf(look->age * rate);

    draw_circle(draw, vec2(look->center.x, look->center.y + 34.0f), 16.0f,
                color_fade(LIGHT_ON, pulse * look->opacity));
}

static void draw_mothership(draw_t *draw, const enemy_t *boss,
                            const look_t *look)
{
    draw_glow(draw, vec2(look->center.x, look->center.y + 30.0f),
              look->radius * 1.3f, color_fade(look->dome, 0.35f));
    draw_dome(draw, look, -look->radius * 0.5f, 30.0f);
    draw_dome(draw, look, 0.0f, 46.0f);
    draw_dome(draw, look, look->radius * 0.5f, 30.0f);
    draw_hull(draw, look);
    draw_core_light(draw, look, (boss->state == BOSS_RAGE) ? 14.0f : 5.0f);
}

static void draw_warden(draw_t *draw, const enemy_t *boss, const look_t *look)
{
    sfVector2f center = look->center;
    float pulse = 0.7f + 0.3f * sinf(look->age * 6.0f);

    for (int side = -1; side <= 1; side += 2) {
        sfFloatRect pylon = {center.x + (float)side * 84.0f - 9.0f,
                             center.y - 54.0f, 18.0f, 60.0f};

        draw_rect(draw, pylon, shade(look->hull, 1.0f));
        draw_circle(draw, vec2(pylon.left + 9.0f, pylon.top), 11.0f,
                    look->dome);
    }
    draw_dome(draw, look, 0.0f, 60.0f);
    draw_hull(draw, look);
    if (!boss_deflects(boss) || boss->state == BOSS_ENTER) {
        return;
    }
    draw_ellipse(draw, center, vec2(look->radius * 1.3f, look->radius * 0.8f),
                 color_fade(look->dome, 0.2f));
    draw_arc(draw, center, vec2(look->radius * 1.15f, 4.0f),
             vec2(look->age * 2.0f, PI_F * 1.5f),
             color_fade(look->dome, pulse));
}

/* Sleek swept-wing saucer; decoys are drawn without the core light. */
static void draw_phantom(draw_t *draw, const look_t *look, bool real)
{
    sfVector2f center = look->center;

    for (int side = -1; side <= 1; side += 2) {
        float x = center.x + (float)side * look->radius * 0.6f;
        sfVector2f wing[3] = {
            vec2(x, center.y - 10.0f),
            vec2(x + (float)side * look->radius * 0.75f, center.y - 46.0f),
            vec2(x + (float)side * look->radius * 0.3f, center.y + 16.0f)};

        draw_triangle(draw, wing, look->dome);
    }
    draw_dome(draw, look, 0.0f, 40.0f);
    draw_hull(draw, look);
    if (real) {
        draw_core_light(draw, look, 9.0f);
    }
}

static void draw_harvester_beam(const game_t *game, draw_t *draw,
                                const enemy_t *boss, const look_t *look)
{
    sfVector2f home = target_home(game, boss->pumpkin);
    float top = look->center.y + 40.0f;
    float flicker = 0.3f + 0.1f * sinf(look->age * 20.0f);
    sfVector2f beam[4] = {vec2(look->center.x - BEAM_TOP, top),
                          vec2(look->center.x + BEAM_TOP, top),
                          vec2(home.x + BEAM_BOTTOM, GROUND_Y + 30.0f),
                          vec2(home.x - BEAM_BOTTOM, GROUND_Y + 30.0f)};

    draw_quad(draw, beam, color_fade(look->dome, flicker));
}

static void draw_harvester(const game_t *game, draw_t *draw,
                           const enemy_t *boss, const look_t *look)
{
    sfVector2f core = vec2(look->center.x, look->center.y + 30.0f);
    float pulse = 0.65f + 0.35f * sinf(look->age * 12.0f);

    if (boss->step == HARVESTER_BEAM) {
        draw_harvester_beam(game, draw, boss, look);
    }
    draw_dome(draw, look, 0.0f, 34.0f);
    draw_hull(draw, look);
    if (boss->step != HARVESTER_CRUISE) {
        draw_glow(draw, core, 70.0f, color_fade(look->dome, 0.5f));
        draw_circle(draw, core, 30.0f, shade(look->hull, 1.0f));
        draw_circle(draw, core, 22.0f, color_fade(look->dome, pulse));
        return;
    }
    for (int i = 0; i < PLATE_COUNT; i++) {
        float x = look->center.x + ((float)i - 2.0f) * 40.0f;
        sfFloatRect plate = {x - 17.0f, look->center.y - 9.0f, 34.0f, 20.0f};

        draw_rect(draw, plate, color_lerp(ARMOR, sfWhite, boss->hit_flash));
    }
    draw_ellipse(draw, core, vec2(34.0f, 14.0f), ARMOR);
}

/* Orbiting shield generator, wired to the Warden by an energy link. */
static void draw_generator(const game_t *game, draw_t *draw,
                           const enemy_t *generator)
{
    const enemy_info_t *info = enemy_info(ENEMY_GENERATOR);
    const enemy_t *boss = enemies_find_boss(game);
    float pulse = 0.6f + 0.4f * sinf(generator->age * 10.0f + generator->phase);
    sfColor dome = color_lerp(info->dome, sfWhite, generator->hit_flash);

    if (boss != NULL) {
        draw_line(draw, generator->position, boss->position, 3.0f,
                  color_fade(info->dome, 0.25f + 0.25f * pulse));
    }
    draw_glow(draw, generator->position, info->radius * 2.2f,
              color_fade(info->dome, 0.4f));
    draw_circle(draw, generator->position, info->radius,
                color_lerp(info->hull, sfWhite, generator->hit_flash));
    draw_circle(draw, generator->position, info->radius * 0.55f,
                color_fade(dome, pulse));
}

void boss_draw(const game_t *game, draw_t *draw, const enemy_t *enemy)
{
    look_t look = make_look(game, enemy, (boss_kind_t)enemy->variant);

    if (enemy->type == ENEMY_GENERATOR) {
        draw_generator(game, draw, enemy);
        return;
    }
    if (enemy->type == ENEMY_DECOY) {
        look = make_look(game, enemy, BOSS_PHANTOM);
        draw_phantom(draw, &look, false);
        return;
    }
    switch (enemy->variant) {
    case BOSS_WARDEN:
        draw_warden(draw, enemy, &look);
        break;
    case BOSS_PHANTOM:
        draw_phantom(draw, &look, true);
        break;
    case BOSS_HARVESTER:
        draw_harvester(game, draw, enemy, &look);
        break;
    default:
        draw_mothership(draw, enemy, &look);
        break;
    }
}
