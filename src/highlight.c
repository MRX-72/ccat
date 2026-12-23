#include "ccat.h"

#include <string.h>

/* ---------- byte classification table ---------- */

enum {
    CC_ALPHA = 1,
    CC_DIGIT = 2,
    CC_IDSTART = 4,
    CC_IDCONT = 8,
    CC_HEX = 16,
    CC_OP = 32,
    CC_PUNCT = 64,
    CC_WS = 128,
    CC_QUOTE = 256,
    CC_BACKTICK = 512,
    CC_SPECIAL_OP = 1024
};

static unsigned short cc_class[256];
static unsigned char cc_idcont[256];
static unsigned char cc_ws[256];
static unsigned char cc_punct[256];
static unsigned char cc_hex[256];
static unsigned char cc_digit[256];
static unsigned char cc_alpha[256];
static bool cc_ready;

static void init_cc(void) {
    if (cc_ready) return;
    cc_ready = true;
    for (int i = 0; i < 256; i++) {
        unsigned char c = (unsigned char)i;
        unsigned short f = 0;
        bool alpha = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        bool dig = c >= '0' && c <= '9';
        if (alpha) f |= CC_ALPHA | CC_IDSTART | CC_IDCONT;
        if (dig) f |= CC_DIGIT | CC_IDCONT | CC_HEX;
        if (c == '_' || c >= 0x80) f |= CC_IDSTART | CC_IDCONT;
        if (alpha && ((c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) f |= CC_HEX;
        if (c == '"' || c == '\'') f |= CC_QUOTE;
        if (c == '`') f |= CC_BACKTICK;
        if (c == '/' || c == '#' || c == '$') f |= CC_SPECIAL_OP;
        switch (c) {
            case '+': case '-': case '*': case '/': case '%': case '=':
            case '<': case '>': case '!': case '&': case '|': case '^':
            case '~': case '?': case ':': case '@': case '#': case '$':
                f |= CC_OP;
                break;
            case '(': case ')': case '[': case ']': case '{': case '}':
            case ',': case ';': case '.':
                f |= CC_PUNCT;
                break;
            case ' ': case '\t': case '\r': case '\n':
                f |= CC_WS;
                break;
            default:
                break;
        }
        cc_class[i] = f;
        cc_alpha[c] = (unsigned char)alpha;
        cc_digit[c] = (unsigned char)dig;
        cc_hex[c] = (unsigned char)((f & CC_HEX) != 0);
        cc_idcont[c] = (unsigned char)((f & CC_IDCONT) != 0);
        cc_ws[c] = (unsigned char)((f & CC_WS) != 0);
        cc_punct[c] = (unsigned char)((f & CC_PUNCT) != 0);
    }
}

static CCAT_INLINE bool is_alpha(unsigned char c) { return cc_alpha[c] != 0; }
static CCAT_INLINE bool is_digit(unsigned char c) { return cc_digit[c] != 0; }
static CCAT_INLINE bool is_ident_start(unsigned char c) { return (cc_class[c] & CC_IDSTART) != 0; }
static CCAT_INLINE bool is_ident_cont(unsigned char c) { return cc_idcont[c] != 0; }
static CCAT_INLINE bool is_hex(unsigned char c) { return cc_hex[c] != 0; }

static CCAT_INLINE bool eq_bytes(const char *a, const char *b, size_t n) {
    switch (n) {
        case 0: return true;
        case 1: return a[0] == b[0];
        case 2: return a[0] == b[0] && a[1] == b[1];
        case 3: return a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
        case 4: return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
        case 5: return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3] && a[4] == b[4];
        case 6: return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3] &&
                       a[4] == b[4] && a[5] == b[5];
        case 7: return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3] &&
                       a[4] == b[4] && a[5] == b[5] && a[6] == b[6];
        case 8: return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3] &&
                       a[4] == b[4] && a[5] == b[5] && a[6] == b[6] && a[7] == b[7];
        default: break;
    }
    size_t i = 0;
    while (i + 8 <= n) {
        uint64_t x, y;
        memcpy(&x, a + i, 8);
        memcpy(&y, b + i, 8);
        if (x != y) return false;
        i += 8;
    }
    while (i < n) {
        if (a[i] != b[i]) return false;
        i++;
    }
    return true;
}

/* Callers guarantee at least len bytes are readable at p. */
static CCAT_INLINE bool match_lit(const char *p, const char *lit, size_t len) {
    if (len == 2) return p[0] == lit[0] && p[1] == lit[1];
    if (len == 3) return p[0] == lit[0] && p[1] == lit[1] && p[2] == lit[2];
    if (len == 4) return p[0] == lit[0] && p[1] == lit[1] && p[2] == lit[2] && p[3] == lit[3];
    return eq_bytes(p, lit, len);
}

/* ---------- output with SGR state ---------- */

static CCAT_INLINE void emit_raw(LexState *st, const char *p, size_t n) {
    if (st->transform) {
        text_emit(st->out, (const unsigned char *)p, n,
                  st->opt->show_tabs, st->opt->show_nonprinting);
    } else {
        writer_write_inline(st->out, p, n);
    }
}

static CCAT_INLINE void emit(LexState *st, TokenKind k, const char *p, size_t n) {
    if (n == 0) return;
    Writer *w = st->out;
    size_t need = 0;
    if (st->active != k) {
        need = st->theme->sgr_len[k];
        st->active = k;
    }
    const unsigned char *sgr = (const unsigned char *)st->theme->sgr[k];
    if ((need ? 24u : 0u) + n <= w->cap - w->len) {
        unsigned char *dst = w->buf + w->len;
        if (need) {
            ccat_copy8(dst, sgr);
            ccat_copy8(dst + 8, sgr + 8);
            ccat_copy8(dst + 16, sgr + 16);
            dst += need;
        }
        if (st->transform) {
            w->len += need;
            text_emit(w, (const unsigned char *)p, n,
                      st->opt->show_tabs, st->opt->show_nonprinting);
        } else {
            ccat_copy(dst, (const unsigned char *)p, n);
            w->len += need + n;
        }
    } else {
        if (need) writer_write_inline(w, sgr, need);
        emit_raw(st, p, n);
    }
}

/* Emit bytes without touching color state (used for whitespace). */
static CCAT_INLINE void emit_keep(LexState *st, const char *p, size_t n) {
    if (n == 1 && !st->transform) {
        writer_putc_inline(st->out, (unsigned char)p[0]);
    } else if (n) {
        emit_raw(st, p, n);
    }
}

/* ---------- keyword lookup (inline, hash computed during scan) ---------- */

static CCAT_INLINE TokenKind lookup_word(const LangDef *L, const char *word, size_t len, uint32_t hash) {
    if (!L->kw) {
        lang_kw_init(L);
        if (!L->kw) return TOK_PLAIN;
    }
    uint32_t mask = (uint32_t)(L->kw_cap - 1);
    uint32_t h = hash & mask;
    for (;;) {
        const KwSlot *s = &L->kw[h];
        if (!s->word) return TOK_PLAIN;
        if (s->len == len && eq_bytes(s->word, word, len)) return (TokenKind)s->kind;
        h = (h + 1) & mask;
    }
}

static CCAT_INLINE TokenKind classify_word(const LangDef *L, const char *p, size_t i, size_t j) {
    size_t wlen = j - i;
    if (L->ci_keywords) {
        char lower[64];
        if (wlen >= sizeof lower || !L->kw) return TOK_PLAIN;
        for (size_t t = 0; t < wlen; t++) {
            unsigned char wc = (unsigned char)p[i + t];
            if (wc >= 'A' && wc <= 'Z') wc = (unsigned char)(wc + 32);
            lower[t] = (char)wc;
        }
        uint32_t sig = kw_hash((unsigned char)lower[0], (unsigned char)lower[wlen - 1], wlen);
        return lookup_word(L, lower, wlen, sig);
    }
    if (!L->kw) return TOK_PLAIN;
    uint32_t sig = kw_hash((unsigned char)p[i], (unsigned char)p[j - 1], wlen);
    uint32_t i1 = kw_idx1(sig);
    uint32_t i2 = kw_idx2(sig);
    if (((L->kw_filter[i1 >> 6] >> (i1 & 63)) & 1ull) &&
        ((L->kw_filter[4 + (i2 >> 6)] >> (i2 & 63)) & 1ull)) {
        return lookup_word(L, p + i, wlen, sig);
    }
    return TOK_PLAIN;
}

/* ---------- numbers ---------- */

static CCAT_INLINE size_t scan_number(const char *p, size_t n) {
    size_t i = 0;
    if (n >= 2 && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        i = 2;
        while (i < n && (is_hex((unsigned char)p[i]) || p[i] == '_')) i++;
    } else if (n >= 2 && p[0] == '0' && (p[1] == 'b' || p[1] == 'B')) {
        i = 2;
        while (i < n && (p[i] == '0' || p[i] == '1' || p[i] == '_')) i++;
    } else if (n >= 2 && p[0] == '0' && (p[1] == 'o' || p[1] == 'O')) {
        i = 2;
        while (i < n && ((p[i] >= '0' && p[i] <= '7') || p[i] == '_')) i++;
    } else {
        while (i < n && (is_digit((unsigned char)p[i]) || p[i] == '_')) i++;
        if (i < n && p[i] == '.' && i + 1 < n && is_digit((unsigned char)p[i + 1])) {
            i++;
            while (i < n && (is_digit((unsigned char)p[i]) || p[i] == '_')) i++;
        }
        if (i < n && (p[i] == 'e' || p[i] == 'E')) {
            size_t j = i + 1;
            if (j < n && (p[j] == '+' || p[j] == '-')) j++;
            if (j < n && is_digit((unsigned char)p[j])) {
                i = j;
                while (i < n && (is_digit((unsigned char)p[i]) || p[i] == '_')) i++;
            }
        }
    }
    while (i < n && (p[i] == 'u' || p[i] == 'U' || p[i] == 'l' || p[i] == 'L' ||
                     p[i] == 'f' || p[i] == 'F' || p[i] == 'd' || p[i] == 'D')) i++;
    return i ? i : 1;
}

/* ---------- strings and escapes ---------- */

static bool is_string_prefix(const char *w, size_t n) {
    static const char *const pfx[] = {"r", "f", "b", "u", "rb", "br", "fr", "rf", "L", "u8", "U", NULL};
    for (int i = 0; pfx[i]; i++) {
        if (strlen(pfx[i]) == n && memcmp(pfx[i], w, n) == 0) return true;
    }
    return false;
}

static CCAT_INLINE void emit_escape(LexState *st, const char *p, size_t n, size_t *ip) {
    size_t i = *ip;
    size_t elen = 1;
    if (i + 1 < n) {
        unsigned char e = (unsigned char)p[i + 1];
        elen = 2;
        if (e == 'x' || e == 'u' || e == 'U') {
            size_t want = e == 'x' ? 4 : (e == 'u' ? 6 : 10);
            size_t k = i + 2;
            while (k < n && k < i + want && is_hex((unsigned char)p[k])) k++;
            elen = k - i;
        }
    }
    emit(st, TOK_ESCAPE, p + i, elen);
    *ip = i + elen;
}

static void lex_string_cont(LexState *st, const char *p, size_t *ip, size_t n) {
    size_t i = *ip, start = i;
    char q = st->str_char;
    if (!st->str_triple && !st->str_raw && q != '`') {
        bool multiline = st->lang && st->lang->multiline_quotes;
        while (i < n) {
            char c = p[i];
            if (c == q) {
                i++;
                emit(st, TOK_STRING, p + start, i - start);
                st->str_char = 0;
                *ip = i;
                return;
            }
            if (c == '\\') {
                if (i > start) emit(st, TOK_STRING, p + start, i - start);
                emit_escape(st, p, n, &i);
                start = i;
                continue;
            }
            if (c == '\n' && !multiline) {
                if (i > start) emit(st, TOK_STRING, p + start, i - start);
                *ip = i;
                st->str_char = 0;
                return;
            }
            i++;
        }
        if (i > start) emit(st, TOK_STRING, p + start, i - start);
        *ip = i;
        if (!multiline) st->str_char = 0;
        return;
    }
    while (i < n) {
        char c = p[i];
        if (!st->str_raw && c == '\\') {
            if (i > start) emit(st, TOK_STRING, p + start, i - start);
            emit_escape(st, p, n, &i);
            start = i;
            continue;
        }
        if (st->str_triple) {
            if (i + 2 < n && p[i] == q && p[i + 1] == q && p[i + 2] == q) {
                i += 3;
                emit(st, TOK_STRING, p + start, i - start);
                st->str_char = 0;
                st->str_triple = false;
                *ip = i;
                return;
            }
            i++;
            continue;
        }
        if (c == q) {
            i++;
            emit(st, TOK_STRING, p + start, i - start);
            st->str_char = 0;
            *ip = i;
            return;
        }
        i++;
    }
    if (i > start) emit(st, TOK_STRING, p + start, i - start);
    *ip = i;
    /* Triple quotes, backticks, and raw single quotes continue on the next line. */
}

static CCAT_INLINE void open_string(LexState *st, const char *p, size_t *ip, char q, bool triple) {
    size_t i = *ip;
    size_t open_len = triple ? 3 : 1;
    st->str_char = q;
    st->str_triple = triple;
    st->str_raw = (q == '`' && st->lang->backtick_raw) || (q == '\'' && st->lang->single_raw);
    emit(st, TOK_STRING, p + i, open_len);
    *ip = i + open_len;
}

static bool is_rust_char_literal(const char *p, size_t i, size_t n) {
    if (i + 1 >= n) return true;
    if (p[i + 1] == '\\') return true;
    if (i + 2 < n && p[i + 2] == '\'') return true;
    return false;
}

static CCAT_INLINE bool at_bol(const char *p, size_t i) {
    while (i > 0) {
        char c = p[i - 1];
        if (c == ' ' || c == '\t' || c == '\r') {
            i--;
            continue;
        }
        return c == '\n';
    }
    return true;
}

/* ---------- generic lexer (most languages) ---------- */

/* Continue a block comment from *ip; emits the consumed span and returns
 * true if it crossed a newline. Caller checks block_depth == 0 for closure. */
static bool lex_block_cont(LexState *st, const char *p, size_t *ip, size_t n, bool nested) {
    const char *bend = st->block_end;
    const char *bstart = st->block_start;
    const size_t bend_len = st->block_end_len;
    const size_t bstart_len = st->block_start_len;
    size_t j = *ip;
    size_t start = j;
    bool saw_nl = false;
    if (!nested && bend_len == 2 && bend[0] == '*' && bend[1] == '/') {
        for (;;) {
            const char *star = memchr(p + j, '*', n - j);
            if (!star) {
                j = n;
                break;
            }
            size_t pos = (size_t)(star - p);
            if (pos + 1 < n && p[pos + 1] == '/') {
                j = pos + 2;
                st->block_depth--;
                break;
            }
            j = pos + 1;
        }
        emit(st, TOK_COMMENT, p + start, j - start);
        *ip = j;
        return memchr(p + start, '\n', j - start) != NULL;
    }
    while (j < n) {
        if (p[j] == bend[0] && j + bend_len <= n && match_lit(p + j, bend, bend_len)) {
            j += bend_len;
            st->block_depth--;
            if (st->block_depth == 0) {
                emit(st, TOK_COMMENT, p + start, j - start);
                *ip = j;
                return saw_nl;
            }
        } else if (nested && p[j] == bstart[0] && j + bstart_len <= n &&
                   match_lit(p + j, bstart, bstart_len)) {
            j += bstart_len;
            st->block_depth++;
        } else {
            if (p[j] == '\n') saw_nl = true;
            j++;
        }
    }
    emit(st, TOK_COMMENT, p + start, j - start);
    *ip = j;
    return saw_nl;
}

static void lex_generic_line(LexState *st, const char *p, size_t n) {
    const LangDef *L = st->lang;
    const bool make_recipe = L->make && n > 0 && p[0] == '\t';
    const char *bstart = st->block_start;
    const char *lc = st->line_comment;
    const size_t bstart_len = st->block_start_len;
    const size_t lc_len = st->line_comment_len;
    const bool special = st->special;
    const bool css = L->css;
    const bool dquote_only = L->double_quotes_only;
    const bool backtick = L->backtick_string;
    const bool rust_lt = L->rust_lifetime;
    const bool nested = L->nested_block;
    const bool hash_preproc = L->hash_preproc;
    const bool dollar_var = L->dollar_var;
    const bool triple_q = L->triple_quotes;
    size_t i = 0;
    bool line_start = true;

    if (st->block_depth > 0) {
        bool saw_nl = lex_block_cont(st, p, &i, n, nested);
        if (saw_nl) line_start = true;
        if (st->block_depth > 0) return;
    }
    if (st->str_char) {
        lex_string_cont(st, p, &i, n);
        if (st->str_char) return;
    }

    while (i < n) {
        unsigned char c = (unsigned char)p[i];
        unsigned short cls = cc_class[c];
        if (cls & CC_WS) {
            size_t j = i + 1;
            bool has_nl = (c == '\n');
            while (j < n) {
                unsigned char wc = (unsigned char)p[j];
                if (!(cc_class[wc] & CC_WS)) break;
                if (wc == '\n') has_nl = true;
                j++;
            }
            emit_keep(st, p + i, j - i);
            if (has_nl) line_start = true;
            i = j;
            continue;
        }

        bool at_line_start = line_start;
        line_start = false;

        if (special) {
            if (L->yaml_key && at_line_start && c == '-' && i + 1 < n && p[i + 1] == ' ') {
                emit(st, TOK_OPERATOR, p + i, 1);
                i++;
                line_start = true;
                continue;
            }
            if (L->yaml_key && at_line_start && n - i >= 3 &&
                (match_lit(p + i, "---", 3) || match_lit(p + i, "...", 3))) {
                emit(st, TOK_KEYWORD, p + i, 3);
                i += 3;
                continue;
            }
            if (L->toml_key && at_line_start && c == '[') {
                size_t j = i + 1;
                while (j < n && p[j] != ']') j++;
                if (j < n) j++;
                emit(st, TOK_TYPE, p + i, j - i);
                i = j;
                continue;
            }
            if (L->yaml_key && at_line_start) {
                size_t j = i;
                while (j < n && p[j] != ' ' && p[j] != '\t' && p[j] != ':' && p[j] != '#' && p[j] != '\n') j++;
                if (j > i && j < n && p[j] == ':' &&
                    (j + 1 == n || p[j + 1] == ' ' || p[j + 1] == '\t' || p[j + 1] == '\n')) {
                    emit(st, TOK_TYPE, p + i, j - i);
                    i = j;
                    continue;
                }
            }
            if (L->toml_key && at_line_start) {
                size_t j = i;
                while (j < n && (is_ident_cont((unsigned char)p[j]) || p[j] == '.' || p[j] == '-')) j++;
                size_t m = j;
                while (m < n && (p[m] == ' ' || p[m] == '\t')) m++;
                if (j > i && m < n && p[m] == '=') {
                    emit(st, TOK_TYPE, p + i, j - i);
                    i = j;
                    continue;
                }
            }
            if (L->make && at_line_start && !make_recipe) {
                size_t j = i;
                while (j < n && p[j] != ' ' && p[j] != '\t' && p[j] != ':' && p[j] != '=' &&
                       p[j] != '#' && p[j] != '\n') j++;
                size_t m = j;
                while (m < n && (p[m] == ' ' || p[m] == '\t')) m++;
                if (j > i && m < n && (p[m] == ':' || p[m] == '=')) {
                    emit(st, p[m] == ':' ? TOK_FUNCTION : TOK_TYPE, p + i, j - i);
                    i = j;
                    continue;
                }
            }
        }

        if (hash_preproc && at_line_start && c == '#') {
            const char *nl = memchr(p + i, '\n', n - i);
            size_t j = nl ? (size_t)(nl - p) : n;
            emit(st, TOK_PREPROC, p + i, j - i);
            i = j;
            continue;
        }

        if ((cls & CC_IDSTART) ||
            (css && c == '-' && i + 1 < n && is_ident_start((unsigned char)p[i + 1]))) {
            size_t j = i + 1;
            if (css) {
                while (j < n && ((cc_class[(unsigned char)p[j]] & CC_IDCONT) || p[j] == '-')) j++;
            } else {
                while (j < n && (cc_class[(unsigned char)p[j]] & CC_IDCONT)) j++;
            }
            size_t wlen = j - i;

            if ((triple_q || hash_preproc) && j < n &&
                (p[j] == '"' || (p[j] == '\'' && !dquote_only)) &&
                is_string_prefix(p + i, wlen)) {
                emit(st, TOK_STRING, p + i, wlen);
                i = j;
                continue;
            }

            TokenKind k = classify_word(L, p, i, j);
            if (css && k == TOK_PLAIN) {
                size_t m = j;
                while (m < n && (p[m] == ' ' || p[m] == '\t')) m++;
                if (m < n && p[m] == ':') k = TOK_TYPE;
            }
            if (k == TOK_PLAIN && j < n && p[j] == '(') k = TOK_FUNCTION;
            emit(st, k, p + i, wlen);
            i = j;
            continue;
        }

        if ((cls & CC_DIGIT) ||
            (c == '.' && i + 1 < n && (cc_class[(unsigned char)p[i + 1]] & CC_DIGIT))) {
            size_t j = scan_number(p + i, n - i);
            if (css) {
                while (i + j < n && (is_alpha((unsigned char)p[i + j]) || p[i + j] == '%')) j++;
            }
            emit(st, TOK_NUMBER, p + i, j);
            i += j;
            continue;
        }

        if (cls & CC_PUNCT) {
            size_t j = i + 1;
            while (j < n && (cc_class[(unsigned char)p[j]] & CC_PUNCT)) j++;
            emit(st, TOK_PUNCT, p + i, j - i);
            i = j;
            continue;
        }

        if (rust_lt && c == '\'' && !is_rust_char_literal(p, i, n)) {
            size_t j = i + 1;
            while (j < n && is_ident_cont((unsigned char)p[j])) j++;
            emit(st, TOK_TYPE, p + i, j - i);
            i = j;
            continue;
        }
        if (c == '"' || (c == '\'' && !dquote_only)) {
            bool triple = triple_q && i + 2 < n && p[i + 1] == (char)c && p[i + 2] == (char)c;
            open_string(st, p, &i, (char)c, triple);
            lex_string_cont(st, p, &i, n);
            if (st->str_char) return;
            continue;
        }
        if (c == '`' && backtick) {
            open_string(st, p, &i, '`', false);
            lex_string_cont(st, p, &i, n);
            if (st->str_char) return;
            continue;
        }

        if (cls & CC_OP) {
            if (bstart && n - i >= bstart_len && c == (unsigned char)bstart[0] &&
                match_lit(p + i, bstart, bstart_len)) {
                emit(st, TOK_COMMENT, p + i, bstart_len);
                st->block_depth = 1;
                i += bstart_len;
                bool saw_nl = lex_block_cont(st, p, &i, n, nested);
                if (saw_nl) line_start = true;
                if (st->block_depth > 0) return;
                continue;
            }
            if (lc && n - i >= lc_len && c == (unsigned char)lc[0] &&
                match_lit(p + i, lc, lc_len)) {
                const char *nl = memchr(p + i, '\n', n - i);
                size_t j = nl ? (size_t)(nl - p) : n;
                emit(st, TOK_COMMENT, p + i, j - i);
                i = j;
                continue;
            }
            if (css) {
                if (c == '@') {
                    size_t j = i + 1;
                    while (j < n && (is_ident_cont((unsigned char)p[j]) || p[j] == '-')) j++;
                    emit(st, TOK_KEYWORD, p + i, j - i);
                    i = j;
                    continue;
                }
                if (c == '!' && n - i >= 10 && match_lit(p + i, "!important", 10)) {
                    emit(st, TOK_CONSTANT, p + i, 10);
                    i += 10;
                    continue;
                }
                if (c == '#') {
                    size_t j = i + 1;
                    while (j < n && is_hex((unsigned char)p[j])) j++;
                    if (j > i + 1) {
                        emit(st, TOK_NUMBER, p + i, j - i);
                        i = j;
                        continue;
                    }
                }
            }
            if (dollar_var && c == '$') {
                size_t j = i + 1;
                if (j < n && (p[j] == '(' || p[j] == '{')) {
                    char open = p[j], close = p[j] == '(' ? ')' : '}';
                    int depth = 1;
                    j++;
                    while (j < n && depth > 0) {
                        if (p[j] == open) depth++;
                        else if (p[j] == close) depth--;
                        j++;
                    }
                } else {
                    while (j < n && is_ident_cont((unsigned char)p[j])) j++;
                }
                if (j > i + 1) {
                    emit(st, TOK_CONSTANT, p + i, j - i);
                    i = j;
                    continue;
                }
            }
            size_t j = i + 1;
            while (j < n && (cc_class[(unsigned char)p[j]] & CC_OP)) j++;
            emit(st, TOK_OPERATOR, p + i, j - i);
            i = j;
            continue;
        }
        emit(st, TOK_PLAIN, p + i, 1);
        i++;
    }
}

/* ---------- fast lexer (common languages without special hooks) ---------- */

typedef struct {
    Writer *w;
    unsigned char *op;
    unsigned char *end;
} FastOut;

static CCAT_INLINE void fout_sync(FastOut *fo) {
    fo->w->len = (size_t)(fo->op - fo->w->buf);
}

static CCAT_INLINE void fout_reload(FastOut *fo) {
    fo->op = fo->w->buf + fo->w->len;
    fo->end = fo->w->buf + fo->w->cap;
}

static CCAT_INLINE void fout_emit(LexState *st, FastOut *fo, TokenKind k, const char *p, size_t n) {
    if (n == 0) return;
    size_t need = 0;
    if (st->active != k) {
        need = st->theme->sgr_len[k];
        st->active = k;
    }
    const unsigned char *sgr = (const unsigned char *)st->theme->sgr[k];
    if ((need ? 24u : 0u) + n <= (size_t)(fo->end - fo->op)) {
        unsigned char *dst = fo->op;
        if (need) {
            ccat_copy8(dst, sgr);
            ccat_copy8(dst + 8, sgr + 8);
            ccat_copy8(dst + 16, sgr + 16);
            dst += need;
        }
        ccat_copy(dst, (const unsigned char *)p, n);
        fo->op = dst + n;
    } else {
        fout_sync(fo);
        if (need) writer_write_inline(fo->w, sgr, need);
        writer_write_inline(fo->w, p, n);
        fout_reload(fo);
    }
}

static CCAT_INLINE void fout_keep(FastOut *fo, const char *p, size_t n) {
    if (n == 1) {
        if (fo->op < fo->end) {
            *fo->op++ = (unsigned char)p[0];
        } else {
            fout_sync(fo);
            writer_putc(fo->w, (unsigned char)p[0]);
            fout_reload(fo);
        }
    } else if (n <= (size_t)(fo->end - fo->op)) {
        ccat_copy(fo->op, (const unsigned char *)p, n);
        fo->op += n;
    } else {
        fout_sync(fo);
        writer_write(fo->w, p, n);
        fout_reload(fo);
    }
}

#define emit(st_, k_, p_, n_) fout_emit(st, &fo, k_, p_, n_)

static void lex_fast_line(LexState *st, const char *p, size_t n) {
    const LangDef *L = st->lang;
    const char *bstart = st->block_start;
    const char *lc = st->line_comment;
    const size_t bstart_len = st->block_start_len;
    const size_t lc_len = st->line_comment_len;
    const bool nested = L->nested_block;
    const bool triple_q = L->triple_quotes;
    const bool backtick = L->backtick_string;
    const bool dquote_only = L->double_quotes_only;
    const bool rust_lt = L->rust_lifetime;
    const bool hash_preproc = L->hash_preproc;
    const bool dollar_var = L->dollar_var;
    size_t i = 0;

    if (st->block_depth > 0) {
        (void)lex_block_cont(st, p, &i, n, nested);
        if (st->block_depth > 0) return;
    }
    if (st->str_char) {
        lex_string_cont(st, p, &i, n);
        if (st->str_char) return;
    }

    FastOut fo;
    fo.w = st->out;
    fo.op = fo.w->buf + fo.w->len;
    fo.end = fo.w->buf + fo.w->cap;

    while (i < n) {
        unsigned char c = (unsigned char)p[i];
        unsigned short cls = cc_class[c];
        if (cls & CC_WS) {
            if (c == ' ') {
                size_t j = i + 1;
                while (j < n && p[j] == ' ') j++;
                fout_keep(&fo, p + i, j - i);
                i = j;
                continue;
            }
            size_t j = i + 1;
            while (j < n && cc_ws[(unsigned char)p[j]]) j++;
            fout_keep(&fo, p + i, j - i);
            i = j;
            continue;
        }

        if (cls & CC_IDSTART) {
            size_t j = i + 1;
            while (j < n && cc_idcont[(unsigned char)p[j]]) j++;
            size_t wlen = j - i;
            if ((triple_q || hash_preproc) && j < n &&
                (p[j] == '"' || (p[j] == '\'' && !dquote_only)) &&
                is_string_prefix(p + i, wlen)) {
                emit(st, TOK_STRING, p + i, wlen);
                i = j;
                continue;
            }
            TokenKind k = classify_word(L, p, i, j);
            if (k == TOK_PLAIN && j < n && p[j] == '(') k = TOK_FUNCTION;
            emit(st, k, p + i, wlen);
            i = j;
            continue;
        }

        if (cls & CC_PUNCT) {
            if (c == '.' && i + 1 < n && (cc_class[(unsigned char)p[i + 1]] & CC_DIGIT)) {
                size_t j = scan_number(p + i, n - i);
                emit(st, TOK_NUMBER, p + i, j);
                i += j;
                continue;
            }
            size_t j = i + 1;
            while (j < n && cc_punct[(unsigned char)p[j]]) j++;
            emit(st, TOK_PUNCT, p + i, j - i);
            i = j;
            continue;
        }

        if (cls & CC_DIGIT) {
            size_t j = scan_number(p + i, n - i);
            emit(st, TOK_NUMBER, p + i, j);
            i += j;
            continue;
        }

        if (cls & (CC_QUOTE | CC_BACKTICK)) {
            if (cls & CC_BACKTICK) {
                if (backtick) {
                    fout_sync(&fo);
                    open_string(st, p, &i, '`', false);
                    lex_string_cont(st, p, &i, n);
                    fout_reload(&fo);
                    if (st->str_char) return;
                    continue;
                }
            } else {
                if (c == '\'' && rust_lt && !is_rust_char_literal(p, i, n)) {
                    size_t j = i + 1;
                    while (j < n && is_ident_cont((unsigned char)p[j])) j++;
                    emit(st, TOK_TYPE, p + i, j - i);
                    i = j;
                    continue;
                }
                if (c == '"' || !dquote_only) {
                    bool triple = triple_q && i + 2 < n && p[i + 1] == (char)c && p[i + 2] == (char)c;
                    fout_sync(&fo);
                    open_string(st, p, &i, (char)c, triple);
                    lex_string_cont(st, p, &i, n);
                    fout_reload(&fo);
                    if (st->str_char) return;
                    continue;
                }
            }
        }

        if (cls & CC_OP) {
            if (cls & CC_SPECIAL_OP) {
                if (c == '/') {
                    if (bstart && n - i >= bstart_len &&
                        match_lit(p + i, bstart, bstart_len)) {
                        emit(st, TOK_COMMENT, p + i, bstart_len);
                        st->block_depth = 1;
                        i += bstart_len;
                        fout_sync(&fo);
                        (void)lex_block_cont(st, p, &i, n, nested);
                        fout_reload(&fo);
                        if (st->block_depth > 0) return;
                        continue;
                    }
                    if (lc && n - i >= lc_len && match_lit(p + i, lc, lc_len)) {
                        const char *nl = memchr(p + i, '\n', n - i);
                        size_t j = nl ? (size_t)(nl - p) : n;
                        emit(st, TOK_COMMENT, p + i, j - i);
                        i = j;
                        continue;
                    }
                } else if (c == '#') {
                    if (lc && (unsigned char)lc[0] == '#' && n - i >= lc_len &&
                        match_lit(p + i, lc, lc_len)) {
                        const char *nl = memchr(p + i, '\n', n - i);
                        size_t j = nl ? (size_t)(nl - p) : n;
                        emit(st, TOK_COMMENT, p + i, j - i);
                        i = j;
                        continue;
                    }
                    if (hash_preproc && at_bol(p, i)) {
                        const char *nl = memchr(p + i, '\n', n - i);
                        size_t j = nl ? (size_t)(nl - p) : n;
                        emit(st, TOK_PREPROC, p + i, j - i);
                        i = j;
                        continue;
                    }
                } else if (c == '$' && dollar_var) {
                    size_t j = i + 1;
                    if (j < n && (p[j] == '(' || p[j] == '{')) {
                        char open = p[j], close = p[j] == '(' ? ')' : '}';
                        int depth = 1;
                        j++;
                        while (j < n && depth > 0) {
                            if (p[j] == open) depth++;
                            else if (p[j] == close) depth--;
                            j++;
                        }
                    } else {
                        while (j < n && is_ident_cont((unsigned char)p[j])) j++;
                    }
                    if (j > i + 1) {
                        emit(st, TOK_CONSTANT, p + i, j - i);
                        i = j;
                        continue;
                    }
                }
            }
            size_t j = i + 1;
            while (j < n && (cc_class[(unsigned char)p[j]] & CC_OP)) j++;
            emit(st, TOK_OPERATOR, p + i, j - i);
            i = j;
            continue;
        }

        emit(st, TOK_PLAIN, p + i, 1);
        i++;
    }
    fout_sync(&fo);
}

#undef emit

/* ---------- markup lexer (html / xml) ---------- */

static void lex_markup_line(LexState *st, const char *p, size_t n) {
    const char *bend = st->block_end;
    const size_t bend_len = st->block_end_len;
    size_t i = 0;

    while (i < n) {
        if (st->block_depth > 0) {
            size_t j = i;
            bool closed = false;
            while (j < n) {
                if (p[j] == bend[0] && j + bend_len <= n && match_lit(p + j, bend, bend_len)) {
                    j += bend_len;
                    st->block_depth = 0;
                    closed = true;
                    break;
                }
                j++;
            }
            emit(st, TOK_COMMENT, p + i, j - i);
            i = j;
            if (!closed) return;
            continue;
        }

        if (st->in_tag) {
            unsigned char c = (unsigned char)p[i];
            if (c == ' ' || c == '\t' || c == '\r') {
                emit_keep(st, p + i, 1);
                i++;
                continue;
            }
            if (c == '>') {
                emit(st, TOK_PUNCT, p + i, 1);
                i++;
                st->in_tag = false;
                st->tag_name = false;
                continue;
            }
            if (c == '/') {
                emit(st, TOK_PUNCT, p + i, 1);
                i++;
                continue;
            }
            if (c == '=') {
                emit(st, TOK_OPERATOR, p + i, 1);
                i++;
                continue;
            }
            if (c == '"' || c == '\'') {
                size_t j = i + 1;
                while (j < n && p[j] != (char)c) {
                    if (p[j] == '\\' && j + 1 < n) j++;
                    j++;
                }
                if (j < n) j++;
                emit(st, TOK_STRING, p + i, j - i);
                i = j;
                continue;
            }
            if (is_ident_start(c)) {
                size_t j = i + 1;
                while (j < n && (is_ident_cont((unsigned char)p[j]) || p[j] == '-' ||
                                 p[j] == ':' || p[j] == '.')) j++;
                emit(st, st->tag_name ? TOK_KEYWORD : TOK_TYPE, p + i, j - i);
                st->tag_name = false;
                i = j;
                continue;
            }
            emit(st, TOK_PLAIN, p + i, 1);
            i++;
            continue;
        }

        if (n - i >= 4 && p[i] == '<' && p[i + 1] == '!' && p[i + 2] == '-' && p[i + 3] == '-') {
            emit(st, TOK_COMMENT, p + i, 4);
            st->block_depth = 1;
            i += 4;
            continue;
        }
        unsigned char c = (unsigned char)p[i];
        if (c == '<') {
            size_t j = i + 1;
            if (j < n && (p[j] == '/' || p[j] == '!' || p[j] == '?')) j++;
            emit(st, TOK_PUNCT, p + i, j - i);
            i = j;
            st->in_tag = true;
            st->tag_name = true;
            continue;
        }
        if (c == '&') {
            size_t j = i + 1;
            while (j < n && p[j] != ';' && j - i < 10) j++;
            if (j < n && p[j] == ';') {
                emit(st, TOK_CONSTANT, p + i, j - i + 1);
                i = j + 1;
                continue;
            }
            emit(st, TOK_PLAIN, p + i, 1);
            i++;
            continue;
        }
        size_t j = i;
        while (j < n && p[j] != '<' && p[j] != '&') j++;
        emit(st, TOK_PLAIN, p + i, j - i);
        i = j;
    }
}

/* ---------- markdown lexer ---------- */

static void lex_markdown_line(LexState *st, const char *p, size_t n) {
    size_t i = 0;
    while (i < n && (p[i] == ' ' || p[i] == '\t')) {
        emit_keep(st, p + i, 1);
        i++;
    }
    bool fence = (i + 2 < n && ((p[i] == '`' && p[i + 1] == '`' && p[i + 2] == '`') ||
                                (p[i] == '~' && p[i + 1] == '~' && p[i + 2] == '~')));
    if (st->md_fence) {
        if (fence) {
            emit(st, TOK_COMMENT, p + i, n - i);
            st->md_fence = false;
            return;
        }
        emit(st, TOK_PLAIN, p + i, n - i);
        return;
    }
    if (fence) {
        emit(st, TOK_COMMENT, p + i, n - i);
        st->md_fence = true;
        return;
    }
    if (i < n && p[i] == '#' && (i + 1 == n || p[i + 1] == ' ' || p[i + 1] == '#')) {
        emit(st, TOK_KEYWORD, p + i, n - i);
        return;
    }
    if (i < n && p[i] == '>') {
        emit(st, TOK_PUNCT, p + i, 1);
        i++;
    } else if (i < n && (p[i] == '-' || p[i] == '*' || p[i] == '+') &&
               i + 1 < n && p[i + 1] == ' ') {
        emit(st, TOK_OPERATOR, p + i, 1);
        i++;
    }

    while (i < n) {
        unsigned char c = (unsigned char)p[i];
        if (c == '`') {
            size_t j = i + 1;
            while (j < n && p[j] != '`') j++;
            if (j < n) j++;
            emit(st, TOK_STRING, p + i, j - i);
            i = j;
            continue;
        }
        if (c == '[') {
            size_t j = i + 1;
            while (j < n && p[j] != ']') j++;
            if (j < n) {
                emit(st, TOK_TYPE, p + i, j - i + 1);
                i = j + 1;
                if (i < n && p[i] == '(') {
                    size_t k = i + 1;
                    while (k < n && p[k] != ')') k++;
                    if (k < n) k++;
                    emit(st, TOK_STRING, p + i, k - i);
                    i = k;
                }
                continue;
            }
            emit(st, TOK_PLAIN, p + i, 1);
            i++;
            continue;
        }
        size_t j = i;
        while (j < n && p[j] != '`' && p[j] != '[') j++;
        emit(st, TOK_PLAIN, p + i, j - i);
        i = j;
    }
}

/* ---------- public API ---------- */

void lex_init(LexState *st, const LangDef *lang, const Theme *theme, Writer *out, const Options *opt) {
    init_cc();
    memset(st, 0, sizeof *st);
    st->lang = lang;
    st->theme = theme;
    st->out = out;
    st->opt = opt;
    st->active = TOK_PLAIN;
    st->color = theme->color;
    st->transform = opt->show_tabs || opt->show_nonprinting;
    if (lang) {
        st->block_start = lang->block_start;
        st->block_end = lang->block_end;
        st->line_comment = lang->line_comment;
        st->block_start_len = lang->block_start ? strlen(lang->block_start) : 0;
        st->block_end_len = lang->block_end ? strlen(lang->block_end) : 0;
        st->line_comment_len = lang->line_comment ? strlen(lang->line_comment) : 0;
        st->special = lang->css || lang->yaml_key || lang->toml_key || lang->make ||
                      lang->ci_keywords;
        lang_kw_init(lang);
    }
}

void lex_line(LexState *st, const char *p, size_t n) {
    if (!st->lang) {
        emit_raw(st, p, n);
        return;
    }
    switch (st->lang->mode) {
        case LM_MARKUP:
            lex_markup_line(st, p, n);
            break;
        case LM_MARKDOWN:
            lex_markdown_line(st, p, n);
            break;
        case LM_GENERIC:
        default:
            if (st->special || st->transform) lex_generic_line(st, p, n);
            else lex_fast_line(st, p, n);
            break;
    }
}

void lex_end_line(LexState *st) {
    if (st->active != TOK_PLAIN) {
        writer_write_inline(st->out, "\x1b[0m", 4);
        st->active = TOK_PLAIN;
    }
}
