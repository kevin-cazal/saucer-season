/*
 * util.h - Random numbers, scalar math, vector and color helpers.
 */
#ifndef SS_UTIL_H
#define SS_UTIL_H

#include <SFML/Graphics.h>
#include <stdbool.h>
#include <stdint.h>

/* Small deterministic generator (xorshift32); one instance per owner. */
typedef struct {
    uint32_t state;
} rng_t;

void rng_seed(rng_t *rng, uint32_t seed);

/* Uniform float in [lo, hi). */
float rng_range(rng_t *rng, float lo, float hi);

/* Uniform integer in [lo, hi], both bounds included. */
int rng_int(rng_t *rng, int lo, int hi);

/* True with the given probability (0 = never, 1 = always). */
bool rng_chance(rng_t *rng, float probability);

float math_clamp(float value, float lo, float hi);
float math_lerp(float from, float to, float t);

/* Moves `current` toward `target` by at most `max_step`, never overshooting. */
float math_approach(float current, float target, float max_step);

sfVector2f vec2(float x, float y);
sfVector2f vec2_add(sfVector2f a, sfVector2f b);

sfColor color_lerp(sfColor from, sfColor to, float t);

/* Tints `color` by `light`, channel by channel (white leaves it as is). */
sfColor color_multiply(sfColor color, sfColor light);

/* Returns `color` with its alpha multiplied by `opacity` (0..1). */
sfColor color_fade(sfColor color, float opacity);

#endif /* SS_UTIL_H */
