#include "ccat.h"

#include <stdio.h>
#include <string.h>

static const ThemeDef themes[] = {
    {
        .name = "default",
        .c_keyword = 0xC678DD, .c_type = 0xE5C07B, .c_constant = 0xD19A66,
        .c_string = 0x98C379, .c_escape = 0x56B6C2, .c_comment = 0x7F848E,
        .c_number = 0xD19A66, .c_preproc = 0xE06C75, .c_function = 0x61AFEF,
        .c_operator = 0x56B6C2, .c_punct = 0xABB2BF, .c_lineno = 0x5C6370,
        .italic_comments = true,
    },
    {
        .name = "monokai",
        .c_keyword = 0xF92672, .c_type = 0x66D9EF, .c_constant = 0xAE81FF,
        .c_string = 0xE6DB74, .c_escape = 0xAE81FF, .c_comment = 0x75715E,
        .c_number = 0xAE81FF, .c_preproc = 0xF92672, .c_function = 0xA6E22E,
        .c_operator = 0xF92672, .c_punct = 0xF8F8F2, .c_lineno = 0x75715E,
        .italic_comments = true, .italic_types = true,
    },
    {
        .name = "dracula",
        .c_keyword = 0xFF79C6, .c_type = 0x8BE9FD, .c_constant = 0xBD93F9,
        .c_string = 0xF1FA8C, .c_escape = 0xFF79C6, .c_comment = 0x6272A4,
        .c_number = 0xBD93F9, .c_preproc = 0xFF79C6, .c_function = 0x50FA7B,
        .c_operator = 0xFF79C6, .c_punct = 0xF8F8F2, .c_lineno = 0x6272A4,
        .italic_comments = true, .italic_types = true,
    },
    {
        .name = "gruvbox",
        .c_keyword = 0xFB4934, .c_type = 0xFABD2F, .c_constant = 0xD3869B,
        .c_string = 0xB8BB26, .c_escape = 0x8EC07C, .c_comment = 0x928374,
        .c_number = 0xD3869B, .c_preproc = 0xFB4934, .c_function = 0x8EC07C,
        .c_operator = 0xFE8019, .c_punct = 0xEBDBB2, .c_lineno = 0x928374,
        .italic_comments = true,
    },
    {
        .name = "nord",
        .c_keyword = 0xB48EAD, .c_type = 0x8FBCBB, .c_constant = 0x81A1C1,
        .c_string = 0xA3BE8C, .c_escape = 0x88C0D0, .c_comment = 0x616E88,
        .c_number = 0xB48EAD, .c_preproc = 0xB48EAD, .c_function = 0x88C0D0,
        .c_operator = 0x81A1C1, .c_punct = 0xD8DEE9, .c_lineno = 0x4C566A,
        .italic_comments = true,
    },
    {
        .name = "solarized-dark",
        .c_keyword = 0x859900, .c_type = 0xB58900, .c_constant = 0xCB4B16,
        .c_string = 0x2AA198, .c_escape = 0xCB4B16, .c_comment = 0x586E75,
        .c_number = 0xD33682, .c_preproc = 0x859900, .c_function = 0x268BD2,
        .c_operator = 0x859900, .c_punct = 0x839496, .c_lineno = 0x586E75,
        .italic_comments = true,
    },
    {
        .name = "solarized-light",
        .c_keyword = 0x859900, .c_type = 0xB58900, .c_constant = 0xCB4B16,
        .c_string = 0x2AA198, .c_escape = 0xCB4B16, .c_comment = 0x93A1A1,
        .c_number = 0xD33682, .c_preproc = 0x859900, .c_function = 0x268BD2,
        .c_operator = 0x859900, .c_punct = 0x586E75, .c_lineno = 0x93A1A1,
        .italic_comments = true,
    },
    {
        .name = "github",
        .c_keyword = 0xCF222E, .c_type = 0x953800, .c_constant = 0x0550AE,
        .c_string = 0x0A3069, .c_escape = 0x0550AE, .c_comment = 0x6E7781,
        .c_number = 0x0550AE, .c_preproc = 0xCF222E, .c_function = 0x8250DF,
        .c_operator = 0xCF222E, .c_punct = 0x24292F, .c_lineno = 0x8C959F,
        .italic_comments = true,
    },
    {
        .name = "catppuccin",
        .c_keyword = 0xCBA6F7, .c_type = 0xF9E2AF, .c_constant = 0xF38BA8,
        .c_string = 0xA6E3A1, .c_escape = 0x89DCEB, .c_comment = 0x6C7086,
        .c_number = 0xFAB387, .c_preproc = 0xF38BA8, .c_function = 0x89B4FA,
        .c_operator = 0x89DCEB, .c_punct = 0xCDD6F4, .c_lineno = 0x6C7086,
        .italic_comments = true,
    },
    {
        .name = "minimal",
        .c_keyword = 0xB4B4DC, .c_type = 0xC8C8A0, .c_constant = 0xC0A080,
        .c_string = 0xA0C0A0, .c_escape = 0xA0C0C0, .c_comment = 0x808080,
        .c_number = 0xC0A080, .c_preproc = 0xC8A0A0, .c_function = 0xA0B8D0,
        .c_operator = 0xA0A0A0, .c_punct = 0xB0B0B0, .c_lineno = 0x707070,
        .italic_comments = true,
    },
};

#define NTHEMES ((int)(sizeof themes / sizeof themes[0]))

const ThemeDef *theme_find(const char *name) {
    if (!name) return NULL;
    if (strcmp(name, "ccat") == 0 || strcmp(name, "one-dark") == 0) name = "default";
    for (int i = 0; i < NTHEMES; i++) {
        if (strcmp(themes[i].name, name) == 0) return &themes[i];
    }
    return NULL;
}

void theme_list(void) {
    for (int i = 0; i < NTHEMES; i++) {
        printf("%s\n", themes[i].name);
    }
}

static int rgb_to_256(int r, int g, int b) {
    if (r == g && g == b) {
        if (r < 8) return 16;
        if (r > 248) return 231;
        int k = (r - 8 + 5) / 10;
        if (k > 23) k = 23;
        return 232 + k;
    }
    int ri = r < 48 ? 0 : (r < 115 ? 1 : (r - 35) / 40);
    int gi = g < 48 ? 0 : (g < 115 ? 1 : (g - 35) / 40);
    int bi = b < 48 ? 0 : (b < 115 ? 1 : (b - 35) / 40);
    if (ri > 5) ri = 5;
    if (gi > 5) gi = 5;
    if (bi > 5) bi = 5;
    return 16 + 36 * ri + 6 * gi + bi;
}

static size_t build_sgr(char *dst, size_t cap, uint32_t rgb, bool bold, bool italic, bool dim, bool ansi256) {
    int r = (int)((rgb >> 16) & 0xFF);
    int g = (int)((rgb >> 8) & 0xFF);
    int b = (int)(rgb & 0xFF);
    char attr[16];
    size_t k = 0;
    if (bold) { attr[k++] = '1'; attr[k++] = ';'; }
    if (italic) { attr[k++] = '3'; attr[k++] = ';'; }
    if (dim) { attr[k++] = '2'; attr[k++] = ';'; }
    attr[k] = '\0';
    int n;
    if (ansi256) {
        n = snprintf(dst, cap, "\x1b[0;%s38;5;%dm", attr, rgb_to_256(r, g, b));
    } else {
        n = snprintf(dst, cap, "\x1b[0;%s38;2;%d;%d;%dm", attr, r, g, b);
    }
    return n > 0 ? (size_t)n : 0;
}

void theme_build(Theme *t, const ThemeDef *d, bool ansi256, bool color) {
    memset(t, 0, sizeof *t);
    t->def = d;
    t->color = color;
    memcpy(t->sgr[TOK_PLAIN], "\x1b[0m", 5);
    t->sgr_len[TOK_PLAIN] = 4;
    if (!color) return;

    t->sgr_len[TOK_KEYWORD] = (unsigned char)build_sgr(t->sgr[TOK_KEYWORD], sizeof t->sgr[0], d->c_keyword, d->bold_keywords, false, false, ansi256);
    t->sgr_len[TOK_TYPE] = (unsigned char)build_sgr(t->sgr[TOK_TYPE], sizeof t->sgr[0], d->c_type, false, d->italic_types, false, ansi256);
    t->sgr_len[TOK_CONSTANT] = (unsigned char)build_sgr(t->sgr[TOK_CONSTANT], sizeof t->sgr[0], d->c_constant, false, false, false, ansi256);
    t->sgr_len[TOK_STRING] = (unsigned char)build_sgr(t->sgr[TOK_STRING], sizeof t->sgr[0], d->c_string, false, false, false, ansi256);
    t->sgr_len[TOK_ESCAPE] = (unsigned char)build_sgr(t->sgr[TOK_ESCAPE], sizeof t->sgr[0], d->c_escape, false, false, false, ansi256);
    t->sgr_len[TOK_COMMENT] = (unsigned char)build_sgr(t->sgr[TOK_COMMENT], sizeof t->sgr[0], d->c_comment, false, d->italic_comments, false, ansi256);
    t->sgr_len[TOK_NUMBER] = (unsigned char)build_sgr(t->sgr[TOK_NUMBER], sizeof t->sgr[0], d->c_number, false, false, false, ansi256);
    t->sgr_len[TOK_PREPROC] = (unsigned char)build_sgr(t->sgr[TOK_PREPROC], sizeof t->sgr[0], d->c_preproc, false, false, false, ansi256);
    t->sgr_len[TOK_FUNCTION] = (unsigned char)build_sgr(t->sgr[TOK_FUNCTION], sizeof t->sgr[0], d->c_function, false, false, false, ansi256);
    t->sgr_len[TOK_OPERATOR] = (unsigned char)build_sgr(t->sgr[TOK_OPERATOR], sizeof t->sgr[0], d->c_operator, false, false, false, ansi256);
    t->sgr_len[TOK_PUNCT] = (unsigned char)build_sgr(t->sgr[TOK_PUNCT], sizeof t->sgr[0], d->c_punct, false, false, false, ansi256);
    t->sgr_len[TOK_LINENO] = (unsigned char)build_sgr(t->sgr[TOK_LINENO], sizeof t->sgr[0], d->c_lineno, false, false, true, ansi256);
}
