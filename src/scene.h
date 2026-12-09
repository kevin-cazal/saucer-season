/*
 * scene.h - Animated backdrops: three locations, each with its own weather,
 * under a day/night cycle driven by the wave number.
 */
#ifndef SS_SCENE_H
#define SS_SCENE_H

#include "draw.h"
#include "util.h"

#define SCENE_STARS  90
#define SCENE_CLOUDS 6
#define SCENE_FLAKES 120

typedef enum {
    THEME_FARM,  /* Green fields, windmill, fireflies. */
    THEME_MESA,  /* Desert buttes, cacti, dust wind. */
    THEME_FROST, /* Snowy pines, cabin, snowfall. */
    THEME_COUNT,
} theme_id_t;

typedef struct {
    sfVector2f position;
    float size;
    float phase;
} star_t;

typedef struct {
    sfVector2f position;
    float scale;
    float speed;
} cloud_t;

/* One weather particle: firefly, dust streak or snowflake. */
typedef struct {
    sfVector2f position;
    float size;
    float phase;
    float speed;
} flake_t;

typedef struct {
    star_t stars[SCENE_STARS];
    cloud_t clouds[SCENE_CLOUDS];
    flake_t flakes[SCENE_FLAKES];
    theme_id_t theme;
    float time;
    float daytime; /* Position in the sky cycle, eased toward the wave. */
} scene_t;

void scene_init(scene_t *scene, rng_t *rng);
void scene_set_theme(scene_t *scene, theme_id_t theme);
const char *scene_theme_name(theme_id_t theme);

/* Advances animations; `wave` selects the time of day to drift toward. */
void scene_update(scene_t *scene, float dt, int wave);

/* Draws everything behind the action. */
void scene_draw(const scene_t *scene, draw_t *draw);

/* Draws the weather, in front of the action. */
void scene_draw_weather(const scene_t *scene, draw_t *draw);

#endif /* SS_SCENE_H */
