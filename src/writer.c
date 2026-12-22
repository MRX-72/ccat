#include "ccat.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

bool writer_init(Writer *w, int fd) {
    w->fd = fd;
    w->len = 0;
    w->err = 0;
    w->mem = false;
    w->cap = WRITER_BUF_SIZE;
    w->buf = malloc(w->cap);
    if (!w->buf) {
        w->cap = 0;
        w->err = ENOMEM;
        return false;
    }
    return true;
}

bool writer_init_mem(Writer *w) {
    w->fd = -1;
    w->cap = 4096;
    w->buf = malloc(w->cap);
    if (!w->buf) {
        w->cap = 0;
        w->err = ENOMEM;
    } else {
        w->err = 0;
    }
    w->len = 0;
    w->mem = true;
    return w->buf != NULL;
}

void writer_free(Writer *w) {
    free(w->buf);
    w->buf = NULL;
    w->cap = 0;
    w->len = 0;
}

bool writer_flush(Writer *w) {
    if (w->mem) return true;
    if (w->err) return false;
    size_t off = 0;
    while (off < w->len) {
        ssize_t r = write(w->fd, w->buf + off, w->len - off);
        if (r < 0) {
            if (errno == EINTR) continue;
            w->err = errno;
            w->len = 0;
            return false;
        }
        off += (size_t)r;
    }
    w->len = 0;
    return true;
}

static bool writer_grow(Writer *w, size_t need) {
    size_t nc = w->cap ? w->cap : 4096;
    while (nc < need) {
        if (nc > SIZE_MAX / 2) {
            w->err = ENOMEM;
            return false;
        }
        nc *= 2;
    }
    unsigned char *nb = realloc(w->buf, nc);
    if (!nb) {
        w->err = ENOMEM;
        return false;
    }
    w->buf = nb;
    w->cap = nc;
    return true;
}

bool writer_write(Writer *w, const void *data, size_t n) {
    if (w->err) return false;
    if (n == 0) return true;
    if (w->mem) {
        if (n > SIZE_MAX - w->len) {
            w->err = ENOMEM;
            return false;
        }
        if (w->len + n > w->cap && !writer_grow(w, w->len + n)) return false;
        ccat_copy(w->buf + w->len, (const unsigned char *)data, n);
        w->len += n;
        return true;
    }
    const unsigned char *p = data;

    if (n >= w->cap) {
        if (!writer_flush(w)) return false;
        size_t off = 0;
        while (off < n) {
            ssize_t r = write(w->fd, p + off, n - off);
            if (r < 0) {
                if (errno == EINTR) continue;
                w->err = errno;
                return false;
            }
            off += (size_t)r;
        }
        return true;
    }

    if (w->len + n > w->cap) {
        if (!writer_flush(w)) return false;
    }
    ccat_copy(w->buf + w->len, p, n);
    w->len += n;
    return true;
}

bool writer_puts(Writer *w, const char *s) {
    return writer_write(w, s, strlen(s));
}

bool writer_putc(Writer *w, unsigned char c) {
    if (w->err) return false;
    if (w->len == w->cap) {
        if (w->mem) {
            if (!writer_grow(w, w->len + 1)) return false;
        } else if (!writer_flush(w)) {
            return false;
        }
    }
    w->buf[w->len++] = c;
    return true;
}

bool writer_raw(Writer *w, const void *data, size_t n) {
    if (w->mem) return false;
    if (w->err) return false;
    if (!writer_flush(w)) return false;
    const unsigned char *p = data;
    size_t off = 0;
    while (off < n) {
        ssize_t r = write(w->fd, p + off, n - off);
        if (r < 0) {
            if (errno == EINTR) continue;
            w->err = errno;
            return false;
        }
        off += (size_t)r;
    }
    return true;
}
