/*
 * save.c - Persistent records, achievements, lifetime stats and settings.
 */
#include "save.h"

#include <stdio.h>
#include <string.h>

#define SAVE_PATH      "saucer_season.sav"
#define SAVE_MAGIC     "SAUCER-SEASON-4"
#define NAMED_MAGIC    "SAUCER-SEASON-3" /* Same, without the controller. */
#define OLD_MAGIC      "SAUCER-SEASON-2" /* And without the name. */
#define DEFAULT_NAME   "PLAYER"
#define DEFAULT_VOLUME 7

/* Number of integers in the file after the magic word. */
#define OLD_VALUES  (MODE_SOLO_COUNT * 2 + 9)
#define SAVE_VALUES (OLD_VALUES + PAD_ACTION_COUNT + 2)

static void set_defaults(save_t *save)
{
    memset(save, 0, sizeof(*save));
    save->settings.volume = DEFAULT_VOLUME;
    save->settings.music = true;
    save->settings.shake = true;
    pad_set_defaults(&save->settings.pad);
    snprintf(save->name, sizeof(save->name), "%s", DEFAULT_NAME);
}

/* Flattens the save into the order used by the file. */
static void pack(const save_t *save, long values[SAVE_VALUES])
{
    int next = 0;

    for (int mode = 0; mode < MODE_SOLO_COUNT; mode++) {
        values[next++] = save->high_scores[mode];
        values[next++] = save->best_waves[mode];
    }
    values[next++] = (long)save->achievements;
    values[next++] = save->total_kills;
    values[next++] = save->total_runs;
    values[next++] = save->total_saved;
    values[next++] = save->total_bosses;
    values[next++] = save->settings.volume;
    values[next++] = save->settings.music;
    values[next++] = save->settings.shake;
    values[next++] = save->settings.fullscreen;
    for (int i = 0; i < PAD_ACTION_COUNT; i++) {
        values[next++] = save->settings.pad.buttons[i];
    }
    values[next++] = save->settings.pad.speed;
    values[next] = save->settings.pad.assist;
}

static void unpack(save_t *save, const long values[SAVE_VALUES])
{
    int next = 0;

    for (int mode = 0; mode < MODE_SOLO_COUNT; mode++) {
        save->high_scores[mode] = (int)values[next++];
        save->best_waves[mode] = (int)values[next++];
    }
    save->achievements = (unsigned)values[next++];
    save->total_kills = (int)values[next++];
    save->total_runs = (int)values[next++];
    save->total_saved = (int)values[next++];
    save->total_bosses = (int)values[next++];
    save->settings.volume = (int)values[next++];
    save->settings.music = (values[next++] != 0);
    save->settings.shake = (values[next++] != 0);
    save->settings.fullscreen = (values[next++] != 0);
    for (int i = 0; i < PAD_ACTION_COUNT; i++) {
        save->settings.pad.buttons[i] = (int)values[next++];
    }
    save->settings.pad.speed = (int)values[next++];
    save->settings.pad.assist = (values[next] != 0);
    if (!pad_binds_are_valid(&save->settings.pad)) {
        pad_set_defaults(&save->settings.pad);
    }
}

/*
 * Reads every value; rejects truncated files and out-of-range numbers.
 * `values` already holds the defaults: older files have fewer values.
 */
static bool read_values(FILE *file, long values[SAVE_VALUES],
                        char name[SCORES_NAME_LENGTH])
{
    char magic[sizeof(SAVE_MAGIC)] = "";
    bool current = false;
    bool has_name = false;

    if (fscanf(file, "%15s", magic) != 1) {
        return false;
    }
    current = (strcmp(magic, SAVE_MAGIC) == 0);
    has_name = current || strcmp(magic, NAMED_MAGIC) == 0;
    if (!has_name && strcmp(magic, OLD_MAGIC) != 0) {
        return false;
    }
    for (int i = 0; i < (current ? SAVE_VALUES : OLD_VALUES); i++) {
        if (fscanf(file, "%ld", &values[i]) != 1 || values[i] < 0 ||
            values[i] > 2000000000L) {
            return false;
        }
    }
    if (has_name &&
        (fscanf(file, "%12s", name) != 1 || !scores_name_is_valid(name))) {
        return false;
    }
    return values[MODE_SOLO_COUNT * 2 + 5] <= SETTINGS_MAX_VOLUME;
}

void save_load(save_t *save)
{
    FILE *file = fopen(SAVE_PATH, "r");
    long values[SAVE_VALUES];
    char name[SCORES_NAME_LENGTH] = DEFAULT_NAME;

    set_defaults(save);
    if (file == NULL) {
        return;
    }
    pack(save, values);
    if (read_values(file, values, name)) {
        unpack(save, values);
        snprintf(save->name, sizeof(save->name), "%s", name);
    }
    fclose(file);
}

bool save_store(const save_t *save)
{
    FILE *file = fopen(SAVE_PATH, "w");
    long values[SAVE_VALUES];
    bool written = false;

    if (file == NULL) {
        return false;
    }
    pack(save, values);
    written = fprintf(file, "%s", SAVE_MAGIC) > 0;
    for (int i = 0; i < SAVE_VALUES; i++) {
        written = written && fprintf(file, " %ld", values[i]) > 0;
    }
    written = written && scores_name_is_valid(save->name) &&
              fprintf(file, " %s\n", save->name) > 0;
    return (fclose(file) == 0) && written;
}
