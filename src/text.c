#include "ccat.h"

/*
 * Byte-level rendering shared by highlighted and plain output. Applies the
 * cat-style -T and -v transforms without interpreting multibyte text.
 */
void text_emit(Writer *w, const unsigned char *p, size_t n, bool show_tabs, bool show_nonprinting) {
    if (!show_tabs && !show_nonprinting) {
        writer_write(w, p, n);
        return;
    }

    for (size_t i = 0; i < n; i++) {
        unsigned char c = p[i];

        if (c == '\t') {
            if (show_tabs) writer_write(w, "^I", 2);
            else writer_putc(w, '\t');
            continue;
        }
        if (!show_nonprinting) {
            writer_putc(w, c);
            continue;
        }
        if (c < 0x20) {
            char b[2] = {'^', (char)(c + 64)};
            writer_write(w, b, 2);
        } else if (c == 0x7f) {
            writer_write(w, "^?", 2);
        } else if (c >= 0x80) {
            unsigned char d = (unsigned char)(c - 0x80);
            char b[4];
            size_t k = 0;
            b[k++] = 'M';
            b[k++] = '-';
            if (d < 0x20) {
                b[k++] = '^';
                b[k++] = (char)(d + 64);
            } else if (d == 0x7f) {
                b[k++] = '^';
                b[k++] = '?';
            } else {
                b[k++] = (char)d;
            }
            writer_write(w, b, k);
        } else {
            writer_putc(w, c);
        }
    }
}
