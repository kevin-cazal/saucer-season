/*
 * board.h - Client of the online score server (see scores.h).
 *
 * One request at a time: connect, send, wait for the table, hang up.
 * Nothing here blocks; a missing or slow server only shows a status line.
 */
#ifndef SS_BOARD_H
#define SS_BOARD_H

#include "link.h"
#include "scores.h"

typedef struct game game_t;

#define BOARD_ADDRESS_LENGTH 64

typedef enum {
    BOARD_OFF,    /* No score server configured. */
    BOARD_IDLE,   /* Nothing asked yet. */
    BOARD_BUSY,   /* Waiting for the server. */
    BOARD_READY,  /* The last request was answered. */
    BOARD_FAILED, /* The server could not be reached. */
} board_status_t;

typedef struct {
    link_t link;
    char address[BOARD_ADDRESS_LENGTH];
    unsigned short port;
    board_status_t status;
    scores_message_t kind; /* Request in progress. */
    score_request_t request;
    bool sent;      /* The request left; the table is awaited. */
    float patience; /* Seconds before giving up on the server. */
    score_table_t tables[MODE_SOLO_COUNT];
    int rank;       /* Rank of the last run submitted; 0 = unranked. */
    int shown_mode; /* Tab of the leaderboard screen. */
} board_t;

/* `address` may be NULL or empty: the leaderboard is then switched off. */
void board_init(game_t *game, const char *address, unsigned short port);
void board_close(game_t *game);

/* Asks for the table of a mode. */
void board_fetch(game_t *game, mode_id_t mode);

/* Sends the run that just ended, and gets the updated table back. */
void board_submit(game_t *game);

/* Call once per frame. */
void board_update(game_t *game, float real_dt);

/* One line telling what the leaderboard is doing. */
const char *board_status_text(const game_t *game);

#endif /* SS_BOARD_H */
