/*
 * assist.h - Aiming help for controllers: the crosshair tracks saucers.
 *
 * A stick is less precise than a mouse. While the stick owns the
 * crosshair, the closest saucer nearby carries the crosshair along with
 * it and gently draws it in; pushing the stick eases the pull.
 */
#ifndef SS_ASSIST_H
#define SS_ASSIST_H

#include <SFML/System.h>

typedef struct game game_t;

#define ASSIST_NO_TARGET (-1)

typedef struct {
    int slot;        /* Enemy being tracked, or ASSIST_NO_TARGET. */
    sfVector2f last; /* Where that enemy was at the previous frame. */
} assist_t;

void assist_reset(assist_t *assist);

/* Moves the controller's crosshair with the saucer it is close to. */
void assist_update(game_t *game, float dt);

#endif /* SS_ASSIST_H */
