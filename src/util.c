/*
 * util.c - Random numbers, scalar math, vector and color helpers.
 */
#include "util.h"

#define RNG_DEFAULT_SEED 0x9E3779B9u
#define RNG_RESOLUTION   16777216.0f /* 2^24: floats are exact up to there. */

static uint32_t rng_next(rng_t *rng)
{
    uint32_t x = rng->state;

    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng->state = x;
    return x;
}

void rng_seed(rng_t *rng, uint32_t seed)
{
    rng->state = (seed != 0) ? seed : RNG_DEFAULT_SEED;
}

float rng_range(rng_t *rng, float lo, float hi)
{
    float unit = (float)(rng_next(rng) >> 8) / RNG_RESOLUTION;

    return lo + (hi - lo) * unit;
}

int rng_int(rng_t *rng, int lo, int hi)
{
    uint32_t span = (uint32_t)(hi - lo + 1);

    return lo + (int)(rng_next(rng) % span);
}

bool rng_chance(rng_t *rng, float probability)
{
    return rng_range(rng, 0.0f, 1.0f) < probability;
}

float math_clamp(float value, float lo, float hi)
{
    if (value < lo) {
        return lo;
    }
    if (value > hi) {
        return hi;
    }
    return value;
}

float math_lerp(float from, float to, float t)
{
    return from + (to - from) * t;
}

float math_approach(float current, float target, float max_step)
{
    if (current < target) {
        return (current + max_step > target) ? target : current + max_step;
    }
    return (current - max_step < target) ? target : current - max_step;
}

sfVector2f vec2(float x, float y)
{
    sfVector2f result = {x, y};

    return result;
}

sfVector2f vec2_add(sfVector2f a, sfVector2f b)
{
    return vec2(a.x + b.x, a.y + b.y);
}

static sfUint8 lerp_channel(sfUint8 from, sfUint8 to, float t)
{
    return (sfUint8)math_lerp((float)from, (float)to, t);
}

sfColor color_lerp(sfColor from, sfColor to, float t)
{
    sfColor result;

    t = math_clamp(t, 0.0f, 1.0f);
    result.r = lerp_channel(from.r, to.r, t);
    result.g = lerp_channel(from.g, to.g, t);
    result.b = lerp_channel(from.b, to.b, t);
    result.a = lerp_channel(from.a, to.a, t);
    return result;
}

sfColor color_multiply(sfColor color, sfColor light)
{
    color.r = (sfUint8)((int)color.r * (int)light.r / 255);
    color.g = (sfUint8)((int)color.g * (int)light.g / 255);
    color.b = (sfUint8)((int)color.b * (int)light.b / 255);
    return color;
}

sfColor color_fade(sfColor color, float opacity)
{
    color.a = (sfUint8)((float)color.a * math_clamp(opacity, 0.0f, 1.0f));
    return color;
}
