/*
 * game.h - Top-level game object, main loop and state machine.
 */
#ifndef SS_GAME_H
#define SS_GAME_H

#include "achievement.h"
#include "assist.h"
#include "audio.h"
#include "board.h"
#include "bot.h"
#include "config.h"
#include "draw.h"
#include "enemy.h"
#include "field.h"
#include "fx.h"
#include "gadget.h"
#include "mode.h"
#include "net.h"
#include "pad.h"
#include "pickup.h"
#include "player.h"
#include "save.h"
#include "scene.h"
#include "util.h"
#include "wave.h"
#include "weapon.h"

typedef enum {
    STATE_MENU,
    STATE_OPTIONS,
    STATE_CONTROLS, /* Controller buttons. */
    STATE_RECORDS,
    STATE_ONLINE, /* Lobby: host or join a game. */
    STATE_RANKS,  /* Online leaderboard. */
    STATE_PLAYING,
    STATE_CLEARED, /* End-of-wave summary. */
    STATE_SHOP,
    STATE_GAME_OVER,
} game_state_t;

/*
 * A player's personal gun and cursor. In co-op everything else (score,
 * scrap, upgrades, thunder) is shared; the partner's seat is swapped in
 * with game_swap_seats() while the game acts on their behalf.
 */
typedef struct {
    sfVector2f mouse;
    int shop_page;
    int ammo;
    float reload_timer;
    float recoil;
    float hit_marker;
    arsenal_t arsenal;
} seat_t;

struct game {
    sfRenderWindow *window;
    sfView *view;
    sfClock *clock;
    audio_t *audio; /* May be NULL: the game then runs silently. */
    draw_t draw;
    fx_t fx;
    rng_t rng;
    scene_t scene;
    field_t field;
    enemy_t enemies[MAX_ENEMIES];
    pickup_t pickups[MAX_PICKUPS];
    player_t player;
    arsenal_t arsenal;
    gadgets_t gadgets;
    wave_t wave;
    save_t save;
    bot_t bot;
    net_t net;
    board_t board;
    pad_t pad;
    assist_t assist;
    tls_context_t *certificate; /* For HTTPS guests; may be NULL. */
    seat_t partner;             /* The other player's seat, in co-op. */
    toast_t toasts[MAX_TOASTS];
    mode_id_t mode;
    game_state_t state;
    float state_time; /* Seconds spent in the current state. */
    float time;       /* Seconds since start-up. */
    float hitstop;    /* Seconds of dramatic near-freeze left. */
    float time_left;  /* Seconds on the clock, in timed modes. */
    float fade;       /* Fade-from-black opacity after a screen change. */
    float real_dt;    /* Wall-clock duration of the last frame. */
    float ambient_timer;
    int shop_page;      /* Page of the shop on display (shop_page_t). */
    int hovered_widget; /* Widget under the cursor, or UI_NO_WIDGET. */
    sfVector2f mouse;   /* Crosshair position, in world units. */
    sfVector2i pointer; /* Last position of the real mouse, in pixels. */
    bool pad_connected;
    bool paused;
    bool fullscreen;
    bool new_record;
};

/* Options parsed from the command line. */
typedef struct {
    float autoplay_seconds; /* 0 = normal interactive game. */
    float autoplay_skill;
    int autoplay_wave;        /* First wave of the bot's runs. */
    int host_kind;            /* net_kind_t to host at start-up, or -1. */
    const char *join_address; /* Game to join at start-up, or NULL. */
    unsigned short port;
    const char *certificate_path; /* TLS certificate and key (PEM), */
    const char *key_path;         /* or NULL for no encrypted guests. */
    const char *scores_address;   /* Score server, or NULL for none. */
    unsigned short scores_port;
} game_options_t;

/* Returns NULL (after cleaning up) when the game cannot start. */
game_t *game_create(game_options_t options);
/* Plays one frame; false once the game is over (browser main loop). */
bool game_frame(game_t *game);
void game_run(game_t *game);
void game_destroy(game_t *game);

/* Starts a fresh run in the given mode. */
void game_start_run(game_t *game, mode_id_t mode);

/* Shows the title, options or records screen. */
void game_open_screen(game_t *game, game_state_t screen);

/* Pushes the saved settings to the audio, effects and window. */
void game_apply_settings(game_t *game);
void game_quit(game_t *game);

/* Left click / confirm: shoot, start, buy or retry depending on state. */
void game_primary_action(game_t *game);

/* Space bar: thunder during a wave, "next wave" in the shop. */
void game_confirm(game_t *game);

/* Ends the current run and shows the game-over screen. */
void game_end_run(game_t *game);

/* Other player actions, relayed to the host when playing as a guest. */
void game_reload(game_t *game);
void game_thunder(game_t *game);
void game_swap_weapon(game_t *game);

/* Exchanges the local player's seat with the partner's. */
void game_swap_seats(game_t *game);

/* Plays a sound effect and relays it to the online partner, if any. */
void game_play_sound(game_t *game, sfx_id_t id, float pitch);

/* Leaves the shop and starts the next wave. */
void game_next_wave(game_t *game);

#endif /* SS_GAME_H */
