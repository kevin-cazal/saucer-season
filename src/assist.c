/*
 * assist.c - Aiming help for controllers: the crosshair tracks saucers.
 */
#include "assist.h"

#include "game.h"

#include <math.h>

#define ASSIST_RADIUS 120.0f /* A saucer this close takes the crosshair. */
#define ASSIST_PULL   5.0f   /* Share of the gap closed per second. */
#define ASSIST_JUMP   80.0f  /* Larger moves are teleports: do not follow. */

void assist_reset(assist_t *assist)
{
    assist->slot = ASSIST_NO_TARGET;
    assist->last = vec2(0.0f, 0.0f);
}

/* Slot of the hostile saucer closest to `point`, if close enough. */
static int closest_slot(const game_t *game, sfVector2f point)
{
    int closest = ASSIST_NO_TARGET;
    float best = ASSIST_RADIUS;

    for (int i = 0; i < MAX_ENEMIES; i++) {
        const enemy_t *enemy = &game->enemies[i];
        float distance =
            hypotf(enemy->position.x - point.x, enemy->position.y - point.y);

        if (enemy_is_threat(enemy) && distance <= best) {
            best = distance;
            closest = i;
        }
    }
    return closest;
}

/* Carries the crosshair along with the enemy in `slot`, and closer. */
static void follow(game_t *game, int slot, float dt)
{
    pad_t *pad = &game->pad;
    assist_t *assist = &game->assist;
    sfVector2f target = game->enemies[slot].position;
    float pull = math_clamp(ASSIST_PULL * (1.0f - pad->push) * dt, 0.0f, 1.0f);

    if (slot == assist->slot &&
        hypotf(target.x - assist->last.x, target.y - assist->last.y) <
            ASSIST_JUMP) {
        pad->cursor.x += target.x - assist->last.x; /* Ride along with it. */
        pad->cursor.y += target.y - assist->last.y;
    }
    pad->cursor.x =
        math_clamp(math_lerp(pad->cursor.x, target.x, pull), 0.0f, SCREEN_W);
    pad->cursor.y =
        math_clamp(math_lerp(pad->cursor.y, target.y, pull), 0.0f, SCREEN_H);
    assist->slot = slot;
    assist->last = target;
    game->mouse = pad->cursor;
}

void assist_update(game_t *game, float dt)
{
    const pad_t *pad = &game->pad;
    int slot = ASSIST_NO_TARGET;

    if (pad->aiming && game->save.settings.pad.assist &&
        game->state == STATE_PLAYING && !game->paused) {
        slot = closest_slot(game, pad->cursor);
    }
    if (slot == ASSIST_NO_TARGET) {
        game->assist.slot = ASSIST_NO_TARGET;
    } else {
        follow(game, slot, dt);
    }
}
