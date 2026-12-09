/*
 * snapshot.h - Network image of a co-op game, sent by the host each frame.
 *
 * The guest does not simulate anything: it draws the host's world from
 * these snapshots and replays the effects and sounds recorded on the host.
 */
#ifndef SS_SNAPSHOT_H
#define SS_SNAPSHOT_H

#include "netbuf.h"

typedef struct game game_t;

/* Guest actions, as bits of input_t.actions. */
#define INPUT_FIRE    0x01u
#define INPUT_RELOAD  0x02u
#define INPUT_THUNDER 0x04u
#define INPUT_SWAP    0x08u
#define INPUT_CONFIRM 0x10u /* Space bar: thunder, or leave the shop. */
#define INPUT_ALL     0x1Fu

/* What a co-op guest sends to the host. */
typedef struct {
    sfVector2f mouse;
    bool trigger; /* Fire button held down. */
    unsigned actions;
} input_t;

/* Reads or writes an input message, depending on the buffer direction. */
void snapshot_sync_input(netbuf_t *buffer, input_t *input);

/* Writes the host's world, and empties its log of recorded effects. */
void snapshot_write(game_t *game, netbuf_t *buffer);

/*
 * Replaces the guest's world with the one in `buffer`. Returns false, and
 * leaves the game untouched, if the data is truncated or invalid.
 */
bool snapshot_read(game_t *game, netbuf_t *buffer);

#endif /* SS_SNAPSHOT_H */
