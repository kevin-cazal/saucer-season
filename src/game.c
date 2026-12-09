/*
 * game.c - Top-level game object, main loop and state machine.
 */
#include "game.h"

#include "controls.h"

#include "hud.h"
#include "menu.h"
#include "online.h"
#include "options.h"
#include "ranks.h"
#include "records.h"
#include "screens.h"
#include "shop.h"
#include "snapshot.h"
#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define WINDOW_W           1280
#define WINDOW_H           720
#define WINDOW_BPP         32
#define FRAMERATE_LIMIT    120
#define MAX_FRAME_TIME     0.05f
#define BOT_FRAME_TIME     (1.0f / 60.0f)
#define SLOWMO_SCALE       0.4f
#define HITSTOP_SCALE      0.08f
#define CLEARED_DURATION   3.5f
#define SKIP_DELAY         1.0f /* Seconds before a click can skip a screen. */
#define BOT_SCRAP_PER_WAVE 150
#define AMBIENT_INTERVAL   1.3f
#define FADE_SPEED         3.0f
#define LOW_TIME           10.0f /* The clock ticks audibly below this. */
#define SPEED_DEMON_SCORE  40000
#define SCREENSHOT_PATH    "screenshot.png"

static sfRenderWindow *open_window(bool fullscreen)
{
    sfVideoMode mode = {WINDOW_W, WINDOW_H, WINDOW_BPP};
    sfRenderWindow *window = NULL;

    if (fullscreen) {
        mode = sfVideoMode_getDesktopMode();
    }
    window = sfRenderWindow_create(
        mode, GAME_TITLE, fullscreen ? sfFullscreen : sfDefaultStyle, NULL);
    if (window != NULL) {
        sfRenderWindow_setMouseCursorVisible(window, sfFalse);
        sfRenderWindow_setKeyRepeatEnabled(window, sfFalse);
    }
    return window;
}

/* Keeps the 16:9 world centered with black bars on other aspect ratios. */
static void apply_letterbox(game_t *game)
{
    sfVector2u size = sfRenderWindow_getSize(game->window);
    sfFloatRect viewport = {0.0f, 0.0f, 1.0f, 1.0f};
    float wanted = SCREEN_W / SCREEN_H;
    float actual = 0.0f;

    if (size.x == 0 || size.y == 0) {
        return;
    }
    actual = (float)size.x / (float)size.y;
    if (actual > wanted) {
        viewport.width = wanted / actual;
        viewport.left = (1.0f - viewport.width) * 0.5f;
    } else {
        viewport.height = actual / wanted;
        viewport.top = (1.0f - viewport.height) * 0.5f;
    }
    sfView_setViewport(game->view, viewport);
}

static void configure_window(game_t *game)
{
    draw_init(&game->draw, game->window);
    if (game->window == NULL) {
        return;
    }
    if (!game->bot.enabled) {
        sfRenderWindow_setFramerateLimit(game->window, FRAMERATE_LIMIT);
    }
    apply_letterbox(game);
}

/* Recreates the window in the other mode; falls back to windowed. */
static void set_fullscreen(game_t *game, bool fullscreen)
{
    sfRenderWindow_destroy(game->window);
    game->fullscreen = fullscreen;
    game->window = open_window(fullscreen);
    if (game->window == NULL && fullscreen) {
        game->fullscreen = false;
        game->save.settings.fullscreen = false;
        game->window = open_window(false);
    }
    configure_window(game);
}

void game_apply_settings(game_t *game)
{
    const settings_t *settings = &game->save.settings;

    audio_set_volume(game->audio,
                     (float)settings->volume / (float)SETTINGS_MAX_VOLUME);
    audio_set_music_enabled(game->audio, settings->music);
    game->fx.shake_disabled = !settings->shake;
    if (settings->fullscreen != game->fullscreen) {
        set_fullscreen(game, settings->fullscreen);
    }
}

static void save_screenshot(const game_t *game)
{
    sfVector2u size = sfRenderWindow_getSize(game->window);
    sfTexture *texture = sfTexture_create(size.x, size.y);
    sfImage *image = NULL;

    if (texture == NULL) {
        return;
    }
    sfTexture_updateFromRenderWindow(texture, game->window, 0, 0);
    image = sfTexture_copyToImage(texture);
    if (image != NULL) {
        sfImage_saveToFile(image, SCREENSHOT_PATH);
        sfImage_destroy(image);
    }
    sfTexture_destroy(texture);
}

static void set_state(game_t *game, game_state_t state)
{
    game->state = state;
    game->state_time = 0.0f;
}

void game_swap_seats(game_t *game)
{
    player_t *player = &game->player;
    seat_t mine = {game->mouse,          game->shop_page, player->ammo,
                   player->reload_timer, player->recoil,  player->hit_marker,
                   game->arsenal};
    const seat_t *theirs = &game->partner;

    game->mouse = theirs->mouse;
    game->shop_page = theirs->shop_page;
    player->ammo = theirs->ammo;
    player->reload_timer = theirs->reload_timer;
    player->recoil = theirs->recoil;
    player->hit_marker = theirs->hit_marker;
    game->arsenal = theirs->arsenal;
    game->partner = mine;
}

void game_play_sound(game_t *game, sfx_id_t id, float pitch)
{
    fx_event_t *event = fx_record(&game->fx, FX_EVENT_SOUND);

    if (event != NULL) {
        event->number = (int)id;
        event->values[0] = pitch;
    }
    audio_play(game->audio, id, pitch);
}

void game_start_run(game_t *game, mode_id_t mode)
{
    const mode_info_t *info = mode_info(mode);

    enemies_clear(game);
    pickups_clear(game);
    player_reset(&game->player);
    weapons_reset(game);
    gadgets_reset(&game->gadgets);
    memset(&game->partner, 0, sizeof(game->partner));
    game->partner.ammo = game->player.ammo;
    game->partner.mouse = vec2(SCREEN_W * 0.5f, SCREEN_H * 0.5f);
    game->shop_page = 0;
    field_reset(&game->field, info->pumpkins);
    scene_set_theme(&game->scene, THEME_FARM);
    game->mode = mode;
    game->time_left = info->time_limit;
    game->new_record = false;
    game->hitstop = 0.0f;
    game->paused = false;
    game->fade = 1.0f;
    if (game->bot.enabled) {
        /* A test run started late gets the scrap it would have earned. */
        game->player.scrap = BOT_SCRAP_PER_WAVE * (game->bot.first_wave - 1);
    }
    net_note_run_start(game);
    wave_begin(game, game->bot.enabled ? game->bot.first_wave : 1);
    set_state(game, STATE_PLAYING);
}

void game_open_screen(game_t *game, game_state_t screen)
{
    if (game->state >= STATE_PLAYING) {
        /* Coming back from a run: reset the stage for the title screen. */
        enemies_clear(game);
        pickups_clear(game);
        field_reset(&game->field, MAX_PUMPKINS);
        scene_set_theme(&game->scene,
                        (theme_id_t)rng_int(&game->rng, 0, THEME_COUNT - 1));
        game->wave.number = 0;
        game->wave.speed_scale = 1.0f;
        game->fade = 1.0f;
        audio_play_music(game->audio, MUSIC_CALM);
    }
    game->paused = false;
    set_state(game, screen);
}

void game_quit(game_t *game)
{
    sfRenderWindow_close(game->window);
}

/* Updates the saved records with the run that just ended. */
static void record_run(game_t *game)
{
    save_t *save = &game->save;
    int score = game->player.score;

    game->new_record = (score > save->high_scores[game->mode]);
    if (game->new_record) {
        save->high_scores[game->mode] = score;
    }
    if (game->wave.number > save->best_waves[game->mode]) {
        save->best_waves[game->mode] = game->wave.number;
    }
    if (game->mode == MODE_RUSH && score >= SPEED_DEMON_SCORE) {
        achievement_unlock(game, ACH_SPEED_DEMON);
    }
}

void game_end_run(game_t *game)
{
    if (!net_is_online(game)) {
        record_run(game); /* Online games have no solo records. */
        board_submit(game);
    }
    net_note_defeat(game);
    game->save.total_runs++;
    save_store(&game->save); /* A lost record is not worth a crash. */
    game_play_sound(game, SFX_GAME_OVER, 1.0f);
    audio_play_music(game->audio, MUSIC_CALM);
    set_state(game, STATE_GAME_OVER);
}

void game_next_wave(game_t *game)
{
    wave_begin(game, game->wave.number + 1);
    set_state(game, STATE_PLAYING);
}

/* Click on the game-over screen: try again, or ask for a rematch. */
static void retry(game_t *game)
{
    if (game->state_time <= SKIP_DELAY) {
        return;
    }
    if (net_is_versus(game)) {
        net_request_rematch(game);
    } else {
        game_start_run(game, game->mode);
    }
}

void game_primary_action(game_t *game)
{
    if (net_is_guest(game)) {
        net_send_actions(game, INPUT_FIRE);
        return;
    }
    if (game->paused) {
        game->paused = false;
        return;
    }
    switch (game->state) {
    case STATE_MENU:
        menu_click(game);
        break;
    case STATE_OPTIONS:
        options_click(game);
        break;
    case STATE_CONTROLS:
        controls_click(game);
        break;
    case STATE_RECORDS:
        game_open_screen(game, STATE_MENU);
        break;
    case STATE_ONLINE:
        online_click(game);
        break;
    case STATE_RANKS:
        ranks_click(game);
        break;
    case STATE_PLAYING:
        player_shoot(game);
        break;
    case STATE_CLEARED:
        if (game->state_time > SKIP_DELAY) {
            set_state(game, STATE_SHOP);
        }
        break;
    case STATE_SHOP:
        shop_click(game);
        break;
    case STATE_GAME_OVER:
        retry(game);
        break;
    }
}

void game_reload(game_t *game)
{
    if (net_is_guest(game)) {
        net_send_actions(game, INPUT_RELOAD);
    } else if (game->state == STATE_PLAYING && !game->paused) {
        player_reload(game);
    }
}

void game_thunder(game_t *game)
{
    if (net_is_guest(game)) {
        net_send_actions(game, INPUT_THUNDER);
    } else if (game->state == STATE_PLAYING && !game->paused) {
        player_use_thunder(game);
    }
}

void game_swap_weapon(game_t *game)
{
    if (net_is_guest(game)) {
        net_send_actions(game, INPUT_SWAP);
    } else if (game->state == STATE_PLAYING && !game->paused) {
        weapon_swap(game);
    }
}

static bool is_in_run(const game_t *game)
{
    return game->state == STATE_PLAYING || game->state == STATE_CLEARED ||
           game->state == STATE_SHOP;
}

static void handle_escape(game_t *game)
{
    if (game->state == STATE_MENU) {
        game_quit(game);
    } else if (net_is_online(game) || game->state == STATE_ONLINE) {
        net_close(game); /* An online game cannot be paused: leave it. */
        game_open_screen(game, STATE_MENU);
    } else if (is_in_run(game)) {
        game->paused = !game->paused;
    } else if (game->state == STATE_RANKS) {
        ranks_leave(game);
    } else if (game->state == STATE_CONTROLS) {
        game->pad.listening = PAD_NO_ACTION;
        game_open_screen(game, STATE_OPTIONS);
    } else {
        game_open_screen(game, STATE_MENU);
    }
}

void game_confirm(game_t *game)
{
    if (net_is_guest(game)) {
        net_send_actions(game, INPUT_CONFIRM);
    } else if (game->paused) {
        return;
    } else if (game->state == STATE_PLAYING) {
        player_use_thunder(game);
    } else if (game->state == STATE_SHOP) {
        game_next_wave(game);
    }
}

/* The swap key leaves a paused run. */
static void swap_or_quit(game_t *game)
{
    if (game->paused) {
        game_open_screen(game, STATE_MENU);
    } else {
        game_swap_weapon(game);
    }
}

static void handle_key(game_t *game, sfKeyCode key)
{
    if (key == sfKeyEscape) {
        handle_escape(game);
    } else if (key == sfKeySpace) {
        game_confirm(game);
    } else if (key == sfKeyP && is_in_run(game) && !net_is_online(game)) {
        game->paused = !game->paused;
    } else if (key == sfKeyQ || key == sfKeyTab) {
        swap_or_quit(game);
    } else if (key == sfKeyR) {
        game_reload(game);
    } else if (key == sfKeyM) {
        audio_toggle_mute(game->audio);
    } else if (key == sfKeyF11) {
        game->save.settings.fullscreen = !game->save.settings.fullscreen;
        game_apply_settings(game);
        save_store(&game->save);
    } else if (key == sfKeyF12) {
        save_screenshot(game);
    }
}

static void handle_mouse_button(game_t *game, sfMouseButton button)
{
    bool playing = (game->state == STATE_PLAYING && !game->paused);

    if (button == sfMouseLeft) {
        game->arsenal.trigger = playing;
        game_primary_action(game);
    } else if (button == sfMouseRight) {
        game_reload(game);
    } else if (button == sfMouseMiddle) {
        game_thunder(game);
    }
}

static void handle_event(game_t *game, const sfEvent *event)
{
    switch (event->type) {
    case sfEvtClosed:
        game_quit(game);
        break;
    case sfEvtResized:
        apply_letterbox(game);
        break;
    case sfEvtLostFocus:
        game->arsenal.trigger = false;
        if (is_in_run(game) && !game->bot.enabled && !net_is_online(game)) {
            game->paused = true;
        }
        break;
    case sfEvtKeyPressed:
        handle_key(game, event->key.code);
        break;
    case sfEvtMouseButtonPressed:
        handle_mouse_button(game, event->mouseButton.button);
        break;
    case sfEvtMouseButtonReleased:
        if (event->mouseButton.button == sfMouseLeft) {
            game->arsenal.trigger = false;
        }
        break;
    case sfEvtMouseWheelScrolled:
        game_swap_weapon(game);
        break;
    case sfEvtTextEntered:
        if (game->state == STATE_ONLINE) {
            online_type(game, event->text.unicode);
        } else if (game->state == STATE_RANKS) {
            ranks_type(game, event->text.unicode);
        }
        break;
    default:
        break;
    }
}

static bool is_running(const game_t *game)
{
    return game->window != NULL && sfRenderWindow_isOpen(game->window);
}

static void handle_pad_press(game_t *game, pad_action_t action)
{
    switch (action) {
    case PAD_FIRE:
        handle_mouse_button(game, sfMouseLeft);
        break;
    case PAD_RELOAD:
        game_reload(game);
        break;
    case PAD_THUNDER:
        game_confirm(game);
        break;
    case PAD_SWAP:
        swap_or_quit(game);
        break;
    default:
        handle_escape(game);
        break;
    }
}

/* Lets the controller move the crosshair and press the game's buttons. */
static void process_pad(game_t *game)
{
    pad_state_t state = pad_sample();
    pad_events_t events = pad_update(&game->pad, &game->save.settings.pad,
                                     &state, game->mouse, game->real_dt);

    game->pad_connected = state.connected;
    if (game->pad.aiming) {
        game->mouse = game->pad.cursor;
    }
    assist_update(game, game->real_dt);
    if (events.rebound) {
        save_store(&game->save);
        game_play_sound(game, SFX_BUY, 1.3f);
    }
    if ((events.released & (1u << PAD_FIRE)) != 0) {
        game->arsenal.trigger = false;
    }
    for (int i = 0; i < PAD_ACTION_COUNT && is_running(game); i++) {
        if ((events.pressed & (1u << i)) != 0) {
            handle_pad_press(game, (pad_action_t)i);
        }
    }
}

static void process_events(game_t *game)
{
    sfEvent event;

    /* A fullscreen toggle may replace (or lose) the window mid-loop. */
    while (is_running(game) && sfRenderWindow_pollEvent(game->window, &event)) {
        handle_event(game, &event);
    }
    if (is_running(game) && !game->bot.enabled) {
        sfVector2i pixel = sfMouse_getPositionRenderWindow(game->window);

        if (pixel.x != game->pointer.x || pixel.y != game->pointer.y) {
            game->pad.aiming = false; /* The mouse takes over again. */
        }
        game->pointer = pixel;
        if (!game->pad.aiming) {
            game->mouse = sfRenderWindow_mapPixelToCoords(game->window, pixel,
                                                          game->view);
        }
        process_pad(game);
    }
}

/* Plays a blip whenever the cursor enters a new menu widget. */
static void track_hover(game_t *game)
{
    int widget = UI_NO_WIDGET;

    if (game->paused) {
        widget = UI_NO_WIDGET;
    } else if (game->state == STATE_MENU) {
        widget = menu_hovered(game);
    } else if (game->state == STATE_OPTIONS) {
        widget = options_hovered(game);
    } else if (game->state == STATE_CONTROLS) {
        widget = controls_hovered(game);
    } else if (game->state == STATE_SHOP) {
        widget = shop_hovered(game);
    } else if (game->state == STATE_ONLINE) {
        widget = online_hovered(game);
    } else if (game->state == STATE_RANKS) {
        widget = ranks_hovered(game);
    }
    ui_track_hover(game, widget);
}

/* Keeps the title screen alive with harmless fly-bys. */
static void update_ambient(game_t *game, float dt)
{
    static const enemy_type_t visitors[] = {ENEMY_SCOUT,   ENEMY_SCOUT,
                                            ENEMY_DARTER,  ENEMY_SPLITTER,
                                            ENEMY_CLOAKER, ENEMY_GOLD};
    int last = (int)(sizeof(visitors) / sizeof(visitors[0])) - 1;

    game->ambient_timer -= dt;
    if (game->ambient_timer <= 0.0f) {
        game->ambient_timer = AMBIENT_INTERVAL;
        enemy_spawn(game, visitors[rng_int(&game->rng, 0, last)]);
    }
    enemies_update(game, dt);
}

static float world_time_scale(const game_t *game)
{
    if (game->hitstop > 0.0f) {
        return HITSTOP_SCALE;
    }
    if (player_has_effect(&game->player, PICKUP_SLOWMO)) {
        return SLOWMO_SCALE;
    }
    return 1.0f;
}

/* Runs the clock of timed modes; returns true when time is up. */
static bool update_clock(game_t *game, float dt)
{
    float before = game->time_left;

    if (mode_info(game->mode)->time_limit <= 0.0f ||
        game->wave.intro_timer > 0.0f) {
        return false;
    }
    game->time_left -= dt;
    if (game->time_left < LOW_TIME &&
        floorf(before) != floorf(game->time_left)) {
        game_play_sound(game, SFX_TICK, 1.0f);
    }
    return game->time_left <= 0.0f;
}

static void finish_wave(game_t *game)
{
    wave_award_bonus(game);
    pickups_clear(game);
    if (mode_info(game->mode)->shop) {
        set_state(game, STATE_CLEARED);
        return;
    }
    shop_grant_random(game);
    game_next_wave(game);
}

static void update_playing(game_t *game, float dt)
{
    float world_dt = dt * world_time_scale(game);
    bool timed = (mode_info(game->mode)->time_limit > 0.0f);
    bool time_up = update_clock(game, world_dt);

    game->hitstop = math_approach(game->hitstop, 0.0f, dt);
    player_update(game, dt);
    weapons_update(game, dt, world_dt);
    if (net_is_coop(game)) {
        game_swap_seats(game); /* Same again for the partner's gun. */
        player_update_gun(game, dt);
        weapons_update(game, dt, world_dt);
        game_swap_seats(game);
    }
    wave_update(game, world_dt);
    enemies_update(game, world_dt);
    gadgets_update(game, world_dt);
    pickups_update(game, world_dt);
    field_update(&game->field, &game->fx, world_dt);
    if (time_up || (!timed && field_alive_count(&game->field) == 0)) {
        game_end_run(game);
    } else if (wave_is_cleared(game)) {
        finish_wave(game);
    }
}

static void update_state(game_t *game, float dt)
{
    if (net_is_guest(game)) {
        enemies_animate(game, dt); /* The host simulates; we only draw. */
        weapons_animate(game, dt);
        return;
    }
    switch (game->state) {
    case STATE_MENU:
    case STATE_OPTIONS:
    case STATE_CONTROLS:
    case STATE_RECORDS:
    case STATE_ONLINE:
    case STATE_RANKS:
        update_ambient(game, dt);
        break;
    case STATE_PLAYING:
        update_playing(game, dt);
        break;
    case STATE_CLEARED:
        player_update(game, dt);
        field_update(&game->field, &game->fx, dt);
        if (game->state_time > CLEARED_DURATION) {
            set_state(game, STATE_SHOP);
        }
        break;
    case STATE_GAME_OVER:
        enemies_update(game, dt);
        break;
    case STATE_SHOP:
        break;
    }
}

static void update(game_t *game, float dt)
{
    game->time += dt;
    if (game->bot.enabled) {
        bot_update(game, dt);
        if (game->bot.remaining <= 0.0f) {
            game_quit(game);
        }
    }
    track_hover(game);
    achievements_update(game, dt);
    net_update(game, dt, game->real_dt);
    board_update(game, game->real_dt);
    if (game->paused) {
        return;
    }
    game->state_time += dt;
    game->fade = math_approach(game->fade, 0.0f, FADE_SPEED * dt);
    scene_update(&game->scene, dt, game->wave.number);
    fx_update(&game->fx, dt);
    update_state(game, dt);
}

static void render_world(game_t *game)
{
    sfVector2f center = vec2(SCREEN_W * 0.5f, SCREEN_H * 0.5f);
    float zoom = fx_zoom(&game->fx);

    sfView_setCenter(game->view, vec2_add(center, fx_shake_offset(&game->fx)));
    sfView_setSize(game->view, vec2(SCREEN_W * zoom, SCREEN_H * zoom));
    sfRenderWindow_setView(game->window, game->view);
    scene_draw(&game->scene, &game->draw);
    field_draw(&game->field, &game->draw, game->time);
    gadgets_draw(&game->gadgets, &game->draw, game->time);
    enemies_draw(game, &game->draw);
    pickups_draw(game, &game->draw);
    weapons_draw(&game->arsenal, &game->draw);
    weapons_draw(&game->partner.arsenal, &game->draw);
    fx_draw(&game->fx, &game->draw);
    scene_draw_weather(&game->scene, &game->draw);
    draw_flush(&game->draw);
    sfView_setCenter(game->view, center);
    sfView_setSize(game->view, vec2(SCREEN_W, SCREEN_H));
    sfRenderWindow_setView(game->window, game->view);
}

static void render_screen(const game_t *game, draw_t *draw)
{
    switch (game->state) {
    case STATE_MENU:
        menu_draw(game, draw);
        break;
    case STATE_OPTIONS:
        options_draw(game, draw);
        break;
    case STATE_CONTROLS:
        controls_draw(game, draw);
        break;
    case STATE_RECORDS:
        records_draw(game, draw);
        break;
    case STATE_ONLINE:
        online_draw(game, draw);
        break;
    case STATE_RANKS:
        ranks_draw(game, draw);
        break;
    case STATE_SHOP:
        hud_draw(game, draw);
        shop_draw(game, draw);
        break;
    case STATE_GAME_OVER:
        hud_draw(game, draw);
        screens_draw_game_over(game, draw);
        break;
    default:
        hud_draw(game, draw);
        break;
    }
}

static void render_interface(game_t *game)
{
    draw_t *draw = &game->draw;
    sfFloatRect screen = {0.0f, 0.0f, SCREEN_W, SCREEN_H};

    render_screen(game, draw);
    fx_draw_overlay(&game->fx, draw);
    achievements_draw_toasts(game, draw);
    if (game->paused) {
        screens_draw_pause(draw);
    }
    if (game->fade > 0.0f) {
        draw_rect(draw, screen, color_fade(sfBlack, game->fade));
    }
    hud_draw_crosshair(game, draw);
    draw_flush(draw);
}

static void render(game_t *game)
{
    sfRenderWindow_clear(game->window, sfBlack);
    render_world(game);
    render_interface(game);
    sfRenderWindow_display(game->window);
}

/* Hosts or joins a game right away if the command line asked for it. */
static void start_session(game_t *game, const game_options_t *options)
{
    if (options->host_kind < 0 && options->join_address == NULL) {
        return;
    }
    game_open_screen(game, STATE_ONLINE);
    if (options->join_address != NULL) {
        snprintf(game->net.address, sizeof(game->net.address), "%s",
                 options->join_address);
        net_join(game);
    } else {
        net_host(game, (net_kind_t)options->host_kind);
    }
}

/* Loads the certificate asked for on the command line, if any. */
static bool load_certificate(game_t *game, const game_options_t *options)
{
    if (options->certificate_path == NULL && options->key_path == NULL) {
        return true;
    }
    if (options->certificate_path != NULL && options->key_path != NULL) {
        game->certificate =
            tls_context_create(options->certificate_path, options->key_path);
    }
    if (game->certificate == NULL) {
        fprintf(stderr, "cannot load the certificate and its key\n");
    }
    return game->certificate != NULL;
}

game_t *game_create(game_options_t options)
{
    game_t *game = calloc(1, sizeof(*game));
    sfFloatRect world = {0.0f, 0.0f, SCREEN_W, SCREEN_H};

    if (game == NULL) {
        return NULL;
    }
    game->bot.enabled = (options.autoplay_seconds > 0.0f);
    game->bot.remaining = options.autoplay_seconds;
    game->bot.skill = math_clamp(options.autoplay_skill, 0.0f, 1.0f);
    game->bot.first_wave = options.autoplay_wave;
    game->window = open_window(false);
    game->view = sfView_createFromRect(world);
    game->clock = sfClock_create();
    if (game->window == NULL || game->view == NULL || game->clock == NULL ||
        !load_certificate(game, &options)) {
        game_destroy(game);
        return NULL;
    }
    configure_window(game);
    game->audio = audio_create();
    rng_seed(&game->rng, (uint32_t)time(NULL));
    fx_init(&game->fx, game->rng.state);
    scene_init(&game->scene, &game->rng);
    save_load(&game->save);
    game->mouse = vec2(SCREEN_W * 0.5f, SCREEN_H * 0.5f);
    game->hovered_widget = UI_NO_WIDGET;
    pad_reset(&game->pad);
    assist_reset(&game->assist);
    game->state = STATE_GAME_OVER; /* So that the title sets its stage. */
    game_open_screen(game, STATE_MENU);
    game_apply_settings(game);
    net_init(game, options.port);
    board_init(game, options.scores_address, options.scores_port);
    start_session(game, &options);
    return game;
}

bool game_frame(game_t *game)
{
    float dt = sfTime_asSeconds(sfClock_restart(game->clock));

    game->real_dt = dt;
    dt = game->bot.enabled ? BOT_FRAME_TIME
                           : math_clamp(dt, 0.0f, MAX_FRAME_TIME);
    process_events(game);
    if (!is_running(game)) {
        return false;
    }
    update(game, dt);
    render(game);
    return is_running(game);
}

void game_run(game_t *game)
{
    while (game_frame(game)) {
        /* One frame after the other, until the player quits. */
    }
}

void game_destroy(game_t *game)
{
    if (game == NULL) {
        return;
    }
    net_close(game);
    board_close(game);
    tls_context_destroy(game->certificate);
    audio_destroy(game->audio);
    if (game->clock != NULL) {
        sfClock_destroy(game->clock);
    }
    if (game->view != NULL) {
        sfView_destroy(game->view);
    }
    if (game->window != NULL) {
        sfRenderWindow_destroy(game->window);
    }
    free(game);
}
