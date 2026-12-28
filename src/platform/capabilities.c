#include "platform/capabilities.h"

#include <stdlib.h>
#include <string.h>
#include <strings.h>

/** Returns the value of environment variable `name`, or "" when unset. */
static const char *env_or_empty(const char *name)
{
    const char *value = getenv(name);
    return value ? value : "";
}

/** Reports whether `text` starts with any entry of the NULL-terminated `prefixes`. */
static bool has_prefix(const char *text, const char *const *prefixes)
{
    for (; *prefixes; prefixes++)
        if (strncmp(text, *prefixes, strlen(*prefixes)) == 0)
            return true;
    return false;
}

/** Reports whether the effective character locale is UTF-8. */
static bool locale_is_utf8(void)
{
    static const char *const names[] = {"LC_ALL", "LC_CTYPE", "LANG"};
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
        const char *value = env_or_empty(names[i]);
        if (!*value)
            continue;
        const char *charset = strchr(value, '.');
        charset = charset ? charset + 1 : value;
        return strncasecmp(charset, "utf-8", 5) == 0 || strncasecmp(charset, "utf8", 4) == 0;
    }
    return false;
}

/** Selects the richest color mode that `term` is known to support. */
static ColorMode detect_color(const char *term)
{
    static const char *const mono[] = {"vt", "dumb", "ansi-m", "xterm-mono", "linux-m", NULL};
    static const char *const truecolor[] = {"xterm-kitty", "xterm-ghostty", "alacritty", "foot", "wezterm", NULL};
    const char *colorterm = env_or_empty("COLORTERM");

    if (*env_or_empty("NO_COLOR") || !*term || has_prefix(term, mono))
        return COLOR_MONO;
    if (strcmp(colorterm, "truecolor") == 0 || strcmp(colorterm, "24bit") == 0 ||
        strstr(term, "-direct") || has_prefix(term, truecolor))
        return COLOR_TRUE;
    if (strstr(term, "256color"))
        return COLOR_256;
    return COLOR_16;
}

/**
 * Selects the finest block characters that are safe on `term`. Sextants need a
 * terminal that draws them itself, since few fonts contain them.
 */
static BlockMode detect_blocks(const char *term, bool basic)
{
    static const char *const sextant_terms[] = {"xterm-kitty", "xterm-ghostty", "foot", "wezterm", NULL};
    static const char *const sextant_programs[] = {"ghostty", "WezTerm", NULL};
    if (basic)
        return BLOCKS_HALF;
    if (has_prefix(term, sextant_terms) || has_prefix(env_or_empty("TERM_PROGRAM"), sextant_programs))
        return BLOCKS_SEXTANT;
    return BLOCKS_QUADRANT;
}

Capabilities capabilities_detect(void)
{
    static const char *const basic_terms[] = {"linux", "vt", "ansi", "cons", "dumb", "wsvt", "pccon", NULL};
    const char *term = env_or_empty("TERM");
    bool basic = !*term || has_prefix(term, basic_terms);
    return (Capabilities){
        .color = detect_color(term),
        .blocks = detect_blocks(term, basic),
        .unicode = locale_is_utf8(),
        .extended_protocols = !basic,
        .addressable = *term && strcmp(term, "dumb") != 0,
    };
}
