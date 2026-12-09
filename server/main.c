/*
 * main.c - Saucer Season score server.
 *
 * Keeps the best runs of every solo mode in a text file and serves them
 * to native games (TCP) and browser games (WebSocket, encrypted when a
 * certificate is given) on the same port.
 *
 * Scores are reported by the games themselves: the server rejects
 * malformed or absurd values but cannot tell a real run from a forged one.
 */
#include "../src/link.h"
#include "../src/scores.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_CLIENTS     32
#define KEPT_PER_MODE   100
#define CLIENT_PATIENCE 10.0f /* Seconds a client may stay connected. */
#define CLIENT_REQUESTS 4     /* Messages accepted per connection. */
#define TICK_SECONDS    0.01f
#define DEFAULT_FILE    "scores.txt"
#define PATH_MAX_LENGTH 240
#define MESSAGE_MAX     512
#define MAX_PORT        65535L

typedef struct {
    link_t link;
    float age;
    int requests;
} client_t;

typedef struct {
    score_entry_t entries[KEPT_PER_MODE];
    int count;
} ranking_t;

typedef struct {
    sfTcpListener *listener;
    tls_context_t *certificate; /* For HTTPS pages; may be NULL. */
    client_t clients[MAX_CLIENTS];
    ranking_t rankings[MODE_SOLO_COUNT];
    char path[PATH_MAX_LENGTH];
} server_t;

/*
 * Inserts a run, best first; returns its rank or 0 if it did not make it.
 * A player keeps a single entry per mode: their best run.
 */
static int ranking_insert(ranking_t *ranking, const score_entry_t *entry)
{
    int position = 0;

    for (int i = 0; i < ranking->count; i++) {
        if (strcmp(ranking->entries[i].name, entry->name) != 0) {
            continue;
        }
        if (ranking->entries[i].score >= entry->score) {
            return 0; /* Not an improvement. */
        }
        memmove(&ranking->entries[i], &ranking->entries[i + 1],
                (size_t)(ranking->count - i - 1) * sizeof(*entry));
        ranking->count--;
        break;
    }
    while (position < ranking->count &&
           ranking->entries[position].score >= entry->score) {
        position++;
    }
    if (position >= KEPT_PER_MODE) {
        return 0;
    }
    if (ranking->count < KEPT_PER_MODE) {
        ranking->count++;
    }
    memmove(&ranking->entries[position + 1], &ranking->entries[position],
            (size_t)(ranking->count - position - 1) * sizeof(*entry));
    ranking->entries[position] = *entry;
    return position + 1;
}

/* Reads "MODE NAME SCORE WAVE" lines; bad lines end the loading. */
static void load_rankings(server_t *server)
{
    FILE *file = fopen(server->path, "r");
    score_entry_t entry;
    int mode = 0;
    int loaded = 0;

    if (file == NULL) {
        printf("no score file yet: starting with empty rankings\n");
        return;
    }
    memset(&entry, 0, sizeof(entry));
    while (fscanf(file, "%d %12s %d %d", &mode, entry.name, &entry.score,
                  &entry.wave) == 4) {
        if (mode < 0 || mode >= MODE_SOLO_COUNT || entry.score < 0 ||
            entry.score > SCORES_MAX_SCORE || entry.wave < 0 ||
            entry.wave > SCORES_MAX_WAVE || !scores_name_is_valid(entry.name)) {
            break;
        }
        ranking_insert(&server->rankings[mode], &entry);
        memset(&entry, 0, sizeof(entry));
        loaded++;
    }
    fclose(file);
    printf("loaded %d runs from %s\n", loaded, server->path);
}

/* Writes a new file, then swaps it in: a crash never loses the scores. */
static void store_rankings(const server_t *server)
{
    char temporary[PATH_MAX_LENGTH + 8];
    FILE *file = NULL;
    bool written = true;

    snprintf(temporary, sizeof(temporary), "%s.tmp", server->path);
    file = fopen(temporary, "w");
    if (file == NULL) {
        fprintf(stderr, "cannot write %s\n", temporary);
        return;
    }
    for (int mode = 0; mode < MODE_SOLO_COUNT; mode++) {
        const ranking_t *ranking = &server->rankings[mode];

        for (int i = 0; i < ranking->count; i++) {
            const score_entry_t *entry = &ranking->entries[i];

            written =
                written && fprintf(file, "%d %s %d %d\n", mode, entry->name,
                                   entry->score, entry->wave) > 0;
        }
    }
    written = (fclose(file) == 0) && written;
    if (!written || rename(temporary, server->path) != 0) {
        fprintf(stderr, "cannot update %s\n", server->path);
    }
}

static void send_table(const server_t *server, client_t *client, int mode,
                       int rank)
{
    const ranking_t *ranking = &server->rankings[mode];
    uint8_t bytes[MESSAGE_MAX];
    netbuf_t message = netbuf_writer(bytes, sizeof(bytes));
    score_table_t table;

    memset(&table, 0, sizeof(table));
    table.mode = mode;
    table.rank = rank;
    table.count = (ranking->count < SCORES_TABLE_SIZE) ? ranking->count
                                                       : SCORES_TABLE_SIZE;
    memcpy(table.entries, ranking->entries,
           (size_t)table.count * sizeof(table.entries[0]));
    scores_sync_table(&message, &table);
    if (!message.failed) {
        link_send(&client->link, SCORES_TABLE, bytes, message.used);
    }
}

/* Answers one request; false if the client must be dropped. */
static bool handle_message(server_t *server, client_t *client, uint8_t type,
                           netbuf_t *message)
{
    score_request_t request;
    int rank = 0;

    memset(&request, 0, sizeof(request));
    if (type != SCORES_SUBMIT && type != SCORES_FETCH) {
        return false;
    }
    scores_sync_request(message, &request, type == SCORES_SUBMIT);
    if (message->failed || ++client->requests > CLIENT_REQUESTS) {
        return false;
    }
    if (type == SCORES_SUBMIT) {
        rank = ranking_insert(&server->rankings[request.mode], &request.entry);
        printf("mode %d: %s scored %d (wave %d), rank %d\n", request.mode,
               request.entry.name, request.entry.score, request.entry.wave,
               rank);
        if (rank > 0) {
            store_rankings(server);
        }
    }
    send_table(server, client, request.mode, rank);
    return true;
}

static void update_client(server_t *server, client_t *client, float dt)
{
    uint8_t type = 0;
    const uint8_t *payload = NULL;
    size_t size = 0;
    bool keep = true;

    if (client->link.state == LINK_CLOSED) {
        return;
    }
    client->age += dt;
    link_update(&client->link, dt);
    while (keep && link_is_open(&client->link) &&
           link_next(&client->link, &type, &payload, &size)) {
        netbuf_t message = netbuf_reader(payload, size);

        keep = handle_message(server, client, type, &message);
    }
    if (!keep || link_is_broken(&client->link) ||
        client->age > CLIENT_PATIENCE) {
        link_close(&client->link);
    }
}

/* Gives a free slot to each new connection; closes it if all are busy. */
static void accept_clients(server_t *server)
{
    sfTcpSocket *peer = NULL;

    while (sfTcpListener_accept(server->listener, &peer) == sfSocketDone &&
           peer != NULL) {
        client_t *slot = NULL;

        for (int i = 0; i < MAX_CLIENTS && slot == NULL; i++) {
            if (server->clients[i].link.state == LINK_CLOSED) {
                slot = &server->clients[i];
            }
        }
        if (slot == NULL) {
            sfTcpSocket_destroy(peer);
        } else {
            link_adopt(&slot->link, peer, server->certificate);
            slot->age = 0.0f;
            slot->requests = 0;
        }
        peer = NULL;
    }
}

static bool parse_arguments(int argc, char **argv, unsigned short *port,
                            server_t *server)
{
    char *end = NULL;
    long value = SCORES_DEFAULT_PORT;

    if (argc > 5 || argc == 4) {
        return false; /* A certificate comes with its key. */
    }
    if (argc > 1) {
        value = strtol(argv[1], &end, 10);
        if (end == argv[1] || *end != '\0' || value < 1 || value > MAX_PORT) {
            return false;
        }
    }
    *port = (unsigned short)value;
    if (argc > 2 && strlen(argv[2]) >= sizeof(server->path)) {
        return false;
    }
    snprintf(server->path, sizeof(server->path), "%s",
             (argc > 2) ? argv[2] : DEFAULT_FILE);
    return true;
}

static bool load_certificate(server_t *server, const char *certificate,
                             const char *key)
{
    server->certificate = tls_context_create(certificate, key);
    return server->certificate != NULL;
}

static void serve(server_t *server)
{
    for (;;) {
        accept_clients(server);
        for (int i = 0; i < MAX_CLIENTS; i++) {
            update_client(server, &server->clients[i], TICK_SECONDS);
        }
        fflush(stdout);
        sfSleep(sfSeconds(TICK_SECONDS));
    }
}

int main(int argc, char **argv)
{
    server_t *server = calloc(1, sizeof(*server));
    unsigned short port = 0;
    int status = EXIT_FAILURE;

    if (server == NULL) {
        return EXIT_FAILURE;
    }
    if (!parse_arguments(argc, argv, &port, server)) {
        fprintf(stderr, "Usage: %s [PORT [FILE [CERTIFICATE KEY]]]\n", argv[0]);
    } else if (argc == 5 && !load_certificate(server, argv[3], argv[4])) {
        fprintf(stderr, "cannot load the certificate and its key\n");
    } else {
        server->listener = sfTcpListener_create();
        if (server->listener != NULL) {
            sfTcpListener_setBlocking(server->listener, sfFalse);
        }
        if (server->listener == NULL ||
            sfTcpListener_listen(server->listener, port, sfIpAddress_Any) !=
                sfSocketDone) {
            fprintf(stderr, "cannot listen on port %u\n", (unsigned)port);
        } else {
            load_rankings(server);
            printf("serving scores on port %u\n", (unsigned)port);
            serve(server); /* Until the process is stopped. */
            status = EXIT_SUCCESS;
        }
        sfTcpListener_destroy(server->listener);
    }
    tls_context_destroy(server->certificate);
    free(server);
    return status;
}
