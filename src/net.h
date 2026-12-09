/*
 * net.h - Online sessions: two-player co-op and versus.
 *
 * Co-op: the host runs the game. The guest sends its aim and clicks, and
 * draws the world from the snapshots the host sends back (snapshot.h).
 *
 * Versus: each player runs their own game on their own patch. Kills send
 * raiders into the rival's sky; the last patch standing wins. Only small
 * messages are exchanged, so nobody suffers from the other's latency.
 */
#ifndef SS_NET_H
#define SS_NET_H

#include "link.h"

typedef struct game game_t;

#define NET_DEFAULT_PORT   53000
#define NET_ADDRESS_LENGTH 64
#define NET_STATUS_LENGTH  64

typedef enum {
    NET_NONE,
    NET_HOST,
    NET_GUEST,
} net_role_t;

typedef enum {
    NET_COOP,
    NET_VERSUS,
    NET_KIND_COUNT,
} net_kind_t;

typedef enum {
    NET_IDLE,     /* Offline. */
    NET_WAITING,  /* Hosting, nobody has joined yet. */
    NET_REACHING, /* Joining: connecting to the host. */
    NET_GREETING, /* Connected, checking that both games are compatible. */
    NET_PLAYING,
} net_phase_t;

typedef enum {
    NET_UNDECIDED,
    NET_VICTORY,
    NET_DEFEAT,
    NET_DRAW,
} net_outcome_t;

/* What a versus player knows about the other one. */
typedef struct {
    int score;
    int pumpkins;
    int wave;
    bool ready; /* Asked for a rematch. */
} rival_t;

typedef struct {
    link_t link;
    net_role_t role;
    net_kind_t kind;
    net_phase_t phase;
    unsigned short port;
    char address[NET_ADDRESS_LENGTH]; /* Host to join, typed in the lobby. */
    char status[NET_STATUS_LENGTH];   /* Lobby status line. */
    unsigned actions; /* Guest actions not sent to the host yet. */
    float silence;    /* Real seconds since the peer was last heard. */
    rival_t rival;
    net_outcome_t outcome;
    bool ready;         /* The local player asked for a rematch. */
    int incoming;       /* Raiders about to enter the local sky. */
    int kill_meter;     /* Kills since the last raider was sent. */
    float raid_timer;   /* Seconds before the next raider enters. */
    float status_timer; /* Seconds before the next status message. */
} net_t;

/* Sets the default port and address; call once at start-up. */
void net_init(game_t *game, unsigned short port);

/* Starts waiting for a second player; false if the port is taken. */
bool net_host(game_t *game, net_kind_t kind);

/* Starts connecting to the address typed in the lobby. */
bool net_join(game_t *game);

/* Leaves any session and goes back offline. */
void net_close(game_t *game);

/* Exchanges messages with the peer; call once per frame. */
void net_update(game_t *game, float dt, float real_dt);

bool net_is_online(const game_t *game); /* A session is being played. */
bool net_is_coop(const game_t *game);   /* A partner shares the patch. */
bool net_is_guest(const game_t *game);  /* The world comes from the host. */
bool net_is_versus(const game_t *game);

/* Queues INPUT_* actions for the host (co-op guest only). */
void net_send_actions(game_t *game, unsigned actions);

/* Called when a run starts, to reset the per-run session state. */
void net_note_run_start(game_t *game);

/* Versus: the local player destroyed a saucer / earned `count` raiders. */
void net_note_kill(game_t *game);
void net_send_raid(game_t *game, int count);

/* Versus: the local patch is lost. */
void net_note_defeat(game_t *game);

/* Versus: the local player wants a rematch. */
void net_request_rematch(game_t *game);

#endif /* SS_NET_H */
