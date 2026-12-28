#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app/app.h"

/** Prints command line help to `stream`. */
static void print_usage(FILE *stream)
{
    fputs("Usage: turbotty [options]\n"
          "\n"
          "  --color=MODE  auto, mono, 16, 256 or true (default auto)\n"
          "  --blocks=MODE auto, half, quad or sextant (default auto)\n"
          "  --ascii       do not use Unicode block characters\n"
          "  --fps=N       frame rate from 5 to 120\n"
          "  --bell        ring the terminal bell on race events\n"
          "  --version     print the version and exit\n"
          "  --help        print this help and exit\n",
          stream);
}

/** Parses the value of --color into `capabilities`. */
static bool parse_color(const char *value, Capabilities *capabilities)
{
    static const struct {
        const char *name;
        ColorMode mode;
    } modes[] = {{"mono", COLOR_MONO}, {"16", COLOR_16}, {"256", COLOR_256}, {"true", COLOR_TRUE}};
    if (strcmp(value, "auto") == 0)
        return true;
    for (size_t i = 0; i < sizeof modes / sizeof *modes; i++)
        if (strcmp(value, modes[i].name) == 0) {
            capabilities->color = modes[i].mode;
            return true;
        }
    return false;
}

/** Parses the value of --blocks into `capabilities`. */
static bool parse_blocks(const char *value, Capabilities *capabilities)
{
    static const char *const names[] = {"half", "quad", "sextant"};
    if (strcmp(value, "auto") == 0)
        return true;
    for (int i = 0; i < 3; i++)
        if (strcmp(value, names[i]) == 0) {
            capabilities->blocks = (BlockMode)i;
            return true;
        }
    return false;
}

/** Parses the value of --fps into `frame_rate`. */
static bool parse_frame_rate(const char *value, int *frame_rate)
{
    char *end;
    long parsed = strtol(value, &end, 10);
    if (end == value || *end || parsed < 5 || parsed > 120)
        return false;
    *frame_rate = (int)parsed;
    return true;
}

int main(int argc, char **argv)
{
    AppOptions options = {.capabilities = capabilities_detect()};
    for (int i = 1; i < argc; i++) {
        const char *argument = argv[i];
        bool valid = true;
        if (strcmp(argument, "--help") == 0 || strcmp(argument, "-h") == 0) {
            print_usage(stdout);
            return EXIT_SUCCESS;
        } else if (strcmp(argument, "--version") == 0) {
            puts("turbotty " TURBOTTY_VERSION);
            return EXIT_SUCCESS;
        } else if (strcmp(argument, "--ascii") == 0) {
            options.capabilities.unicode = false;
        } else if (strcmp(argument, "--bell") == 0) {
            options.bell = true;
        } else if (strncmp(argument, "--color=", 8) == 0) {
            valid = parse_color(argument + 8, &options.capabilities);
        } else if (strncmp(argument, "--blocks=", 9) == 0) {
            valid = parse_blocks(argument + 9, &options.capabilities);
        } else if (strncmp(argument, "--fps=", 6) == 0) {
            valid = parse_frame_rate(argument + 6, &options.frame_rate);
        } else {
            valid = false;
        }
        if (!valid) {
            fprintf(stderr, "turbotty: invalid option '%s'\n\n", argument);
            print_usage(stderr);
            return EXIT_FAILURE;
        }
    }
    if (!options.capabilities.addressable) {
        fputs("turbotty: this terminal cannot position the cursor (check TERM)\n", stderr);
        return EXIT_FAILURE;
    }
    return app_run(&options);
}
