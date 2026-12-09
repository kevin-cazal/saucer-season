/*
 * bot.h - Autoplay bot used by the `--autoplay` attract/soak-test mode.
 */
#ifndef SS_BOT_H
#define SS_BOT_H

#include <stdbool.h>

typedef struct game game_t;

typedef struct {
    bool enabled;
    float remaining; /* Simulated seconds before the game exits. */
    float skill;     /* 0 = hopeless, 1 = deadly. */
    float cooldown;  /* Seconds before the next click. */
    int first_wave;  /* Wave the bot's runs start on (soak-test bosses). */
    int clicks;      /* Clicks made on the current menu screen. */
    float error_x;   /* Aiming mistake applied to the current shot. */
    float error_y;
} bot_t;

/* Moves the crosshair and clicks on behalf of the player. */
void bot_update(game_t *game, float dt);

#endif /* SS_BOT_H */
