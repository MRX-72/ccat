CC ?= cc
CFLAGS ?= -O3 -flto -std=c11 -Wall -Wextra -Wpedantic -D_POSIX_C_SOURCE=200809L
LDFLAGS ?=
THREAD_FLAGS ?= -pthread
PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin
MANDIR ?= $(PREFIX)/share/man/man1
BASHCOMPDIR ?= $(PREFIX)/share/bash-completion/completions
ZSHCOMPDIR ?= $(PREFIX)/share/zsh/site-functions
INSTALL ?= install

BIN = ccat
SRC = src/main.c src/writer.c src/text.c src/theme.c src/lang.c src/highlight.c src/stream.c
OBJ = $(SRC:.c=.o)

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(CFLAGS) $(THREAD_FLAGS) $(LDFLAGS) -o $@ $(OBJ)

src/%.o: src/%.c src/ccat.h
	$(CC) $(CFLAGS) $(THREAD_FLAGS) -c -o $@ $<

test: $(BIN)
	bash tests/run.sh

install: $(BIN)
	$(INSTALL) -d "$(DESTDIR)$(BINDIR)"
	$(INSTALL) -m 755 $(BIN) "$(DESTDIR)$(BINDIR)/$(BIN)"
	$(INSTALL) -d "$(DESTDIR)$(MANDIR)"
	$(INSTALL) -m 644 ccat.1 "$(DESTDIR)$(MANDIR)/ccat.1"
	$(INSTALL) -d "$(DESTDIR)$(BASHCOMPDIR)"
	$(INSTALL) -m 644 completions/ccat.bash "$(DESTDIR)$(BASHCOMPDIR)/ccat.bash"
	$(INSTALL) -d "$(DESTDIR)$(ZSHCOMPDIR)"
	$(INSTALL) -m 644 completions/_ccat "$(DESTDIR)$(ZSHCOMPDIR)/_ccat"

uninstall:
	rm -f "$(DESTDIR)$(BINDIR)/$(BIN)" \
	      "$(DESTDIR)$(MANDIR)/ccat.1" \
	      "$(DESTDIR)$(BASHCOMPDIR)/ccat.bash" \
	      "$(DESTDIR)$(ZSHCOMPDIR)/_ccat"

clean:
	rm -f $(BIN) $(OBJ)

.PHONY: all test install uninstall clean
