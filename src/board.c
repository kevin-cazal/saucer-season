/*
 * board.c - Client of the online score server (see scores.h).
 */
#include "board.h"

#include "game.h"

#include <stdio.h>
#include <string.h>

#define BOARD_PATIENCE 8.0f
#define REQUEST_MAX    64
#define BOT_NAME       "BOT"

void board_init(game_t *game, const char *address, unsigned short port)
{
    board_t *board = &game->board;

    memset(board->tables, 0, sizeof(board->tables));
    board->port = port;
    board->rank = 0;
    board->shown_mode = MODE_CLASSIC;
    board->status = BOARD_OFF;
    board->address[0] = '\0';
    if (address != NULL && address[0] != '\0') {
        snprintf(board->address, sizeof(board->address), "%s", address);
        board->status = BOARD_IDLE;
    }
}

void board_close(game_t *game)
{
    link_close(&game->board.link);
}

/* Starts connecting; the request leaves once the server is reached. */
static void begin(game_t *game, scores_message_t kind)
{
    board_t *board = &game->board;

    board->kind = kind;
    board->sent = false;
    board->patience = BOARD_PATIENCE;
    board->status = link_connect(&board->link, board->address, board->port)
                        ? BOARD_BUSY
                        : BOARD_FAILED;
}

void board_fetch(game_t *game, mode_id_t mode)
{
    board_t *board = &game->board;

    if (board->status == BOARD_OFF || mode >= MODE_SOLO_COUNT) {
        return;
    }
    memset(&board->request, 0, sizeof(board->request));
    board->request.mode = mode;
    begin(game, SCORES_FETCH);
}

void board_submit(game_t *game)
{
    board_t *board = &game->board;
    score_entry_t *entry = &board->request.entry;

    board->rank = 0;
    if (board->status == BOARD_OFF || game->mode >= MODE_SOLO_COUNT ||
        game->player.score <= 0) {
        return;
    }
    memset(&board->request, 0, sizeof(board->request));
    board->request.mode = game->mode;
    snprintf(entry->name, sizeof(entry->name), "%s",
             game->bot.enabled ? BOT_NAME : game->save.name);
    entry->score = game->player.score;
    entry->wave = game->wave.number;
    begin(game, SCORES_SUBMIT);
}

static void send_request(board_t *board)
{
    uint8_t bytes[REQUEST_MAX];
    netbuf_t message = netbuf_writer(bytes, sizeof(bytes));

    scores_sync_request(&message, &board->request,
                        board->kind == SCORES_SUBMIT);
    link_send(&board->link, (uint8_t)board->kind, bytes, message.used);
    board->sent = true;
}

/* Reads the answer; true once the request is over, well or not. */
static bool receive_table(board_t *board)
{
    uint8_t type = 0;
    const uint8_t *payload = NULL;
    size_t size = 0;
    score_table_t table;

    if (!link_next(&board->link, &type, &payload, &size)) {
        return false;
    }
    memset(&table, 0, sizeof(table));
    if (type == SCORES_TABLE) {
        netbuf_t message = netbuf_reader(payload, size);

        scores_sync_table(&message, &table);
        if (!message.failed && table.mode == board->request.mode) {
            board->tables[table.mode] = table;
            board->rank = (board->kind == SCORES_SUBMIT) ? table.rank : 0;
            board->status = BOARD_READY;
            return true;
        }
    }
    board->status = BOARD_FAILED;
    return true;
}

void board_update(game_t *game, float real_dt)
{
    board_t *board = &game->board;

    if (board->status != BOARD_BUSY) {
        return;
    }
    link_update(&board->link, real_dt);
    board->patience -= real_dt;
    if (link_is_open(&board->link) && !board->sent) {
        send_request(board);
    }
    if (link_is_broken(&board->link) || board->patience <= 0.0f) {
        board->status = BOARD_FAILED;
    } else if (!board->sent || !receive_table(board)) {
        return;
    }
    link_close(&board->link);
}

const char *board_status_text(const game_t *game)
{
    switch (game->board.status) {
    case BOARD_OFF:
        return "NO SCORE SERVER SET (SEE --SCORES)";
    case BOARD_BUSY:
        return "CONTACTING THE SCORE SERVER...";
    case BOARD_FAILED:
        return "THE SCORE SERVER DID NOT ANSWER";
    default:
        return "";
    }
}
