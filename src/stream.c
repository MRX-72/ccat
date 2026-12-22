#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#endif

#include "ccat.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <unistd.h>
#ifdef __APPLE__
#include <sys/sysctl.h>
#endif

#define IO_CHUNK (1u << 20)
#define MMAP_MIN (1u << 20)
#define PAR_MIN (4u << 20)
#define PAR_CHUNK (1u << 20)
#define PAR_MAX_THREADS 16

typedef struct {
    const Options *opt;
    Theme *theme;
    Writer *out;
    const LangDef *lang;
    LexState lex;
    bool highlight;
    bool color;
    long long lineno;
    int nl_state;
    bool pending_cr;
} Render;

static size_t fmt_lineno(char *buf, long long v) {
    char digits[24];
    int d = 0;
    unsigned long long u = (unsigned long long)v;
    do {
        digits[d++] = (char)('0' + (u % 10));
        u /= 10;
    } while (u);
    size_t k = 0;
    for (int s = d; s < 6; s++) buf[k++] = ' ';
    while (d > 0) buf[k++] = digits[--d];
    buf[k++] = '\t';
    return k;
}

static void emit_number(Render *r) {
    char buf[32];
    size_t m = fmt_lineno(buf, r->lineno);
    if (r->color) {
        writer_write_inline(r->out, r->theme->sgr[TOK_LINENO], r->theme->sgr_len[TOK_LINENO]);
        writer_write_inline(r->out, buf, m);
        writer_write_inline(r->out, "\x1b[0m", 4);
    } else {
        writer_write_inline(r->out, buf, m);
    }
}

static void process_line(Render *r, const char *p, size_t n, bool has_nl) {
    const Options *o = r->opt;

    if (r->pending_cr) {
        if (has_nl && n == 0) {
            writer_write_inline(r->out, "^M", 2);
            r->pending_cr = false;
            r->nl_state = 0;
            if (o->show_ends) writer_putc_inline(r->out, '$');
            writer_putc_inline(r->out, '\n');
            return;
        }
        writer_putc_inline(r->out, '\r');
        r->pending_cr = false;
    }

    if (n == 0) {
        if (!has_nl) return;
        if (r->nl_state == -1) {
            r->nl_state = 0;
            if (o->show_ends) writer_putc_inline(r->out, '$');
            writer_putc_inline(r->out, '\n');
            return;
        }
        if (++r->nl_state > 0) {
            if (r->nl_state >= 2) {
                r->nl_state = 2;
                if (o->squeeze_blank) return;
            }
            if (o->number && !o->number_nonblank) {
                r->lineno++;
                emit_number(r);
            }
            if (o->show_ends) writer_putc_inline(r->out, '$');
            writer_putc_inline(r->out, '\n');
        }
        return;
    }

    if (r->nl_state >= 0) {
        if (o->number || o->number_nonblank) {
            r->lineno++;
            emit_number(r);
        }
        r->nl_state = -1;
    }

    size_t content = n;
    bool crlf = false;
    bool defer_cr = false;
    if (o->show_ends && !o->show_nonprinting && p[n - 1] == '\r') {
        if (has_nl) {
            crlf = true;
            content = n - 1;
        } else {
            defer_cr = true;
            content = n - 1;
        }
    }

    if (content > 0) {
        if (r->highlight) {
            lex_line(&r->lex, p, content);
            lex_end_line(&r->lex);
        } else if (o->show_tabs || o->show_nonprinting) {
            text_emit(r->out, (const unsigned char *)p, content, o->show_tabs, o->show_nonprinting);
        } else {
            writer_write_inline(r->out, p, content);
        }
    }

    if (crlf) writer_write_inline(r->out, "^M", 2);
    if (defer_cr) {
        r->pending_cr = true;
        return;
    }

    if (has_nl) {
        r->nl_state = 0;
        if (o->show_ends) writer_putc_inline(r->out, '$');
        writer_putc_inline(r->out, '\n');
    }
}

static bool append_bytes(char **buf, size_t *len, size_t *cap, const char *p, size_t n) {
    if (n > SIZE_MAX - *len) return false;
    if (*len + n > *cap) {
        size_t nc = *cap ? *cap * 2 : 4096;
        while (nc < *len + n) {
            if (nc > SIZE_MAX / 2) return false;
            nc *= 2;
        }
        char *nb = realloc(*buf, nc);
        if (!nb) return false;
        *buf = nb;
        *cap = nc;
    }
    memcpy(*buf + *len, p, n);
    *len += n;
    return true;
}

static const LangDef *detect_lang(const Options *o, const char *path,
                                  const char *first, size_t first_len) {
    if (o->lang_name) {
        if (strcmp(o->lang_name, "none") == 0 || strcmp(o->lang_name, "plain") == 0 ||
            strcmp(o->lang_name, "text") == 0) {
            return NULL;
        }
        return lang_by_name(o->lang_name);
    }
    if (strcmp(path, "-") != 0) {
        const LangDef *l = lang_by_filename(path);
        if (l) return l;
    }
    if (first_len >= 2 && first[0] == '#' && first[1] == '!') {
        size_t fl = 0;
        while (fl < first_len && first[fl] != '\n' && first[fl] != '\r') fl++;
        return lang_by_shebang(first, fl);
    }
    return NULL;
}

static ssize_t read_retry(int fd, void *buf, size_t n) {
    for (;;) {
        ssize_t r = read(fd, buf, n);
        if (r >= 0) return r;
        if (errno != EINTR) return -1;
    }
}

/* Returns 0 on success, -1 on read error (errno set), -2 on write error. */
static int raw_copy(StreamState *s, int fd, const unsigned char *first, size_t first_n) {
    Writer *w = s->out;
    if (first_n > 0 && !writer_raw(w, first, first_n)) return -2;

    for (;;) {
        ssize_t n = read_retry(fd, s->io_buf, s->io_cap);
        if (n < 0) return -1;
        if (n == 0) break;
        if (!writer_raw(w, s->io_buf, (size_t)n)) return -2;
    }
    return 0;
}

void stream_init(StreamState *s, const Options *opt, Theme *theme, Writer *out) {
    memset(s, 0, sizeof *s);
    s->opt = opt;
    s->theme = theme;
    s->out = out;
    s->nl_state = 0;
    s->pending_cr = false;
}

void stream_finish(StreamState *s) {
    if (s->pending_cr) {
        writer_putc_inline(s->out, '\r');
        s->pending_cr = false;
    }
}

void stream_free(StreamState *s) {
    free(s->io_buf);
    free(s->line);
    s->io_buf = NULL;
    s->line = NULL;
    s->io_cap = 0;
    s->line_len = 0;
    s->line_cap = 0;
}

static int report_copy_error(const char *path, int rc, Writer *w, int read_errno) {
    (void)w;
    if (rc == -1) {
        fprintf(stderr, "%s: %s: %s\n", ccat_prog, path, strerror(read_errno));
        return -1;
    }
    return rc == -2 ? -1 : 0;
}

static int stream_highlight_bulk(StreamState *s, int fd, size_t first_n,
                                 LexState *lex, const char *path) {
    unsigned char *buf = s->io_buf;
    size_t n = first_n;
    bool oom = false;
    bool read_err = false;
    int read_errno = 0;
    s->line_len = 0;

    while (n > 0) {
        size_t pos = 0;
        if (s->line_len > 0) {
            unsigned char *nl = memchr(buf, '\n', n);
            if (!nl) {
                if (!append_bytes(&s->line, &s->line_len, &s->line_cap, (const char *)buf, n)) {
                    oom = true;
                    break;
                }
                pos = n;
            } else {
                size_t seg = (size_t)(nl - buf) + 1;
                if (!append_bytes(&s->line, &s->line_len, &s->line_cap, (const char *)buf, seg)) {
                    oom = true;
                    break;
                }
                lex_line(lex, s->line, s->line_len);
                s->line_len = 0;
                pos = seg;
            }
        }
        if (!oom && pos < n) {
            size_t cut = n;
            while (cut > pos && buf[cut - 1] != '\n') cut--;
            if (cut > pos) {
                lex_line(lex, (const char *)(buf + pos), cut - pos);
                pos = cut;
            }
            if (pos < n) {
                if (!append_bytes(&s->line, &s->line_len, &s->line_cap,
                                  (const char *)(buf + pos), n - pos)) {
                    oom = true;
                    break;
                }
            }
        }
        ssize_t got = read_retry(fd, buf, s->io_cap);
        if (got < 0) {
            read_err = true;
            read_errno = errno;
            break;
        }
        n = (size_t)got;
    }

    if (!oom && s->line_len > 0) {
        lex_line(lex, s->line, s->line_len);
        s->line_len = 0;
    }
    lex_end_line(lex);

    if (oom) {
        fprintf(stderr, "%s: out of memory\n", ccat_prog);
        return -1;
    }
    if (read_err) {
        fprintf(stderr, "%s: %s: %s\n", ccat_prog, path, strerror(read_errno));
        return -1;
    }
    return 0;
}

typedef struct {
    const char *data;
    size_t len;
    const LangDef *lang;
    Theme *theme;
    const Options *opt;
    Writer out;
    int end_block;
    char end_str_char;
    bool end_str_triple;
    bool end_str_raw;
    bool end_in_tag;
    bool end_tag_name;
    bool failed;
} LexJob;

static void *lex_job_run(void *arg) {
    LexJob *j = (LexJob *)arg;
    j->out.len = 0;
    LexState lex;
    lex_init(&lex, j->lang, j->theme, &j->out, j->opt);
    lex_line(&lex, j->data, j->len);
    lex_end_line(&lex);
    j->end_block = lex.block_depth;
    j->end_str_char = lex.str_char;
    j->end_str_triple = lex.str_triple;
    j->end_str_raw = lex.str_raw;
    j->end_in_tag = lex.in_tag;
    j->end_tag_name = lex.tag_name;
    j->failed = (lex.block_depth != 0 || lex.str_char != 0 || lex.in_tag);
    return NULL;
}

static size_t find_line_boundary(const char *data, size_t start, size_t target, size_t len) {
    if (target >= len) return len;
    size_t pos = target;
    while (pos > start && data[pos - 1] != '\n') pos--;
    if (pos > start) return pos;
    const char *nl = memchr(data + target, '\n', len - target);
    if (nl) return (size_t)(nl - data) + 1;
    return len;
}

static size_t *build_boundaries(const char *data, size_t len, size_t *out_n) {
    size_t cap = len / PAR_CHUNK + 8;
    size_t *starts = malloc(cap * sizeof *starts);
    if (!starts) return NULL;
    size_t n = 0;
    starts[n++] = 0;
    while (starts[n - 1] < len) {
        size_t prev = starts[n - 1];
        size_t target = prev + PAR_CHUNK;
        if (target < prev || target > len) target = len;
        size_t b = find_line_boundary(data, prev, target, len);
        if (b <= prev) b = len;
        if (n == cap) {
            if (cap > SIZE_MAX / 2) {
                free(starts);
                return NULL;
            }
            size_t nc = cap * 2;
            size_t *ns = realloc(starts, nc * sizeof *ns);
            if (!ns) {
                free(starts);
                return NULL;
            }
            starts = ns;
            cap = nc;
        }
        starts[n++] = b;
    }
    *out_n = n - 1;
    return starts;
}

/* Returns 0 when handled, 1 when caller should run single-threaded, -1 on error. */
static int cpu_count(void) {
#ifdef __APPLE__
    int n = 0;
    size_t sz = sizeof n;
    if (sysctlbyname("hw.ncpu", &n, &sz, NULL, 0) == 0 && n > 0) return n;
    return 1;
#else
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    return n > 0 ? (int)n : 1;
#endif
}

static int configured_threads(void) {
    int threads = cpu_count();
    if (threads > PAR_MAX_THREADS) threads = PAR_MAX_THREADS;
    const char *env = getenv("CCAT_THREADS");
    if (env && *env) {
        char *endp = NULL;
        long v = strtol(env, &endp, 10);
        if (endp != env && v >= 1) threads = v > 64 ? 64 : (int)v;
    }
    return threads;
}

typedef struct {
    const char *data;
    size_t len;
    bool found;
} NulJob;

static void *nul_job_run(void *arg) {
    NulJob *j = (NulJob *)arg;
    j->found = memchr(j->data, 0, j->len) != NULL;
    return NULL;
}

static bool mapped_has_nul(const char *data, size_t len) {
    int threads = configured_threads();
    if (len < PAR_MIN || threads <= 1) return memchr(data, 0, len) != NULL;
    if (threads > PAR_MAX_THREADS) threads = PAR_MAX_THREADS;
    NulJob jobs[PAR_MAX_THREADS];
    pthread_t tids[PAR_MAX_THREADS];
    bool started[PAR_MAX_THREADS];
    size_t slice = (len + (size_t)threads - 1) / (size_t)threads;
    int count = 0;
    for (int t = 0; t < threads; t++) {
        size_t off = (size_t)t * slice;
        if (off >= len) break;
        size_t l = len - off;
        if (l > slice) l = slice;
        jobs[count].data = data + off;
        jobs[count].len = l;
        jobs[count].found = false;
        started[count] = false;
        if (pthread_create(&tids[count], NULL, nul_job_run, &jobs[count]) == 0) {
            started[count] = true;
        } else {
            nul_job_run(&jobs[count]);
        }
        count++;
    }
    bool found = false;
    for (int t = 0; t < count; t++) {
        if (started[t]) pthread_join(tids[t], NULL);
        if (jobs[t].found) found = true;
    }
    return found;
}

static int stream_highlight_parallel(StreamState *s, const char *data, size_t len,
                                     const LangDef *lang, const Options *o) {
    int threads = configured_threads();
    if (len < PAR_MIN) return 1;

    size_t nchunks = 0;
    size_t *starts = build_boundaries(data, len, &nchunks);
    if (!starts) {
        fprintf(stderr, "%s: out of memory\n", ccat_prog);
        return -1;
    }
    if (nchunks < 2) {
        free(starts);
        return 1;
    }
    for (size_t c = 0; c < nchunks; c++) {
        if (starts[c + 1] - starts[c] > (8u << 20)) {
            free(starts);
            return 1;
        }
    }
    if (threads > (int)nchunks) threads = (int)nchunks;

    LexState dummy;
    lex_init(&dummy, lang, s->theme, s->out, o);

    LexJob *jobs = calloc((size_t)threads, sizeof *jobs);
    pthread_t *tids = malloc((size_t)threads * sizeof *tids);
    bool *started = calloc((size_t)threads, sizeof *started);
    if (!jobs || !tids || !started) {
        free(jobs);
        free(tids);
        free(started);
        free(starts);
        fprintf(stderr, "%s: out of memory\n", ccat_prog);
        return -1;
    }
    for (int t = 0; t < threads; t++) {
        writer_init_mem(&jobs[t].out);
        if (jobs[t].out.err) {
            for (int u = 0; u <= t; u++) writer_free(&jobs[u].out);
            free(jobs);
            free(tids);
            free(started);
            free(starts);
            fprintf(stderr, "%s: out of memory\n", ccat_prog);
            return -1;
        }
        jobs[t].lang = lang;
        jobs[t].theme = s->theme;
        jobs[t].opt = o;
    }

    size_t idx = 0;
    int result = 0;
    while (idx < nchunks && result == 0) {
        int count = 0;
        while (count < threads && idx + (size_t)count < nchunks) {
            LexJob *j = &jobs[count];
            j->data = data + starts[idx + (size_t)count];
            j->len = starts[idx + (size_t)count + 1] - starts[idx + (size_t)count];
            j->out.len = 0;
            j->out.err = 0;
            j->failed = false;
            if (threads == 1) {
                started[count] = false;
                lex_job_run(j);
            } else if (pthread_create(&tids[count], NULL, lex_job_run, j) == 0) {
                started[count] = true;
            } else {
                started[count] = false;
                lex_job_run(j);
            }
            count++;
        }
        for (int c = 0; c < count; c++) {
            if (started[c]) pthread_join(tids[c], NULL);
        }
        bool any_err = false;
        for (int c = 0; c < count; c++) {
            if (jobs[c].out.err) {
                any_err = true;
                break;
            }
        }
        if (any_err) {
            result = -1;
            break;
        }
        for (int c = 0; c < count; c++) {
            LexJob *j = &jobs[c];
            if (j->out.len > 0 && !writer_raw(s->out, j->out.buf, j->out.len)) {
                result = -2;
                break;
            }
            size_t ci = idx + (size_t)c;
            if (j->failed && ci + 1 < nchunks) {
                size_t next = starts[ci + 1];
                LexState fb;
                lex_init(&fb, lang, s->theme, s->out, o);
                fb.block_depth = j->end_block;
                fb.str_char = j->end_str_char;
                fb.str_triple = j->end_str_triple;
                fb.str_raw = j->end_str_raw;
                fb.in_tag = j->end_in_tag;
                fb.tag_name = j->end_tag_name;
                lex_line(&fb, data + next, len - next);
                lex_end_line(&fb);
                result = 0;
                idx = nchunks;
                break;
            }
        }
        if (result == 0) idx += (size_t)count;
    }

    for (int t = 0; t < threads; t++) writer_free(&jobs[t].out);
    free(jobs);
    free(tids);
    free(started);
    free(starts);

    if (result == -1) {
        fprintf(stderr, "%s: out of memory\n", ccat_prog);
        return -1;
    }
    if (result == -2) return -1;
    return 0;
}

static int mapped_copy(Writer *w, const char *data, size_t len) {
    size_t off = 0;
    while (off < len) {
        size_t chunk = len - off;
        if (chunk > (16u << 20)) chunk = 16u << 20;
        if (!writer_raw(w, data + off, chunk)) return -2;
        off += chunk;
    }
    return 0;
}

int stream_file(StreamState *s, const char *path) {
    bool is_stdin = strcmp(path, "-") == 0;
    int fd = is_stdin ? STDIN_FILENO : open(path, O_RDONLY);
    if (fd < 0) {
        fprintf(stderr, "%s: %s: %s\n", ccat_prog, path, strerror(errno));
        return -1;
    }

    struct stat istat;
    bool have_istat = fstat(fd, &istat) == 0;
    if (have_istat) {
        struct stat ostat;
        if (fstat(s->out->fd, &ostat) == 0 &&
            S_ISREG(istat.st_mode) && S_ISREG(ostat.st_mode) &&
            istat.st_dev == ostat.st_dev && istat.st_ino == ostat.st_ino) {
            off_t in_pos = lseek(fd, 0, SEEK_CUR);
            if (in_pos >= 0) {
                int fl = fcntl(s->out->fd, F_GETFL);
                int whence = (fl >= 0 && (fl & O_APPEND)) ? SEEK_END : SEEK_CUR;
                off_t out_pos = lseek(s->out->fd, 0, whence);
                if (out_pos >= 0 && in_pos < out_pos) {
                    fprintf(stderr, "%s: %s: input file is output file\n", ccat_prog, path);
                    if (!is_stdin) close(fd);
                    return -1;
                }
            }
        }
    }

    const Options *o = s->opt;
    bool transforms = o->number || o->number_nonblank || o->squeeze_blank ||
                      o->show_ends || o->show_tabs || o->show_nonprinting;

    if (!is_stdin && have_istat && S_ISREG(istat.st_mode) &&
        istat.st_size >= (off_t)MMAP_MIN) {
        size_t map_len = (size_t)istat.st_size;
        void *map = mmap(NULL, map_len, PROT_READ, MAP_PRIVATE, fd, 0);
        if (map != MAP_FAILED) {
            const char *data = (const char *)map;
            int rc = 0;
            if (!transforms && !s->theme->color) {
                rc = mapped_copy(s->out, data, map_len);
            } else {
                size_t probe = map_len < IO_CHUNK ? map_len : IO_CHUNK;
                const LangDef *lang = s->theme->color
                    ? detect_lang(o, path, data, probe)
                    : NULL;
                bool binary = lang && mapped_has_nul(data, map_len);
                bool highlight = lang && s->theme->color && !binary;
                if (!transforms && !highlight) {
                    rc = mapped_copy(s->out, data, map_len);
                } else if (highlight && !transforms && lang->mode != LM_MARKDOWN && !lang->make) {
                    int pr = stream_highlight_parallel(s, data, map_len, lang, o);
                    if (pr == 1) {
                        LexState lex;
                        lex_init(&lex, lang, s->theme, s->out, o);
                        lex_line(&lex, data, map_len);
                        lex_end_line(&lex);
                    } else if (pr < 0) {
                        munmap(map, map_len);
                        close(fd);
                        return -1;
                    }
                } else {
                    Render r;
                    memset(&r, 0, sizeof r);
                    r.opt = o;
                    r.theme = s->theme;
                    r.out = s->out;
                    r.lang = lang;
                    r.color = s->theme->color;
                    r.lineno = s->lineno;
                    r.nl_state = s->nl_state;
                    r.pending_cr = s->pending_cr;
                    r.highlight = highlight;
                    if (highlight) lex_init(&r.lex, lang, s->theme, s->out, o);
                    size_t pos = 0;
                    while (pos < map_len) {
                        const char *nl = memchr(data + pos, '\n', map_len - pos);
                        if (nl) {
                            size_t seg = (size_t)(nl - (data + pos));
                            process_line(&r, data + pos, seg, true);
                            pos += seg + 1;
                        } else {
                            process_line(&r, data + pos, map_len - pos, false);
                            pos = map_len;
                        }
                    }
                    s->lineno = r.lineno;
                    s->nl_state = r.nl_state;
                    s->pending_cr = r.pending_cr;
                    s->line_len = 0;
                }
            }
            munmap(map, map_len);
            close(fd);
            return rc == 0 ? 0 : -1;
        }
    }

    if (!s->io_buf) {
        s->io_buf = malloc(IO_CHUNK);
        if (!s->io_buf) {
            fprintf(stderr, "%s: out of memory\n", ccat_prog);
            if (!is_stdin) close(fd);
            return -1;
        }
        s->io_cap = IO_CHUNK;
    }

    /* No highlighting and no cat transforms: pure raw copy fast path. */
    if (!transforms && !s->theme->color) {
        int rc = raw_copy(s, fd, NULL, 0);
        int err = errno;
        if (!is_stdin) close(fd);
        return report_copy_error(path, rc, s->out, err);
    }

    ssize_t first = read_retry(fd, s->io_buf, s->io_cap);
    if (first < 0) {
        int err = errno;
        if (!is_stdin) close(fd);
        fprintf(stderr, "%s: %s: %s\n", ccat_prog, path, strerror(err));
        return -1;
    }

    const LangDef *lang = s->theme->color
        ? detect_lang(o, path, (const char *)s->io_buf, (size_t)first)
        : NULL;
    bool binary = false;
    if (lang) binary = memchr(s->io_buf, 0, (size_t)first) != NULL;
    bool highlight = lang && s->theme->color && !binary;

    if (!transforms && !highlight) {
        int rc = raw_copy(s, fd, s->io_buf, (size_t)first);
        int err = errno;
        if (!is_stdin) close(fd);
        return report_copy_error(path, rc, s->out, err);
    }

    /* Fast path: highlighting only, no per-line cat transforms. */
    if (highlight && !transforms && lang->mode != LM_MARKDOWN && !lang->make) {
        LexState lex;
        lex_init(&lex, lang, s->theme, s->out, o);
        int rc = stream_highlight_bulk(s, fd, (size_t)first, &lex, path);
        if (!is_stdin) close(fd);
        return rc;
    }

    Render r;
    memset(&r, 0, sizeof r);
    r.opt = o;
    r.theme = s->theme;
    r.out = s->out;
    r.lang = lang;
    r.color = s->theme->color;
    r.lineno = s->lineno;
    r.nl_state = s->nl_state;
    r.pending_cr = s->pending_cr;
    r.highlight = highlight;
    if (highlight) lex_init(&r.lex, lang, s->theme, s->out, o);

    s->line_len = 0;
    bool oom = false;
    bool read_err = false;
    int read_errno = 0;
    size_t n = (size_t)first;
    unsigned char *buf = s->io_buf;

    while (n > 0 && !read_err && !oom) {
        size_t pos = 0;
        while (pos < n) {
            unsigned char *nl = memchr(buf + pos, '\n', n - pos);
            if (nl) {
                size_t seg = (size_t)(nl - (buf + pos));
                if (s->line_len == 0) {
                    process_line(&r, (const char *)(buf + pos), seg, true);
                } else {
                    if (!append_bytes(&s->line, &s->line_len, &s->line_cap,
                                      (const char *)(buf + pos), seg)) {
                        oom = true;
                        break;
                    }
                    process_line(&r, s->line, s->line_len, true);
                    s->line_len = 0;
                }
                pos += seg + 1;
            } else {
                if (!append_bytes(&s->line, &s->line_len, &s->line_cap,
                                  (const char *)(buf + pos), n - pos)) {
                    oom = true;
                    break;
                }
                pos = n;
            }
        }
        if (oom || read_err) break;
        ssize_t got = read_retry(fd, buf, s->io_cap);
        if (got < 0) {
            read_err = true;
            read_errno = errno;
            break;
        }
        n = (size_t)got;
        if (n == 0) break;
    }
    if (s->line_len > 0 && !oom) process_line(&r, s->line, s->line_len, false);

    s->lineno = r.lineno;
    s->nl_state = r.nl_state;
    s->pending_cr = r.pending_cr;
    s->line_len = 0;
    if (!is_stdin) close(fd);

    if (oom) {
        fprintf(stderr, "%s: out of memory\n", ccat_prog);
        return -1;
    }
    if (read_err) {
        fprintf(stderr, "%s: %s: %s\n", ccat_prog, path, strerror(read_errno));
        return -1;
    }
    return 0;
}
