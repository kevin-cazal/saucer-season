/*
 * main.c - Entry point and command-line parsing.
 */
#include "game.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_BOT_SKILL 0.8f
#define MAX_WAVE          1000.0f
#define MAX_PORT          65535.0f

static void print_usage(const char *program)
{
    printf("Usage: %s [OPTIONS]\n\n"
           "  --autoplay SECONDS [SKILL [WAVE]]\n"
           "          let a bot play for SECONDS of game time, then exit;\n"
           "          SKILL is 0..1, WAVE is the wave its runs start on\n"
           "  --host coop|versus\n"
           "          wait for a second player as soon as the game starts\n"
           "  --join ADDRESS\n"
           "          join the game hosted at ADDRESS\n"
           "  --port PORT\n"
           "          TCP port of online games (default %d)\n"
           "  --cert FILE --key FILE\n"
           "          certificate and private key (PEM): lets pages served\n"
           "          over HTTPS join the games hosted here\n"
           "  --scores ADDRESS\n"
           "          score server of the online leaderboard\n"
           "  --scores-port PORT\n"
           "          TCP port of the score server (default %d)\n"
           "  --help  show this message\n",
           program, NET_DEFAULT_PORT, SCORES_DEFAULT_PORT);
}

#ifdef __EMSCRIPTEN__
#define BROWSER_LINE  256
#define BROWSER_WORDS 16

/* A browser calls the game once per displayed frame instead of looping. */
static void browser_frame(void *context)
{
    game_t *game = context;

    if (!game_frame(game)) {
        emscripten_cancel_main_loop();
        game_destroy(game);
    }
}
#endif

/* Parses a strictly positive finite number; returns false on bad input. */
static bool parse_positive(const char *text, float *value)
{
    char *end = NULL;
    float parsed = strtof(text, &end);

    if (end == text || *end != '\0' || !(parsed > 0.0f) || parsed > 1e9f) {
        return false;
    }
    *value = parsed;
    return true;
}

/* Number of arguments from `argv` that are numbers, at most `limit`. */
static int count_numbers(char **argv, int limit)
{
    float ignored = 0.0f;
    int count = 0;

    while (count < limit && argv[count] != NULL &&
           parse_positive(argv[count], &ignored)) {
        count++;
    }
    return count;
}

/* Parses "--autoplay SECONDS [SKILL [WAVE]]"; returns arguments used or 0. */
static int parse_autoplay(char **argv, game_options_t *options)
{
    int numbers = count_numbers(argv + 1, 3);
    float wave = 1.0f;

    if (numbers == 0) {
        return 0;
    }
    parse_positive(argv[1], &options->autoplay_seconds);
    if (numbers > 1) {
        parse_positive(argv[2], &options->autoplay_skill);
    }
    if (numbers > 2) {
        parse_positive(argv[3], &wave);
    }
    if (wave > MAX_WAVE) {
        return 0;
    }
    options->autoplay_wave = (wave < 1.0f) ? 1 : (int)wave;
    return numbers + 1;
}

/* Parses an online option and its value; returns arguments used or 0. */
static int parse_online(char **argv, game_options_t *options)
{
    bool is_port = (strcmp(argv[0], "--port") == 0);
    float port = 0.0f;

    if (argv[1] == NULL) {
        return 0;
    }
    if (strcmp(argv[0], "--join") == 0) {
        options->join_address = argv[1];
    } else if (strcmp(argv[0], "--scores") == 0) {
        options->scores_address = argv[1];
    } else if (strcmp(argv[0], "--cert") == 0) {
        options->certificate_path = argv[1];
    } else if (strcmp(argv[0], "--key") == 0) {
        options->key_path = argv[1];
    } else if (is_port || strcmp(argv[0], "--scores-port") == 0) {
        if (!parse_positive(argv[1], &port) || port > MAX_PORT) {
            return 0;
        }
        if (is_port) {
            options->port = (unsigned short)port;
        } else {
            options->scores_port = (unsigned short)port;
        }
    } else if (strcmp(argv[0], "--host") == 0) {
        if (strcmp(argv[1], "coop") == 0) {
            options->host_kind = NET_COOP;
        } else if (strcmp(argv[1], "versus") == 0) {
            options->host_kind = NET_VERSUS;
        } else {
            return 0;
        }
    } else {
        return 0;
    }
    return 2;
}

static bool parse_options(int argc, char **argv, game_options_t *options)
{
    int index = 1;

    options->autoplay_seconds = 0.0f;
    options->autoplay_skill = DEFAULT_BOT_SKILL;
    options->autoplay_wave = 1;
    options->host_kind = -1;
    options->join_address = NULL;
    options->port = NET_DEFAULT_PORT;
    options->scores_address = NULL;
    options->certificate_path = NULL;
    options->key_path = NULL;
    options->scores_port = SCORES_DEFAULT_PORT;
    while (index < argc) {
        int used = (strcmp(argv[index], "--autoplay") == 0)
                       ? parse_autoplay(argv + index, options)
                       : parse_online(argv + index, options);

        if (used == 0) {
            return false;
        }
        index += used;
    }
    return true;
}

static int play(int argc, char **argv)
{
    game_options_t options;
    game_t *game = NULL;

    if (!parse_options(argc, argv, &options)) {
        print_usage(argv[0]);
        return (argc == 2 && strcmp(argv[1], "--help") == 0) ? EXIT_SUCCESS
                                                             : EXIT_FAILURE;
    }
    game = game_create(options);
    if (game == NULL) {
        fprintf(stderr, "%s: unable to start the game\n", argv[0]);
        return EXIT_FAILURE;
    }
#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop_arg(browser_frame, game, 0, 1);
#else
    game_run(game);
    game_destroy(game);
#endif
    return EXIT_SUCCESS;
}

#ifdef __EMSCRIPTEN__
/*
 * In a browser the options come from the page (see web/shell.html) as one
 * line of space-separated words, which is split here into an argv.
 */
int main(void)
{
    static char program[] = "saucer-season";
    char line[BROWSER_LINE];
    char *argv[BROWSER_WORDS + 2] = {program, NULL};
    int argc = 1;

    snprintf(line, sizeof(line), "%s",
             emscripten_run_script_string("Module['gameOptions'] || ''"));
    for (char *word = strtok(line, " "); word != NULL && argc <= BROWSER_WORDS;
         word = strtok(NULL, " ")) {
        argv[argc++] = word;
    }
    argv[argc] = NULL;
    return play(argc, argv);
}
#else
int main(int argc, char **argv)
{
    return play(argc, argv);
}
#endif
