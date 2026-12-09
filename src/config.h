/*
 * config.h - Global constants shared by every module.
 */
#ifndef SS_CONFIG_H
#define SS_CONFIG_H

#define GAME_TITLE "Saucer Season"

/* Logical resolution: the world is always simulated in this space. */
#define SCREEN_W 1280.0f
#define SCREEN_H 720.0f

/* Height of the horizon line where the pumpkin patch starts. */
#define GROUND_Y 600.0f

/* Fixed pool sizes: the game never allocates after start-up. */
#define MAX_ENEMIES  64
#define MAX_PICKUPS  8
#define MAX_PUMPKINS 5

#define PI_F  3.14159265f
#define TAU_F 6.28318531f

#endif /* SS_CONFIG_H */
