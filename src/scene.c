/*
 * scene.c - Animated backdrops: three locations, each with its own weather,
 * under a day/night cycle driven by the wave number.
 */
#include "scene.h"

#include "config.h"

#include <math.h>

#define SKY_COUNT       4
#define WAVES_PER_PHASE 2.0f
#define DAYTIME_SPEED   0.15f
#define STAR_MAX_Y      430.0f
#define CLOUD_MARGIN    220.0f
#define HILL_STEP       16.0f
#define FENCE_Y         (GROUND_Y - 34.0f)
#define FENCE_SPACING   64.0f
#define TUFT_SPACING    46.0f
#define WINDMILL_BLADES 4
#define WINDMILL_SPEED  0.9f
#define ORB_RADIUS      46.0f
#define FIREFLY_COUNT   22
#define FIREFLY_TOP     390.0f
#define FIREFLY_BAND    250.0f
#define DUST_SPEED      170.0f
#define SNOW_SPEED      75.0f
#define SNOW_SWAY       24.0f

typedef enum {
    WEATHER_FIREFLIES,
    WEATHER_DUST,
    WEATHER_SNOW,
} weather_t;

/* Sky colors at one time of day, shared by every location. */
typedef struct {
    sfColor top;
    sfColor bottom;
    sfColor orb;
    sfColor cloud;
    sfColor light; /* Tint applied to the land and its props. */
    float stars;
} sky_t;

typedef void (*props_fn)(draw_t *draw, float time, sfColor light);

/* A location: daylight land colors, landmark props and weather. */
typedef struct {
    const char *name;
    sfColor hill_far;
    sfColor hill_near;
    sfColor ground_top;
    sfColor ground_bottom;
    weather_t weather;
    props_fn draw_props;
} theme_t;

/* Dusk, night, dawn, day. */
static const sky_t SKIES[SKY_COUNT] = {
    {{44, 30, 92, 255},
     {250, 140, 90, 255},
     {255, 214, 150, 255},
     {226, 150, 140, 255},
     {215, 160, 185, 255},
     0.35f},
    {{6, 8, 30, 255},
     {34, 44, 100, 255},
     {235, 240, 255, 255},
     {44, 52, 104, 255},
     {80, 95, 150, 255},
     1.0f},
    {{50, 80, 150, 255},
     {255, 190, 150, 255},
     {255, 236, 190, 255},
     {240, 200, 190, 255},
     {235, 205, 205, 255},
     0.2f},
    {{60, 140, 225, 255},
     {185, 228, 255, 255},
     {255, 244, 170, 255},
     {245, 250, 255, 255},
     {255, 255, 255, 255},
     0.0f},
};

static const sfColor BARN_RED = {170, 50, 46, 255};
static const sfColor DARK_ROOF = {70, 48, 58, 255};
static const sfColor WINDOW_LIGHT = {255, 220, 120, 255};
static const sfColor WOOD = {150, 112, 74, 255};
static const sfColor WOOD_DARK = {100, 72, 50, 255};
static const sfColor BUTTE = {176, 96, 66, 255};
static const sfColor BUTTE_CAP = {206, 124, 84, 255};
static const sfColor CACTUS = {70, 130, 80, 255};
static const sfColor PINE = {44, 100, 84, 255};
static const sfColor SNOW = {245, 248, 255, 255};
static const sfColor FIREFLY = {220, 255, 120, 255};
static const sfColor DUST = {240, 210, 160, 255};

static void draw_windmill(draw_t *draw, sfVector2f base, float time,
                          sfColor light)
{
    sfVector2f hub = vec2(base.x, base.y - 120.0f);
    sfVector2f tower[4] = {
        vec2(base.x - 9.0f, hub.y), vec2(base.x + 9.0f, hub.y),
        vec2(base.x + 22.0f, base.y), vec2(base.x - 22.0f, base.y)};

    draw_quad(draw, tower, color_multiply(WOOD_DARK, light));
    for (int i = 0; i < WINDMILL_BLADES; i++) {
        float angle =
            time * WINDMILL_SPEED + TAU_F * (float)i / (float)WINDMILL_BLADES;
        sfVector2f tip =
            vec2(hub.x + cosf(angle) * 70.0f, hub.y + sinf(angle) * 70.0f);

        draw_line(draw, hub, tip, 9.0f, color_multiply(WOOD, light));
    }
    draw_circle(draw, hub, 7.0f, color_multiply(WOOD_DARK, light));
}

/* Small building with a lit window; used as barn and as cabin. */
static void draw_house(draw_t *draw, sfVector2f base, sfColor walls,
                       sfColor roof_color)
{
    sfFloatRect body = {base.x - 60.0f, base.y - 70.0f, 120.0f, 70.0f};
    sfFloatRect door = {base.x - 16.0f, base.y - 40.0f, 32.0f, 40.0f};
    sfFloatRect window = {base.x - 10.0f, base.y - 64.0f, 20.0f, 14.0f};
    sfVector2f roof[3] = {vec2(base.x - 72.0f, base.y - 70.0f),
                          vec2(base.x + 72.0f, base.y - 70.0f),
                          vec2(base.x, base.y - 118.0f)};

    draw_rect(draw, body, walls);
    draw_triangle(draw, roof, roof_color);
    draw_rect(draw, door, color_lerp(walls, sfBlack, 0.5f));
    draw_rect(draw, window, WINDOW_LIGHT);
}

static void draw_farm_props(draw_t *draw, float time, sfColor light)
{
    draw_windmill(draw, vec2(170.0f, 500.0f), time, light);
    draw_house(draw, vec2(1090.0f, 530.0f), color_multiply(BARN_RED, light),
               color_multiply(DARK_ROOF, light));
}

static void draw_butte(draw_t *draw, sfVector2f base, sfVector2f size,
                       sfColor light)
{
    sfVector2f rock[4] = {vec2(base.x - size.x * 0.36f, base.y - size.y),
                          vec2(base.x + size.x * 0.36f, base.y - size.y),
                          vec2(base.x + size.x * 0.5f, base.y),
                          vec2(base.x - size.x * 0.5f, base.y)};
    sfFloatRect cap = {base.x - size.x * 0.36f, base.y - size.y, size.x * 0.72f,
                       size.y * 0.16f};

    draw_quad(draw, rock, color_multiply(BUTTE, light));
    draw_rect(draw, cap, color_multiply(BUTTE_CAP, light));
}

static void draw_cactus(draw_t *draw, sfVector2f base, float height,
                        sfColor light)
{
    sfColor color = color_multiply(CACTUS, light);
    sfFloatRect trunk = {base.x - 7.0f, base.y - height, 14.0f, height};
    sfFloatRect left_arm = {base.x - 24.0f, base.y - height * 0.6f, 17.0f,
                            9.0f};
    sfFloatRect left_tip = {base.x - 24.0f, base.y - height * 0.85f, 9.0f,
                            height * 0.25f};
    sfFloatRect right_arm = {base.x + 7.0f, base.y - height * 0.45f, 17.0f,
                             9.0f};
    sfFloatRect right_tip = {base.x + 15.0f, base.y - height * 0.75f, 9.0f,
                             height * 0.3f};

    draw_rect(draw, trunk, color);
    draw_rect(draw, left_arm, color);
    draw_rect(draw, left_tip, color);
    draw_rect(draw, right_arm, color);
    draw_rect(draw, right_tip, color);
}

static void draw_mesa_props(draw_t *draw, float time, sfColor light)
{
    (void)time;
    draw_butte(draw, vec2(250.0f, 520.0f), vec2(260.0f, 170.0f), light);
    draw_butte(draw, vec2(960.0f, 530.0f), vec2(340.0f, 210.0f), light);
    draw_butte(draw, vec2(640.0f, 500.0f), vec2(150.0f, 90.0f), light);
    draw_cactus(draw, vec2(470.0f, 560.0f), 70.0f, light);
    draw_cactus(draw, vec2(1180.0f, 566.0f), 54.0f, light);
}

static void draw_pine(draw_t *draw, sfVector2f base, float height,
                      sfColor light)
{
    sfFloatRect trunk = {base.x - 5.0f, base.y - height * 0.2f, 10.0f,
                         height * 0.2f};

    draw_rect(draw, trunk, color_multiply(WOOD_DARK, light));
    for (int tier = 0; tier < 3; tier++) {
        float top = base.y - height + height * 0.22f * (float)tier;
        float width = height * (0.2f + 0.1f * (float)tier);
        sfVector2f needles[3] = {vec2(base.x, top),
                                 vec2(base.x + width, top + height * 0.36f),
                                 vec2(base.x - width, top + height * 0.36f)};
        sfVector2f snow[3] = {
            vec2(base.x, top),
            vec2(base.x + width * 0.4f, top + height * 0.13f),
            vec2(base.x - width * 0.4f, top + height * 0.13f)};

        draw_triangle(draw, needles, color_multiply(PINE, light));
        draw_triangle(draw, snow, color_multiply(SNOW, light));
    }
}

static void draw_frost_props(draw_t *draw, float time, sfColor light)
{
    static const float pines[][3] = {{90, 520, 120},   {210, 500, 150},
                                     {330, 530, 100},  {800, 506, 130},
                                     {1200, 524, 140}, {930, 520, 90}};
    sfVector2f cabin = vec2(1060.0f, 536.0f);
    float puff = fmodf(time * 0.4f, 1.0f);

    for (size_t i = 0; i < sizeof(pines) / sizeof(pines[0]); i++) {
        draw_pine(draw, vec2(pines[i][0], pines[i][1]), pines[i][2], light);
    }
    draw_house(draw, cabin, color_multiply(WOOD, light),
               color_multiply(SNOW, light));
    draw_circle(draw, vec2(cabin.x + 36.0f, cabin.y - 120.0f - puff * 50.0f),
                8.0f + puff * 10.0f, color_fade(SNOW, 0.5f * (1.0f - puff)));
}

static const theme_t THEMES[THEME_COUNT] = {
    [THEME_FARM] = {"PUMPKIN FARM",
                    {96, 150, 130, 255},
                    {58, 124, 84, 255},
                    {96, 168, 70, 255},
                    {44, 100, 44, 255},
                    WEATHER_FIREFLIES,
                    draw_farm_props},
    [THEME_MESA] = {"DUSTBOWL MESA",
                    {214, 140, 96, 255},
                    {186, 112, 72, 255},
                    {230, 186, 118, 255},
                    {176, 126, 76, 255},
                    WEATHER_DUST,
                    draw_mesa_props},
    [THEME_FROST] = {"FROSTPINE VALLEY",
                     {150, 176, 210, 255},
                     {200, 216, 236, 255},
                     {238, 244, 252, 255},
                     {168, 190, 220, 255},
                     WEATHER_SNOW,
                     draw_frost_props},
};

static sky_t current_sky(const scene_t *scene)
{
    float whole = floorf(scene->daytime);
    float t = scene->daytime - whole;
    const sky_t *a = &SKIES[(int)whole % SKY_COUNT];
    const sky_t *b = &SKIES[((int)whole + 1) % SKY_COUNT];
    sky_t sky;

    sky.top = color_lerp(a->top, b->top, t);
    sky.bottom = color_lerp(a->bottom, b->bottom, t);
    sky.orb = color_lerp(a->orb, b->orb, t);
    sky.cloud = color_lerp(a->cloud, b->cloud, t);
    sky.light = color_lerp(a->light, b->light, t);
    sky.stars = math_lerp(a->stars, b->stars, t);
    return sky;
}

void scene_init(scene_t *scene, rng_t *rng)
{
    scene->time = 0.0f;
    scene->daytime = 0.0f;
    scene->theme = THEME_FARM;
    for (int i = 0; i < SCENE_STARS; i++) {
        star_t *star = &scene->stars[i];

        star->position = vec2(rng_range(rng, 0.0f, SCREEN_W),
                              rng_range(rng, 0.0f, STAR_MAX_Y));
        star->size = rng_range(rng, 1.5f, 3.5f);
        star->phase = rng_range(rng, 0.0f, TAU_F);
    }
    for (int i = 0; i < SCENE_CLOUDS; i++) {
        cloud_t *cloud = &scene->clouds[i];

        cloud->position =
            vec2(rng_range(rng, 0.0f, SCREEN_W), rng_range(rng, 50.0f, 300.0f));
        cloud->scale = rng_range(rng, 0.7f, 1.5f);
        cloud->speed = rng_range(rng, 6.0f, 18.0f);
    }
    for (int i = 0; i < SCENE_FLAKES; i++) {
        flake_t *flake = &scene->flakes[i];

        flake->position = vec2(rng_range(rng, 0.0f, SCREEN_W),
                               rng_range(rng, 0.0f, SCREEN_H));
        flake->size = rng_range(rng, 2.0f, 5.0f);
        flake->phase = rng_range(rng, 0.0f, TAU_F);
        flake->speed = rng_range(rng, 0.5f, 1.0f);
    }
}

void scene_set_theme(scene_t *scene, theme_id_t theme)
{
    scene->theme = theme;
}

const char *scene_theme_name(theme_id_t theme)
{
    return THEMES[theme].name;
}

static void update_weather(scene_t *scene, float dt)
{
    weather_t weather = THEMES[scene->theme].weather;

    for (int i = 0; i < SCENE_FLAKES; i++) {
        flake_t *flake = &scene->flakes[i];
        float sway = sinf(scene->time + flake->phase);

        if (weather == WEATHER_DUST) {
            flake->position.x += DUST_SPEED * flake->speed * dt;
            flake->position.y += sway * 10.0f * dt;
        } else if (weather == WEATHER_SNOW) {
            flake->position.x += sway * SNOW_SWAY * dt;
            flake->position.y += SNOW_SPEED * flake->speed * dt;
        } else {
            flake->position.x +=
                cosf(scene->time * 0.7f + flake->phase) * 22.0f * dt;
            flake->position.y += sway * 30.0f * dt;
        }
        flake->position.x = fmodf(flake->position.x + SCREEN_W, SCREEN_W);
        flake->position.y = fmodf(flake->position.y + SCREEN_H, SCREEN_H);
    }
}

void scene_update(scene_t *scene, float dt, int wave)
{
    float target = (wave > 1) ? (float)(wave - 1) / WAVES_PER_PHASE : 0.0f;

    scene->time += dt;
    if (target < scene->daytime) {
        scene->daytime = target; /* A new run restarts at dusk. */
    }
    scene->daytime = math_approach(scene->daytime, target, DAYTIME_SPEED * dt);
    for (int i = 0; i < SCENE_CLOUDS; i++) {
        cloud_t *cloud = &scene->clouds[i];

        cloud->position.x += cloud->speed * dt;
        if (cloud->position.x > SCREEN_W + CLOUD_MARGIN) {
            cloud->position.x = -CLOUD_MARGIN;
        }
    }
    update_weather(scene, dt);
}

static void draw_sky(const scene_t *scene, draw_t *draw, const sky_t *sky)
{
    sfFloatRect screen = {0.0f, 0.0f, SCREEN_W, SCREEN_H};
    sfVector2f orb = vec2(1010.0f, 120.0f);

    draw_rect_gradient(draw, screen, sky->top, sky->bottom);
    for (int i = 0; i < SCENE_STARS; i++) {
        const star_t *star = &scene->stars[i];
        float twinkle = 0.6f + 0.4f * sinf(scene->time * 2.0f + star->phase);
        sfFloatRect rect = {star->position.x, star->position.y, star->size,
                            star->size};

        draw_rect(draw, rect, color_fade(sfWhite, twinkle * sky->stars));
    }
    draw_glow(draw, orb, ORB_RADIUS * 3.2f, color_fade(sky->orb, 0.35f));
    draw_circle(draw, orb, ORB_RADIUS, sky->orb);
}

static void draw_clouds(const scene_t *scene, draw_t *draw, sfColor color)
{
    for (int i = 0; i < SCENE_CLOUDS; i++) {
        const cloud_t *cloud = &scene->clouds[i];
        sfVector2f center = cloud->position;
        float s = cloud->scale;

        draw_ellipse(draw, center, vec2(80.0f * s, 22.0f * s), color);
        draw_ellipse(draw, vec2(center.x - 34.0f * s, center.y - 12.0f * s),
                     vec2(42.0f * s, 22.0f * s), color);
        draw_ellipse(draw, vec2(center.x + 28.0f * s, center.y - 16.0f * s),
                     vec2(50.0f * s, 28.0f * s), color);
    }
}

static float hill_height(const float shape[3], float x)
{
    return shape[0] + sinf(x * shape[2]) * shape[1] +
           sinf(x * shape[2] * 2.7f + 1.3f) * shape[1] * 0.3f;
}

/* Rolling hill silhouette; `shape` is {base height, amplitude, frequency}. */
static void draw_hill(draw_t *draw, const float shape[3], sfColor color)
{
    for (float x = 0.0f; x < SCREEN_W; x += HILL_STEP) {
        float next = x + HILL_STEP;
        sfVector2f points[4] = {vec2(x, hill_height(shape, x)),
                                vec2(next, hill_height(shape, next)),
                                vec2(next, SCREEN_H), vec2(x, SCREEN_H)};

        draw_quad(draw, points, color);
    }
}

static void draw_ground(draw_t *draw, const theme_t *theme, sfColor light)
{
    sfFloatRect ground = {0.0f, GROUND_Y - 30.0f, SCREEN_W,
                          SCREEN_H - GROUND_Y + 30.0f};
    sfFloatRect rail = {0.0f, FENCE_Y + 8.0f, SCREEN_W, 5.0f};
    sfColor top = color_multiply(theme->ground_top, light);

    draw_rect_gradient(draw, ground, top,
                       color_multiply(theme->ground_bottom, light));
    draw_rect(draw, rail, color_multiply(WOOD_DARK, light));
    rail.top += 14.0f;
    draw_rect(draw, rail, color_multiply(WOOD_DARK, light));
    for (float x = 20.0f; x < SCREEN_W; x += FENCE_SPACING) {
        sfFloatRect post = {x, FENCE_Y, 8.0f, 36.0f};

        draw_rect(draw, post, color_multiply(WOOD, light));
    }
    for (float x = 12.0f; x < SCREEN_W; x += TUFT_SPACING) {
        float y = GROUND_Y + 62.0f + sinf(x * 0.37f) * 26.0f;
        sfVector2f tuft[3] = {vec2(x - 7.0f, y), vec2(x + 7.0f, y),
                              vec2(x + sinf(x) * 4.0f, y - 16.0f)};

        draw_triangle(draw, tuft, top);
    }
}

void scene_draw(const scene_t *scene, draw_t *draw)
{
    static const float far_hill[3] = {470.0f, 42.0f, 0.0052f};
    static const float near_hill[3] = {540.0f, 24.0f, 0.0093f};
    const theme_t *theme = &THEMES[scene->theme];
    sky_t sky = current_sky(scene);

    draw_sky(scene, draw, &sky);
    draw_clouds(scene, draw, sky.cloud);
    draw_hill(draw, far_hill, color_multiply(theme->hill_far, sky.light));
    theme->draw_props(draw, scene->time, sky.light);
    draw_hill(draw, near_hill, color_multiply(theme->hill_near, sky.light));
    draw_ground(draw, theme, sky.light);
}

static void draw_flake(const scene_t *scene, draw_t *draw, const flake_t *flake,
                       float night)
{
    weather_t weather = THEMES[scene->theme].weather;
    sfVector2f position = flake->position;
    float blink = 0.5f + 0.5f * sinf(scene->time * 3.0f + flake->phase);
    sfFloatRect streak = {position.x, position.y, flake->size * 6.0f, 2.0f};
    sfFloatRect dot = {position.x, position.y, flake->size, flake->size};

    if (weather == WEATHER_DUST) {
        draw_rect(draw, streak, color_fade(DUST, 0.3f));
    } else if (weather == WEATHER_SNOW) {
        draw_rect(draw, dot, color_fade(SNOW, 0.85f));
    } else {
        position.y = FIREFLY_TOP + position.y / SCREEN_H * FIREFLY_BAND;
        draw_glow(draw, position, flake->size * 3.0f,
                  color_fade(FIREFLY, blink * (0.25f + 0.75f * night)));
    }
}

void scene_draw_weather(const scene_t *scene, draw_t *draw)
{
    weather_t weather = THEMES[scene->theme].weather;
    int count = (weather == WEATHER_FIREFLIES) ? FIREFLY_COUNT : SCENE_FLAKES;
    float night = current_sky(scene).stars;

    for (int i = 0; i < count; i++) {
        draw_flake(scene, draw, &scene->flakes[i], night);
    }
}
