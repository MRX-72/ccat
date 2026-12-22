#include "ccat.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

const char *ccat_prog = "ccat";

static void sigbus_handler(int sig) {
    (void)sig;
    const char *p = ccat_prog;
    size_t n = 0;
    while (p[n]) n++;
    (void)!write(STDERR_FILENO, p, n);
    static const char msg[] = ": input file changed while reading\n";
    (void)!write(STDERR_FILENO, msg, sizeof msg - 1);
    _exit(1);
}

static void print_help(const char *prog) {
    printf(
        "Usage: %s [OPTION]... [FILE]...\n"
        "Concatenate FILE(s) to standard output with syntax highlighting.\n"
        "With no FILE, or when FILE is -, read standard input.\n"
        "\n"
        "  -A, --show-all           equivalent to -vET\n"
        "  -b, --number-nonblank    number nonempty output lines, overrides -n\n"
        "  -e                       equivalent to -vE\n"
        "  -E, --show-ends          display $ or ^M$ at end of each line\n"
        "  -n, --number             number all output lines\n"
        "  -s, --squeeze-blank      suppress repeated empty output lines\n"
        "  -t                       equivalent to -vT\n"
        "  -T, --show-tabs          display TAB characters as ^I\n"
        "  -u                       (ignored)\n"
        "  -v, --show-nonprinting   use ^ and M- notation, except for LFD and TAB\n"
        "\n"
        "      --color[=WHEN]       colorize output: auto (default), always, never\n"
        "      --no-color           same as --color=never\n"
        "      --theme NAME         highlight theme (default: ccat, or $CCAT_THEME)\n"
        "      --ansi256            use 256-color escapes instead of 24-bit\n"
        "      --lang NAME          force language (use 'none' to disable)\n"
        "      --list-themes        list available themes\n"
        "      --list-langs         list available languages\n"
        "      --help               display this help and exit\n"
        "      --version            output version information and exit\n",
        prog);
}

enum {
    OPT_COLOR = 256,
    OPT_NO_COLOR,
    OPT_THEME,
    OPT_ANSI256,
    OPT_LANG,
    OPT_LIST_THEMES,
    OPT_LIST_LANGS,
    OPT_HELP,
    OPT_VERSION
};

typedef struct {
    const char *name;
    int id;
    int arg; /* 0 none, 1 required, 2 optional (only with '=') */
} LongOpt;

static const LongOpt long_opts[] = {
    {"show-all", 'A', 0},
    {"number-nonblank", 'b', 0},
    {"show-ends", 'E', 0},
    {"number", 'n', 0},
    {"squeeze-blank", 's', 0},
    {"show-tabs", 'T', 0},
    {"show-nonprinting", 'v', 0},
    {"color", OPT_COLOR, 2},
    {"no-color", OPT_NO_COLOR, 0},
    {"theme", OPT_THEME, 1},
    {"ansi256", OPT_ANSI256, 0},
    {"lang", OPT_LANG, 1},
    {"language", OPT_LANG, 1},
    {"list-themes", OPT_LIST_THEMES, 0},
    {"list-langs", OPT_LIST_LANGS, 0},
    {"help", OPT_HELP, 0},
    {"version", OPT_VERSION, 0},
    {NULL, 0, 0}
};

static const LongOpt *match_long(const char *body, size_t nlen, bool *ambiguous) {
    const LongOpt *found = NULL;
    int matches = 0;
    *ambiguous = false;
    for (int i = 0; long_opts[i].name; i++) {
        size_t len = strlen(long_opts[i].name);
        if (len == nlen && memcmp(long_opts[i].name, body, nlen) == 0) {
            return &long_opts[i];
        }
        if (nlen > 0 && nlen < len && memcmp(long_opts[i].name, body, nlen) == 0) {
            found = &long_opts[i];
            matches++;
        }
    }
    if (matches == 1) return found;
    if (matches > 1) *ambiguous = true;
    return NULL;
}

static void apply_flag(Options *opt, int c) {
    switch (c) {
        case 'A':
            opt->show_nonprinting = opt->show_ends = opt->show_tabs = true;
            break;
        case 'b':
            opt->number = true;
            opt->number_nonblank = true;
            break;
        case 'e':
            opt->show_nonprinting = true;
            opt->show_ends = true;
            break;
        case 'E':
            opt->show_ends = true;
            break;
        case 'n':
            opt->number = true;
            break;
        case 's':
            opt->squeeze_blank = true;
            break;
        case 't':
            opt->show_nonprinting = true;
            opt->show_tabs = true;
            break;
        case 'T':
            opt->show_tabs = true;
            break;
        case 'u':
            break;
        case 'v':
            opt->show_nonprinting = true;
            break;
        default:
            break;
    }
}

int main(int argc, char **argv) {
    if (argc > 0 && argv[0] && argv[0][0]) {
        const char *slash = strrchr(argv[0], '/');
        ccat_prog = slash ? slash + 1 : argv[0];
        if (!*ccat_prog) ccat_prog = "ccat";
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = sigbus_handler;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGBUS, &sa, NULL);

    Options opt;
    memset(&opt, 0, sizeof opt);
    int color_mode = 0; /* 0 auto, 1 always, 2 never */

    const char **files = calloc((size_t)argc + 1, sizeof *files);
    if (!files) {
        fprintf(stderr, "%s: out of memory\n", ccat_prog);
        return 1;
    }
    int nfiles = 0;
    bool options_done = false;
    bool posixly_correct = getenv("POSIXLY_CORRECT") != NULL;

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];

        if (options_done) {
            files[nfiles++] = arg;
            continue;
        }
        if (strcmp(arg, "--") == 0) {
            options_done = true;
            continue;
        }
        if (arg[0] == '-' && arg[1] == '-' && arg[2] != '\0') {
            const char *body = arg + 2;
            const char *eq = strchr(body, '=');
            size_t nlen = eq ? (size_t)(eq - body) : strlen(body);
            const char *val = eq ? eq + 1 : NULL;
            bool ambiguous = false;
            const LongOpt *lo = match_long(body, nlen, &ambiguous);
            if (!lo) {
                if (ambiguous) {
                    fprintf(stderr, "%s: option '%s' is ambiguous\n", ccat_prog, arg);
                } else {
                    fprintf(stderr, "%s: unrecognized option '%s'\n", ccat_prog, arg);
                }
                fprintf(stderr, "Try '%s --help' for more information.\n", ccat_prog);
                free(files);
                return 1;
            }
            if (lo->arg == 0 && val) {
                fprintf(stderr, "%s: option '--%s' doesn't allow an argument\n",
                        ccat_prog, lo->name);
                free(files);
                return 1;
            }
            if (lo->arg == 1 && !val) {
                if (i + 1 >= argc) {
                    fprintf(stderr, "%s: option '--%s' requires an argument\n",
                            ccat_prog, lo->name);
                    free(files);
                    return 1;
                }
                val = argv[++i];
            }
            switch (lo->id) {
                case 'A': case 'b': case 'e': case 'E': case 'n':
                case 's': case 't': case 'T': case 'u': case 'v':
                    apply_flag(&opt, lo->id);
                    break;
                case OPT_HELP:
                    print_help(ccat_prog);
                    free(files);
                    return 0;
                case OPT_VERSION:
                    printf("%s %s\n", ccat_prog, CCAT_VERSION);
                    free(files);
                    return 0;
                case OPT_LIST_THEMES:
                    theme_list();
                    free(files);
                    return 0;
                case OPT_LIST_LANGS:
                    lang_list();
                    free(files);
                    return 0;
                case OPT_ANSI256:
                    opt.ansi256 = true;
                    break;
                case OPT_NO_COLOR:
                    color_mode = 2;
                    break;
                case OPT_COLOR:
                    if (!val || strcmp(val, "always") == 0) color_mode = 1;
                    else if (strcmp(val, "never") == 0) color_mode = 2;
                    else if (strcmp(val, "auto") == 0) color_mode = 0;
                    else {
                        fprintf(stderr, "%s: invalid color mode '%s'\n", ccat_prog, val);
                        free(files);
                        return 1;
                    }
                    break;
                case OPT_THEME:
                    opt.theme_name = val;
                    break;
                case OPT_LANG:
                    opt.lang_name = val;
                    break;
                default:
                    break;
            }
            continue;
        }
        if (arg[0] == '-' && arg[1] != '\0') {
            for (const char *p = arg + 1; *p; p++) {
                switch (*p) {
                    case 'A': case 'b': case 'e': case 'E': case 'n':
                    case 's': case 't': case 'T': case 'u': case 'v':
                        apply_flag(&opt, *p);
                        break;
                    case 'h':
                        print_help(ccat_prog);
                        free(files);
                        return 0;
                    case 'V':
                        printf("%s %s\n", ccat_prog, CCAT_VERSION);
                        free(files);
                        return 0;
                    default:
                        fprintf(stderr, "%s: invalid option -- '%c'\n", ccat_prog, *p);
                        fprintf(stderr, "Try '%s --help' for more information.\n", ccat_prog);
                        free(files);
                        return 1;
                }
            }
            continue;
        }
        files[nfiles++] = arg;
        if (posixly_correct) options_done = true;
    }

    if (nfiles == 0) files[nfiles++] = "-";

    const char *tname = opt.theme_name ? opt.theme_name : getenv("CCAT_THEME");
    if (!tname || !*tname) tname = "default";
    const ThemeDef *td = theme_find(tname);
    if (!td) {
        fprintf(stderr, "%s: unknown theme '%s' (try --list-themes)\n", ccat_prog, tname);
        free(files);
        return 1;
    }

    if (opt.lang_name) {
        const char *ln = opt.lang_name;
        if (strcmp(ln, "none") != 0 && strcmp(ln, "plain") != 0 && strcmp(ln, "text") != 0 &&
            !lang_by_name(ln)) {
            fprintf(stderr, "%s: unknown language '%s' (try --list-langs)\n", ccat_prog, ln);
            free(files);
            return 1;
        }
    }

    const char *no_color = getenv("NO_COLOR");
    if (color_mode == 1) opt.color = true;
    else if (color_mode == 0) opt.color = isatty(STDOUT_FILENO) && !(no_color && *no_color);
    else opt.color = false;

    Theme theme;
    theme_build(&theme, td, opt.ansi256, opt.color);

    Writer writer;
    if (!writer_init(&writer, STDOUT_FILENO)) {
        fprintf(stderr, "%s: out of memory\n", ccat_prog);
        free(files);
        return 1;
    }

    StreamState ss;
    stream_init(&ss, &opt, &theme, &writer);

    int status = 0;
    for (int i = 0; i < nfiles; i++) {
        if (stream_file(&ss, files[i]) != 0) status = 1;
        if (writer.err) {
            status = 1;
            break;
        }
    }
    stream_finish(&ss);
    writer_flush(&writer);
    if (writer.err) {
        fprintf(stderr, "%s: write error: %s\n", ccat_prog, strerror(writer.err));
        status = 1;
    }

    stream_free(&ss);
    writer_free(&writer);
    free(files);
    return status;
}
