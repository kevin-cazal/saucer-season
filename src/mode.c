/*
 * mode.c - Game modes and their rules.
 */
#include "mode.h"

static const mode_info_t MODE_INFOS[MODE_COUNT] = {
    [MODE_CLASSIC] = {"CLASSIC", "FIVE PUMPKINS, ENDLESS WAVES, UPGRADE SHOP",
                      5, true, 0.0f, 1},
    [MODE_RUSH] = {"RUSH", "90 SECONDS ON THE CLOCK - EVERY KILL BUYS TIME", 5,
                   false, 90.0f, 1},
    [MODE_LAST_STAND] = {"LAST STAND",
                         "ONE PUMPKIN, NO SECOND CHANCE, DOUBLE SCORE", 1, true,
                         0.0f, 2},
    [MODE_VERSUS] = {"VERSUS", "ONLINE DUEL - LAST PATCH STANDING WINS", 5,
                     false, 0.0f, 1},
};

const mode_info_t *mode_info(mode_id_t mode)
{
    return &MODE_INFOS[mode];
}
