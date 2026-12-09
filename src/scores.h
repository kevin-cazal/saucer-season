/*
 * scores.h - Messages exchanged with the online score server.
 *
 * Shared by the game and by the server (server/main.c). Every field read
 * from the network is validated: see the sync_* functions of netbuf.h.
 */
#ifndef SS_SCORES_H
#define SS_SCORES_H

#include "mode.h"
#include "netbuf.h"

#define SCORES_DEFAULT_PORT 53001
#define SCORES_NAME_LENGTH  13 /* 12 characters and the final NUL. */
#define SCORES_TABLE_SIZE   10 /* Entries sent to the game. */
#define SCORES_MAX_SCORE    2000000000
#define SCORES_MAX_WAVE     10000

typedef enum {
    SCORES_SUBMIT = 16, /* Game to server: a finished run. */
    SCORES_FETCH,       /* Game to server: asks for a table. */
    SCORES_TABLE,       /* Server to game: the best runs of a mode. */
} scores_message_t;

typedef struct {
    char name[SCORES_NAME_LENGTH];
    int score;
    int wave;
} score_entry_t;

/* What the game sends: a mode, and the run to add when submitting. */
typedef struct {
    int mode; /* mode_id_t below MODE_SOLO_COUNT. */
    score_entry_t entry;
} score_request_t;

typedef struct {
    int mode;
    int count;
    int rank; /* Rank of the run just submitted; 0 = none or unranked. */
    score_entry_t entries[SCORES_TABLE_SIZE];
} score_table_t;

/* True for 1 to 12 characters among A-Z, 0-9, '-' and '_'. */
bool scores_name_is_valid(const char *name);

/* Read or write a message, depending on the buffer (see netbuf.h). */
void scores_sync_request(netbuf_t *buffer, score_request_t *request,
                         bool with_entry);
void scores_sync_table(netbuf_t *buffer, score_table_t *table);

#endif /* SS_SCORES_H */
