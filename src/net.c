/*
 * net.c - Online sessions: two-player co-op and versus.
 */
#include "net.h"

#include "game.h"
#include "snapshot.h"

#include <stdio.h>
#include <string.h>

#define PROTOCOL_MAGIC   0x53534E31u /* "SSN1" */
#define PROTOCOL_VERSION 3
#define SILENCE_LIMIT    15.0f  /* Real seconds without news: give up. */
#define BACKLOG_LIMIT    24000u /* Unsent bytes above which frames wait. */
#define STATUS_PERIOD    0.25f
#define RAID_INTERVAL    0.7f
#define KILLS_PER_RAIDER 4
#define MAX_RAIDERS      40
#define SMALL_MESSAGE    64

typedef enum {
    MESSAGE_HELLO = 1,
    MESSAGE_INPUT,    /* Co-op guest to host. */
    MESSAGE_SNAPSHOT, /* Co-op host to guest. */
    MESSAGE_STATUS,   /* Versus: score, pumpkins, wave. */
    MESSAGE_RAID,     /* Versus: raiders sent to the rival. */
    MESSAGE_LOST,     /* Versus: the sender's patch is gone. */
    MESSAGE_READY,    /* Versus: the sender wants a rematch. */
} message_type_t;

static const sfColor NOTICE = {255, 210, 90, 255};
static const sfColor ALERT = {255, 80, 70, 255};

void net_init(game_t *game, unsigned short port)
{
    net_t *net = &game->net;

    net->port = port;
    snprintf(net->address, sizeof(net->address), "127.0.0.1");
    snprintf(net->status, sizeof(net->status), "PICK A GAME TO HOST OR JOIN");
}

bool net_is_online(const game_t *game)
{
    return game->net.phase == NET_PLAYING;
}

bool net_is_coop(const game_t *game)
{
    return net_is_online(game) && game->net.kind == NET_COOP;
}

bool net_is_guest(const game_t *game)
{
    return net_is_coop(game) && game->net.role == NET_GUEST;
}

bool net_is_versus(const game_t *game)
{
    return net_is_online(game) && game->net.kind == NET_VERSUS;
}

static void set_status(game_t *game, const char *status)
{
    snprintf(game->net.status, sizeof(game->net.status), "%s", status);
}

void net_close(game_t *game)
{
    net_t *net = &game->net;

    link_close(&net->link);
    net->role = NET_NONE;
    net->phase = NET_IDLE;
    net->actions = 0;
    net->incoming = 0;
    game->fx.log.recording = false;
    game->fx.log.count = 0;
}

static void send_hello(game_t *game)
{
    uint8_t bytes[SMALL_MESSAGE];
    netbuf_t message = netbuf_writer(bytes, sizeof(bytes));

    netbuf_put_u32(&message, PROTOCOL_MAGIC);
    netbuf_put_u16(&message, PROTOCOL_VERSION);
    netbuf_put_u8(&message, (uint8_t)game->net.kind);
    link_send(&game->net.link, MESSAGE_HELLO, bytes, message.used);
}

bool net_host(game_t *game, net_kind_t kind)
{
    net_t *net = &game->net;
    char status[NET_STATUS_LENGTH];

    net_close(game);
    if (!link_listen(&net->link, net->port, game->certificate)) {
        snprintf(status, sizeof(status), "CANNOT HOST HERE (PORT %u BUSY?)",
                 (unsigned)net->port);
        set_status(game, status);
        return false;
    }
    net->role = NET_HOST;
    net->kind = kind;
    net->phase = NET_WAITING;
    snprintf(status, sizeof(status), "WAITING FOR A PLAYER ON PORT %u%s...",
             (unsigned)net->port,
             (game->certificate != NULL) ? " (ENCRYPTION ON)" : "");
    set_status(game, status);
    return true;
}

bool net_join(game_t *game)
{
    net_t *net = &game->net;

    net_close(game);
    if (!link_connect(&net->link, net->address, net->port)) {
        set_status(game, "COULD NOT FIND THAT ADDRESS");
        return false;
    }
    net->role = NET_GUEST;
    net->phase = NET_REACHING;
    set_status(game, "CONNECTING...");
    return true;
}

/* Ends the session after a failure and tells the player why. */
static void drop(game_t *game, const char *reason)
{
    bool playing = net_is_online(game);
    bool keeps_playing = net_is_coop(game) && game->net.role == NET_HOST;

    net_close(game);
    set_status(game, reason);
    if (!playing) {
        return;
    }
    if (keeps_playing) {
        fx_callout(&game->fx, "PARTNER LEFT - SOLO NOW", ALERT);
        return;
    }
    game_open_screen(game, STATE_ONLINE);
    fx_callout(&game->fx, reason, ALERT);
}

/* Both sides agree: starts the run that the session is about. */
static void begin_session(game_t *game)
{
    net_t *net = &game->net;

    net->phase = NET_PLAYING;
    net->silence = 0.0f;
    game->fx.log.recording = (net->kind == NET_COOP && net->role == NET_HOST);
    game_start_run(game,
                   (net->kind == NET_VERSUS) ? MODE_VERSUS : MODE_CLASSIC);
    fx_callout(&game->fx,
               (net->kind == NET_VERSUS) ? "VERSUS - LAST PATCH WINS"
                                         : "CO-OP - DEFEND TOGETHER",
               NOTICE);
}

static void handle_hello(game_t *game, netbuf_t *message)
{
    net_t *net = &game->net;
    uint32_t magic = netbuf_get_u32(message);
    uint16_t version = netbuf_get_u16(message);
    uint8_t kind = netbuf_get_u8(message);

    if (message->failed || magic != PROTOCOL_MAGIC || kind >= NET_KIND_COUNT ||
        net->phase != NET_GREETING) {
        drop(game, "THAT IS NOT A SAUCER SEASON GAME");
        return;
    }
    if (version != PROTOCOL_VERSION) {
        drop(game, "THE OTHER GAME IS A DIFFERENT VERSION");
        return;
    }
    if (net->role == NET_GUEST) {
        net->kind = (net_kind_t)kind; /* The host decides what is played. */
    }
    begin_session(game);
}

/* Host: acts on behalf of the guest, with the guest's seat swapped in. */
static void handle_input(game_t *game, netbuf_t *message)
{
    input_t input = {{0.0f, 0.0f}, false, 0};

    snapshot_sync_input(message, &input);
    if (message->failed || !net_is_coop(game) || game->net.role != NET_HOST) {
        drop(game, "THE OTHER GAME SENT NONSENSE");
        return;
    }
    game_swap_seats(game);
    game->mouse = input.mouse;
    game->arsenal.trigger = input.trigger && game->state == STATE_PLAYING;
    if (input.actions & INPUT_FIRE) {
        game_primary_action(game);
    }
    if (input.actions & INPUT_RELOAD) {
        game_reload(game);
    }
    if (input.actions & INPUT_THUNDER) {
        game_thunder(game);
    }
    if (input.actions & INPUT_SWAP) {
        game_swap_weapon(game);
    }
    if (input.actions & INPUT_CONFIRM) {
        game_confirm(game);
    }
    game_swap_seats(game);
}

static void handle_snapshot(game_t *game, netbuf_t *message)
{
    if (!net_is_guest(game) || !snapshot_read(game, message)) {
        drop(game, "THE OTHER GAME SENT NONSENSE");
    }
}

static void handle_status(game_t *game, netbuf_t *message)
{
    rival_t *rival = &game->net.rival;
    int score = 0;
    int pumpkins = 0;
    int wave = 0;

    sync_int(message, &score, 0, 2000000000);
    sync_int(message, &pumpkins, 0, MAX_PUMPKINS);
    sync_int(message, &wave, 0, 2000000000);
    if (message->failed || !net_is_versus(game)) {
        drop(game, "THE OTHER GAME SENT NONSENSE");
        return;
    }
    rival->score = score;
    rival->pumpkins = pumpkins;
    rival->wave = wave;
}

static void handle_raid(game_t *game, netbuf_t *message)
{
    net_t *net = &game->net;
    int count = netbuf_get_u8(message);

    if (message->failed || !net_is_versus(game)) {
        drop(game, "THE OTHER GAME SENT NONSENSE");
        return;
    }
    if (game->state != STATE_PLAYING || count == 0) {
        return;
    }
    net->incoming += count;
    if (net->incoming > MAX_RAIDERS) {
        net->incoming = MAX_RAIDERS;
    }
    fx_callout(&game->fx, "RAID INCOMING!", ALERT);
    game_play_sound(game, SFX_ALARM, 1.2f);
}

/* The rival's patch is gone: victory, or a draw if ours fell too. */
static void handle_lost(game_t *game)
{
    net_t *net = &game->net;

    if (!net_is_versus(game)) {
        drop(game, "THE OTHER GAME SENT NONSENSE");
        return;
    }
    net->rival.pumpkins = 0;
    if (net->outcome == NET_DEFEAT) {
        net->outcome = NET_DRAW;
    } else if (net->outcome == NET_UNDECIDED) {
        net->outcome = NET_VICTORY;
        game_end_run(game);
    }
}

static void start_rematch_if_agreed(game_t *game)
{
    const net_t *net = &game->net;

    if (net->ready && net->rival.ready && game->state == STATE_GAME_OVER) {
        game_start_run(game, MODE_VERSUS);
    }
}

static void handle_message(game_t *game, uint8_t type, netbuf_t *message)
{
    switch (type) {
    case MESSAGE_HELLO:
        handle_hello(game, message);
        break;
    case MESSAGE_INPUT:
        handle_input(game, message);
        break;
    case MESSAGE_SNAPSHOT:
        handle_snapshot(game, message);
        break;
    case MESSAGE_STATUS:
        handle_status(game, message);
        break;
    case MESSAGE_RAID:
        handle_raid(game, message);
        break;
    case MESSAGE_LOST:
        handle_lost(game);
        break;
    case MESSAGE_READY:
        if (net_is_versus(game)) {
            game->net.rival.ready = true;
            start_rematch_if_agreed(game);
        }
        break;
    default:
        drop(game, "THE OTHER GAME SENT NONSENSE");
        break;
    }
}

static void receive(game_t *game)
{
    link_t *link = &game->net.link;
    uint8_t type = 0;
    const uint8_t *payload = NULL;
    size_t size = 0;

    while (link_is_open(link) && link_next(link, &type, &payload, &size)) {
        netbuf_t message = netbuf_reader(payload, size);

        game->net.silence = 0.0f;
        handle_message(game, type, &message);
    }
}

/* Co-op host: sends the world, unless the guest is falling behind. */
static void send_snapshot(game_t *game)
{
    uint8_t bytes[LINK_MAX_PAYLOAD];
    netbuf_t message = netbuf_writer(bytes, sizeof(bytes));

    if (link_backlog(&game->net.link) > BACKLOG_LIMIT) {
        return;
    }
    snapshot_write(game, &message);
    if (!message.failed) {
        link_send(&game->net.link, MESSAGE_SNAPSHOT, bytes, message.used);
    }
}

/* Co-op guest: sends its aim, trigger and pending actions. */
static void send_input(game_t *game)
{
    net_t *net = &game->net;
    input_t input = {game->mouse, game->arsenal.trigger, net->actions};
    uint8_t bytes[SMALL_MESSAGE];
    netbuf_t message = netbuf_writer(bytes, sizeof(bytes));

    if (net->actions == 0 && link_backlog(&net->link) > BACKLOG_LIMIT) {
        return;
    }
    snapshot_sync_input(&message, &input);
    link_send(&net->link, MESSAGE_INPUT, bytes, message.used);
    net->actions = 0;
}

static void send_status(game_t *game)
{
    uint8_t bytes[SMALL_MESSAGE];
    netbuf_t message = netbuf_writer(bytes, sizeof(bytes));
    int score = game->player.score;
    int pumpkins = field_alive_count(&game->field);
    int wave = game->wave.number;

    sync_int(&message, &score, 0, 0);
    sync_int(&message, &pumpkins, 0, 0);
    sync_int(&message, &wave, 0, 0);
    link_send(&game->net.link, MESSAGE_STATUS, bytes, message.used);
}

/* Lets one queued raider into the local sky. */
static void spawn_raider(game_t *game)
{
    static const enemy_type_t raiders[] = {ENEMY_ABDUCTOR, ENEMY_ABDUCTOR,
                                           ENEMY_DARTER, ENEMY_BOMBER,
                                           ENEMY_SHIELDED};
    int last = (int)(sizeof(raiders) / sizeof(raiders[0])) - 1;

    if (enemy_spawn(game, raiders[rng_int(&game->rng, 0, last)]) != NULL) {
        game->net.incoming--;
    }
}

static void update_versus(game_t *game, float dt)
{
    net_t *net = &game->net;

    net->status_timer -= dt;
    if (net->status_timer <= 0.0f) {
        net->status_timer = STATUS_PERIOD;
        send_status(game);
    }
    if (game->state != STATE_PLAYING) {
        return;
    }
    net->raid_timer -= dt;
    if (net->incoming > 0 && net->raid_timer <= 0.0f) {
        net->raid_timer = RAID_INTERVAL;
        spawn_raider(game);
    }
}

/* Lobby phases: waits for the connection, then greets the peer. */
static void update_connection(game_t *game)
{
    net_t *net = &game->net;
    bool hosting = (net->phase == NET_WAITING);

    if (link_is_broken(&net->link)) {
        if (hosting) {
            net_host(game, net->kind); /* A stray visitor: keep waiting. */
        } else {
            net_close(game);
            set_status(game, "COULD NOT CONNECT TO THAT ADDRESS");
        }
        return;
    }
    if (link_is_open(&net->link)) {
        net->phase = NET_GREETING;
        net->silence = 0.0f;
        set_status(game, hosting ? "A PLAYER IS JOINING..."
                                 : "CONNECTED, GREETING THE HOST...");
        send_hello(game);
    }
}

void net_update(game_t *game, float dt, float real_dt)
{
    net_t *net = &game->net;

    if (net->phase == NET_IDLE) {
        return;
    }
    link_update(&net->link, real_dt);
    if (net->phase == NET_WAITING || net->phase == NET_REACHING) {
        update_connection(game);
        return;
    }
    net->silence += real_dt;
    receive(game);
    if (net_is_versus(game)) {
        update_versus(game, dt);
    } else if (net_is_guest(game)) {
        send_input(game);
    } else if (net_is_coop(game)) {
        send_snapshot(game);
    }
    if (net->phase != NET_IDLE &&
        (!link_is_open(&net->link) || net->silence > SILENCE_LIMIT)) {
        drop(game, "CONNECTION LOST");
    }
}

void net_send_actions(game_t *game, unsigned actions)
{
    game->net.actions |= actions;
}

void net_note_run_start(game_t *game)
{
    net_t *net = &game->net;

    net->outcome = NET_UNDECIDED;
    net->ready = false;
    net->rival.ready = false;
    net->rival.pumpkins = MAX_PUMPKINS;
    net->rival.score = 0;
    net->rival.wave = 1;
    net->incoming = 0;
    net->kill_meter = 0;
    net->raid_timer = 0.0f;
    net->status_timer = 0.0f;
}

void net_send_raid(game_t *game, int count)
{
    if (net_is_versus(game) && count > 0 && count <= UINT8_MAX) {
        uint8_t bytes[1] = {(uint8_t)count};

        link_send(&game->net.link, MESSAGE_RAID, bytes, sizeof(bytes));
    }
}

void net_note_kill(game_t *game)
{
    net_t *net = &game->net;

    if (!net_is_versus(game)) {
        return;
    }
    net->kill_meter++;
    if (net->kill_meter >= KILLS_PER_RAIDER) {
        net->kill_meter = 0;
        net_send_raid(game, 1);
    }
}

void net_note_defeat(game_t *game)
{
    net_t *net = &game->net;

    if (net_is_versus(game) && net->outcome == NET_UNDECIDED) {
        net->outcome = NET_DEFEAT;
        link_send(&net->link, MESSAGE_LOST, NULL, 0);
    }
}

void net_request_rematch(game_t *game)
{
    net_t *net = &game->net;

    if (!net_is_versus(game) || net->ready) {
        return;
    }
    net->ready = true;
    link_send(&net->link, MESSAGE_READY, NULL, 0);
    start_rematch_if_agreed(game);
}
