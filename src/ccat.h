#ifndef CCAT_H
#define CCAT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define CCAT_VERSION "0.4.0"

extern const char *ccat_prog;
#define WRITER_BUF_SIZE 262144

#if defined(__GNUC__) || defined(__clang__)
#define CCAT_INLINE inline __attribute__((always_inline))
#else
#define CCAT_INLINE inline
#endif

typedef enum {
    TOK_PLAIN = 0,
    TOK_KEYWORD,
    TOK_TYPE,
    TOK_CONSTANT,
    TOK_STRING,
    TOK_ESCAPE,
    TOK_COMMENT,
    TOK_NUMBER,
    TOK_PREPROC,
    TOK_FUNCTION,
    TOK_OPERATOR,
    TOK_PUNCT,
    TOK_LINENO,
    TOK_COUNT
} TokenKind;

typedef struct {
    const char *name;
    uint32_t c_keyword, c_type, c_constant, c_string, c_escape, c_comment;
    uint32_t c_number, c_preproc, c_function, c_operator, c_punct, c_lineno;
    bool italic_comments;
    bool italic_types;
    bool bold_keywords;
} ThemeDef;

typedef struct {
    const ThemeDef *def;
    char sgr[TOK_COUNT][40];
    unsigned char sgr_len[TOK_COUNT];
    bool color;
} Theme;

typedef enum {
    LM_GENERIC = 0,
    LM_MARKUP,
    LM_MARKDOWN
} LangMode;

typedef struct {
    const char *word;
    uint16_t len;
    uint8_t kind;
} KwSlot;

typedef struct LangDef {
    const char *name;
    LangMode mode;
    const char *exts[16];
    const char *files[8];
    const char *shebangs[6];
    const char *line_comment;
    const char *block_start;
    const char *block_end;
    const char *const *keywords;
    const char *const *types;
    const char *const *constants;
    bool nested_block;
    bool triple_quotes;
    bool backtick_string;
    bool backtick_raw;
    bool double_quotes_only;
    bool single_raw;
    bool multiline_quotes;
    bool hash_preproc;
    bool dollar_var;
    bool css;
    bool yaml_key;
    bool toml_key;
    bool make;
    bool ci_keywords;
    bool rust_lifetime;
    KwSlot *kw;
    size_t kw_cap;
    uint64_t kw_filter[8];
} LangDef;

typedef struct {
    bool number;
    bool number_nonblank;
    bool squeeze_blank;
    bool show_ends;
    bool show_tabs;
    bool show_nonprinting;
    bool ansi256;
    bool color;
    const char *theme_name;
    const char *lang_name;
} Options;

static CCAT_INLINE uint32_t kw_hash(unsigned char first, unsigned char last, size_t len) {
    uint32_t x = (uint32_t)first | ((uint32_t)last << 8) | ((uint32_t)len << 16);
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    return x;
}

static CCAT_INLINE uint32_t kw_idx1(uint32_t h) { return h & 255u; }

static CCAT_INLINE uint32_t kw_idx2(uint32_t h) { return (h >> 8) & 255u; }

/* Small-copy helper: avoids memcpy calls for the common 1..31 byte case. */
static CCAT_INLINE void ccat_copy8(unsigned char *dst, const unsigned char *src) {
    uint64_t v;
    memcpy(&v, src, 8);
    memcpy(dst, &v, 8);
}

static CCAT_INLINE void ccat_copy4(unsigned char *dst, const unsigned char *src) {
    uint32_t v;
    memcpy(&v, src, 4);
    memcpy(dst, &v, 4);
}

static CCAT_INLINE void ccat_copy(unsigned char *dst, const unsigned char *src, size_t n) {
    if (n == 0) return;
    if (n <= 8) {
        if (n >= 4) {
            ccat_copy4(dst, src);
            ccat_copy4(dst + n - 4, src + n - 4);
        } else if (n >= 2) {
            dst[0] = src[0];
            dst[1] = src[1];
            dst[n - 1] = src[n - 1];
            if (n == 3) dst[2] = src[2];
        } else {
            dst[0] = src[0];
        }
        return;
    }
    if (n <= 16) {
        ccat_copy8(dst, src);
        ccat_copy8(dst + n - 8, src + n - 8);
        return;
    }
    if (n <= 32) {
        ccat_copy8(dst, src);
        ccat_copy8(dst + 8, src + 8);
        ccat_copy8(dst + n - 16, src + n - 16);
        ccat_copy8(dst + n - 8, src + n - 8);
        return;
    }
    memcpy(dst, src, n);
}

/* writer.c */
typedef struct {
    int fd;
    unsigned char *buf;
    size_t cap;
    size_t len;
    int err;
    bool mem;
} Writer;

bool writer_init(Writer *w, int fd);
bool writer_init_mem(Writer *w);
void writer_free(Writer *w);
bool writer_write(Writer *w, const void *data, size_t n);
bool writer_puts(Writer *w, const char *s);
bool writer_putc(Writer *w, unsigned char c);
bool writer_flush(Writer *w);
bool writer_raw(Writer *w, const void *data, size_t n);

static CCAT_INLINE void writer_putc_inline(Writer *w, unsigned char c) {
    if (w->len < w->cap) w->buf[w->len++] = c;
    else writer_putc(w, c);
}

static CCAT_INLINE void writer_write_inline(Writer *w, const void *data, size_t n) {
    if (n == 0) return;
    if (n <= w->cap - w->len) {
        ccat_copy(w->buf + w->len, (const unsigned char *)data, n);
        w->len += n;
    } else {
        writer_write(w, data, n);
    }
}

/* text.c */
void text_emit(Writer *w, const unsigned char *p, size_t n, bool show_tabs, bool show_nonprinting);

/* theme.c */
const ThemeDef *theme_find(const char *name);
void theme_build(Theme *t, const ThemeDef *def, bool ansi256, bool color);
void theme_list(void);

/* lang.c */
const LangDef *lang_by_name(const char *name);
const LangDef *lang_by_filename(const char *path);
const LangDef *lang_by_shebang(const char *line, size_t len);
void lang_kw_init(const LangDef *lang);
void lang_list(void);

/* highlight.c */
typedef struct {
    const LangDef *lang;
    const Theme *theme;
    Writer *out;
    const Options *opt;
    const char *block_start;
    const char *block_end;
    const char *line_comment;
    int block_depth;
    char str_char;
    bool str_triple;
    bool str_raw;
    bool in_tag;
    bool tag_name;
    bool md_fence;
    bool color;
    bool transform;
    bool special;
    TokenKind active;
    size_t block_start_len;
    size_t block_end_len;
    size_t line_comment_len;
} LexState;

void lex_init(LexState *st, const LangDef *lang, const Theme *theme, Writer *out, const Options *opt);
void lex_line(LexState *st, const char *p, size_t n);
void lex_end_line(LexState *st);

/* stream.c */
typedef struct {
    const Options *opt;
    Theme *theme;
    Writer *out;
    long long lineno;
    int nl_state;
    bool pending_cr;
    unsigned char *io_buf;
    size_t io_cap;
    char *line;
    size_t line_len;
    size_t line_cap;
} StreamState;

void stream_init(StreamState *s, const Options *opt, Theme *theme, Writer *out);
void stream_finish(StreamState *s);
void stream_free(StreamState *s);
int stream_file(StreamState *s, const char *path);

#endif
