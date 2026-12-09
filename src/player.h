/*
 * player.h - The player's gun, score, combo, upgrades and active effects.
 */
#ifndef SS_PLAYER_H
#define SS_PLAYER_H

#include "pickup.h"

typedef enum {
    UPGRADE_CLIP,
    UPGRADE_RELOAD,
    UPGRADE_BLAST,
    UPGRADE_DAMAGE,
    UPGRADE_CRIT,       /* Chance of a triple-damage shot. */
    UPGRADE_AUTOLOADER, /* Killing shots may give their shell back. */
    UPGRADE_ARC,        /* Kills may zap the nearest saucer. */
    UPGRADE_GUARD,      /* Misses forgiven per wave before the combo breaks. */
    UPGRADE_FRENZY,     /* Raises the combo multiplier cap. */
    UPGRADE_CAPACITOR,  /* Thunder charges faster. */
    UPGRADE_STORM,      /* Thunder strikes more saucers, harder. */
    UPGRADE_DYNAMO,     /* Waves start with some thunder charge. */
    UPGRADE_LUCK,
    UPGRADE_FUSE,      /* Timed power-ups last longer. */
    UPGRADE_MAGNET,    /* More scrap per kill. */
    UPGRADE_SAVINGS,   /* Interest on unspent scrap after each wave. */
    UPGRADE_SCARECROW, /* Tractor beams lift pumpkins more slowly. */
    UPGRADE_REPLANT,
    UPGRADE_COUNT,
} upgrade_t;

typedef struct {
    int score;
    int scrap; /* Currency spent in the shop. */
    int ammo;
    int combo; /* Consecutive shots that hit something. */
    int best_combo;
    int shots;
    int hits;
    int kills;
    int rescues; /* Pumpkins saved from a tractor beam this run. */
    int wave_shots;
    int wave_hits;
    int guard_left;     /* Forgiven misses left this wave. */
    float thunder;      /* Thunder charge, 0..1. */
    float reload_timer; /* Seconds left; 0 when the gun is ready. */
    float recoil;       /* 1 right after a shot, fades to 0. */
    float hit_marker;   /* 1 right after a hit, fades to 0. */
    float score_pulse;  /* 1 right after scoring, fades to 0. */
    float shown_score;  /* Score as displayed, rolling toward `score`. */
    float effects[PICKUP_TYPE_COUNT]; /* Seconds left per timed effect. */
    int upgrades[UPGRADE_COUNT];      /* Level bought per upgrade. */
    bool licensed; /* Arms License bought: the armory is open. */
} player_t;

void player_reset(player_t *player);
void player_update(game_t *game, float dt);

/* Updates only the gun in hand: recoil, hit marker, reload. */
void player_update_gun(game_t *game, float dt);

/* Resets the per-wave counters and applies the wave-start upgrades. */
void player_begin_wave(player_t *player);

/*
 * Fires the weapon in hand at the crosshair. The blaster starts reloading
 * when its clip is empty.
 */
void player_shoot(game_t *game);
void player_reload(game_t *game);

/*
 * Counts a shot that hit `hits` hostile targets: accuracy, combo, callouts.
 * A `forgiving` shot (rapid fire) is simply ignored when it misses.
 */
void player_note_shot(game_t *game, int hits, bool forgiving);

/* Unleashes chain lightning on nearby saucers if the charge is full. */
void player_use_thunder(game_t *game);

/* Adds `score` (scaled by combo and mode) with a popup at `position`. */
void player_add_score(game_t *game, int score, sfVector2f position);

/* Grants everything a kill is worth: score, scrap, thunder charge. */
void player_reward(game_t *game, int score, int scrap, sfVector2f position);

/* Punishes hitting a friendly target. */
void player_penalize(game_t *game, sfVector2f position);

/* Reacts to a pumpkin lost at `position`; `text` names the cause. */
void player_lose_pumpkin(game_t *game, sfVector2f position, const char *text);

/* Records a pumpkin rescued from a tractor beam. */
void player_note_rescue(game_t *game);

int player_clip_size(const player_t *player);
float player_reload_time(const player_t *player);
float player_blast_radius(const player_t *player);
int player_damage(const player_t *player);
int player_multiplier(const player_t *player);
int player_max_multiplier(const player_t *player);
float player_drop_chance(const player_t *player);
bool player_has_effect(const player_t *player, pickup_type_t type);

/* Factor applied to the duration of timed power-ups (1 or more). */
float player_effect_scale(const player_t *player);

/* Factor applied to the speed of tractor beams (1 or less). */
float player_beam_scale(const player_t *player);

/* Scrap earned as interest on the current savings. */
int player_interest(const player_t *player);

/* Hit ratio of the current wave, in percent. */
int player_wave_accuracy(const player_t *player);

#endif /* SS_PLAYER_H */
