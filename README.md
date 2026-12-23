# ccat

**`cat` with syntax highlighting — drop-in, byte-exact, and fast.**

`ccat` is a drop-in replacement for `cat` on POSIX systems. Point it at source
code and it highlights the output in your terminal. Pipe it to a file or
another program and it behaves exactly like `cat`: same bytes, same flags, no
surprises. One C11 binary, zero external dependencies.

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![Language: C11](https://img.shields.io/badge/language-C11-555.svg)](#build-and-test)
[![Dependencies: none](https://img.shields.io/badge/dependencies-none-success.svg)](#requirements)
[![CI](https://github.com/MRX-72/ccat/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/MRX-72/ccat/actions/workflows/ci.yml)

![cat compared with ccat](assets/cat-vs-ccat.png)

*Same file, same terminal. Left: `cat`. Right: `ccat --theme dracula`.*

## Contents

- [Why ccat](#why-ccat)
- [Quick start](#quick-start)
- [Features](#features)
- [Usage](#usage)
- [Languages](#languages)
- [Themes](#themes)
- [Performance](#performance)
- [Compatibility](#compatibility)
- [Build and test](#build-and-test)
- [Project layout](#project-layout)
- [Documentation](#documentation)
- [Contributing](#contributing)
- [License](#license)

## Why ccat

- **Drop-in `cat`.** Every common `cat` option works, output is byte-exact
  when color is off, and binary files pass through untouched.
- **Readable at a glance.** 18 languages and 10 themes, with automatic
  detection from extensions, filenames, and shebang lines.
- **Fast on real files.** `mmap` for large regular files, parallel highlighting
  for multi-megabyte sources, and a direct write path when color is off.
- **Tiny and portable.** Plain C11 and POSIX only. No runtimes, no libraries,
  no config files. Builds in seconds.
- **Quietly reliable.** Color only turns on for a terminal, `NO_COLOR` is
  respected, write errors are reported once, and appending a file to itself is
  rejected.

## Quick start

```bash
git clone https://github.com/MRX-72/ccat.git
cd ccat
./install.sh            # installs to ~/.local, no sudo needed
ccat --version
```

Or build and run it straight from the checkout:

```bash
make
./ccat src/highlight.c
```

## Features

- **Full `cat` compatibility.** Supports `-A -b -e -E -n -s -t -T -u -v`,
  long options, `--`, multiple files, and `-` for stdin. Plain output is
  byte-exact, including binary passthrough.
- **Automatic language detection.** Matches by extension, exact filename
  (`Makefile`, `.bashrc`, `Gemfile`, and others), or shebang line.
- **Terminal-aware color.** Truecolor by default, `--ansi256` for 256-color
  terminals, and `--color=auto` so redirected output stays clean.
- **Fast path for large files.** Regular files are mapped with `mmap`; files
  of 4 MiB and up are highlighted in parallel across line-aligned chunks.
- **Clean output transforms.** `-n`, `-b`, `-s`, `-E`, `-T`, and `-v` work
  with or without syntax highlighting.
- **Small, readable source.** Separate modules for languages, themes,
  highlighting, text transforms, output, and streaming.

## Install

### Quick install

```bash
./install.sh          # installs to ~/.local, no sudo needed
sudo ./install.sh     # installs to /usr/local
./install.sh --prefix /opt/ccat
./install.sh --uninstall
```

`install.sh` builds the release binary and installs `ccat`, `ccat.1`, and bash
and zsh completions. Normal users default to `$HOME/.local`; root defaults to
`/usr/local`. Custom binary and man directories can be set with `--bindir` and
`--mandir`.

### Make install

```bash
make
sudo make install
```

`make install` honors standard packaging variables:

| Variable | Default |
|----------|---------|
| `PREFIX` | `/usr/local` |
| `BINDIR` | `$(PREFIX)/bin` |
| `MANDIR` | `$(PREFIX)/share/man/man1` |
| `BASHCOMPDIR` | `$(PREFIX)/share/bash-completion/completions` |
| `ZSHCOMPDIR` | `$(PREFIX)/share/zsh/site-functions` |
| `DESTDIR` | empty, for staged installs |
| `INSTALL` | `install` |

Example staged install for a package:

```bash
make install DESTDIR="$pkgdir" PREFIX=/usr
```

Uninstall with `sudo make uninstall` or `./install.sh --uninstall`.

### Requirements

A C11 compiler, `make`, POSIX threads, and a POSIX system. The Makefile passes
`-pthread` through `THREAD_FLAGS`. The test suite also needs `bash`, `perl`, and
`cmp`.

### Verify and enable completion

```bash
ccat --version
man ccat
```

Bash users can source the installed `ccat.bash`. Zsh users get `_ccat` from
`site-functions` after `compinit`.

## Usage

```bash
ccat file.py                       # highlight when stdout is a terminal
ccat -n --theme dracula main.c     # line numbers and a theme
ccat --color=always file.rs | less -R
ccat --lang python < script        # force language on stdin
ccat --list-langs
ccat --list-themes
```

### `cat` options

```text
-A, --show-all           equivalent to -vET
-b, --number-nonblank    number nonempty output lines, overrides -n
-e                       equivalent to -vE
-E, --show-ends          display $ or ^M$ at end of each line
-n, --number             number all output lines
-s, --squeeze-blank      suppress repeated empty output lines
-t                       equivalent to -vT
-T, --show-tabs          display TAB characters as ^I
-u                       ignored
-v, --show-nonprinting   use ^ and M- notation, except for LFD and TAB
```

### `ccat` options

```text
--color[=WHEN]           auto (default), always, never
--no-color               same as --color=never
--theme NAME             select theme (default: ccat, or $CCAT_THEME)
--ansi256                use 256-color escapes instead of 24-bit
--lang NAME              force language; 'none' disables highlighting
--list-themes            list available themes
--list-langs             list available languages
--help, --version
```

### Environment

| Variable | Effect |
|----------|--------|
| `NO_COLOR` | disables automatic color when set to a non-empty value |
| `CCAT_THEME` | sets the default theme name |
| `CCAT_THREADS` | sets the worker count for large files; `1` disables threading |
| `POSIXLY_CORRECT` | stops option parsing at the first operand |

`--color=always` overrides `NO_COLOR`.

## Languages

| Language | Extensions and filenames |
|----------|--------------------------|
| C | `.c .h` |
| C++ | `.cpp .cc .cxx .c++ .hpp .hh .hxx .h++` |
| Python | `.py .pyw .pyi`, `python` shebang |
| JavaScript | `.js .mjs .cjs .jsx`, `node`, `deno`, and `bun` shebangs |
| TypeScript | `.ts .tsx .mts .cts` |
| JSON | `.json .jsonc` |
| Rust | `.rs` |
| Go | `.go` |
| Shell | `.sh .bash .zsh .ksh`, shell dotfiles and shebangs |
| Java | `.java` |
| Ruby | `.rb .rake .gemspec`, `Rakefile`, `Gemfile` |
| HTML/XML | `.html .htm .xml .svg .xhtml` |
| CSS | `.css .scss .less` |
| YAML | `.yaml .yml` |
| TOML | `.toml` |
| Makefile | `.mk .mak`, `Makefile`, `GNUmakefile`, and related names |
| Markdown | `.md .markdown .mkd` |
| SQL | `.sql` |

Unknown files pass through unhighlighted. Use `--lang NAME` to force a language,
or `--list-langs` to see every name and extension.

## Themes

![ccat themes](assets/themes.png)

*Dracula, Gruvbox, Nord, and GitHub.*

Available themes: `default` (alias `ccat`), `monokai`, `dracula`, `gruvbox`,
`nord`, `solarized-dark`, `solarized-light`, `github`, `catppuccin`, and
`minimal`.

Use `--theme NAME` or `CCAT_THEME=NAME`, or `--list-themes` to print the list.

## Performance

Measured on Apple arm64 with clang 21 and `-O3 -flto`, output redirected to
`/dev/null`:

| Input | `cat` | `ccat --color=never` | `ccat --color=always` |
|-------|-------|----------------------|-----------------------|
| 6 MB C file | 1-8 ms | 2 ms | 5 ms |
| 601 MB C file | 36-96 ms | 4-6 ms | 0.16-0.18 s |

Plain mode maps large regular files and writes directly from the mapping.
Colored mode highlights files of 4 MiB and up in parallel; set
`CCAT_THREADS=1` to force single-threaded output. On the 601 MB sample this runs
at about 3.5 GB/s of input on a 10-core Apple arm64 machine.

### Optimization notes

- Large regular files use `mmap`, so plain mode writes directly from the mapping
  and avoids a read copy. Small files and pipes use a 1 MiB buffer.
- Files of 4 MiB and larger are split at line boundaries into 1 MiB chunks and
  highlighted with up to 16 pthread workers. Workers write into growable memory
  buffers; output is streamed in order. If a multiline comment, string, or tag
  crosses a chunk boundary, remaining chunks fall back to sequential lexing with
  carried state.
- Piped input that may be highlighted is checked for NUL bytes before any output
  is written, so binary streams pass through byte-for-byte.
- Common languages use a dedicated fast lexer with byte-class lookup tables and
  an inlined output pointer. CSS, YAML, TOML, Makefile, and SQL use generic lexer
  hooks.
- Keyword lookup uses a first/last/length signature, a 512-bit Bloom filter, and
  an open-addressed hash table. Non-keywords skip hashing and probing.
- Block and line comments are scanned with `memchr`; identifiers and character
  classes use lookup tables; token output checks buffer capacity once per token.

## Compatibility

`ccat` follows GNU `cat` semantics where BSD and macOS `cat` differ:

- `-v` escapes bytes >= 0x80 with `M-` notation.
- `-s`, `-n`, `-b`, and pending CR state continue across file boundaries,
  including files without a trailing newline.
- `-E` prints `$` only before an actual newline and renders CRLF as `^M$`.
- `-b` overrides `-n`.
- A missing final newline is preserved; `-E` does not append `$` after it.
- Appending a file to itself fails with `input file is output file`.
- `POSIXLY_CORRECT` stops option parsing at the first operand; long options
  accept unique GNU-style prefixes.

## Build and test

```bash
make            # builds ./ccat with -O3 -flto
make test       # runs the test suite
make clean
```

Sanitizer build:

```bash
make clean
make CFLAGS='-O1 -g -std=c11 -Wall -Wextra -Wpedantic -D_POSIX_C_SOURCE=200809L -fsanitize=address,undefined' LDFLAGS='-fsanitize=address,undefined'
bash tests/run.sh
```

`bash tests/run.sh` runs 229 checks covering byte-exact plain passthrough,
parity with system `cat`, GNU flag behavior, binary and long-line handling,
chunk-boundary highlighting, parallel output invariance, ANSI stripping for
every fixture and theme, language detection, and CLI errors. GitHub Actions
runs the suite on Linux, plus a sanitizer build.

## Project layout

| Path | Responsibility |
|------|----------------|
| `src/ccat.h` | Shared types, token kinds, and module interfaces |
| `src/main.c` | CLI parsing, color resolution, and file loop |
| `src/stream.c` | mmap and descriptor I/O, raw copy, parallel chunks, line mode |
| `src/highlight.c` | Fast, generic, markup, and Markdown lexers; token output |
| `src/lang.c` | Language tables, detection, keyword filter and hash table |
| `src/theme.c` | Theme palettes and precomputed SGR escapes |
| `src/text.c` | `-T` and `-v` byte transforms shared by plain and colored paths |
| `src/writer.c` | Buffered file output, growable memory buffers, error handling |
| `tests/run.sh` | Test suite and fixtures |
| `assets/` | README screenshots |
| `ccat.1` | Manual page |
| `completions/` | Bash and zsh completions |
| `install.sh` | Build and install helper |
| `LICENSE` | MIT license |
| `CONTRIBUTING.md` | Development setup and contribution guidelines |
| `CODE_OF_CONDUCT.md` | Community behavior expectations |
| `SECURITY.md` | Private vulnerability reporting |
| `CHANGELOG.md` | Release history |
| `.github/` | CI workflow, issue templates, pull request template |
| `.editorconfig` | Shared editor formatting rules |

Input flows through `mmap` or a chunk reader, optional parallel lexing,
squeeze/number/transform handling, and the output writer. Each language is a
data entry in `src/lang.c`; each theme is a data entry in `src/theme.c`.

## Documentation

- `man ccat` or `ccat.1` for the full manual
- `ccat --help` for a command summary
- `completions/ccat.bash` and `completions/_ccat` for shell completion

## Contributing

Contributions are welcome. See [CONTRIBUTING.md](CONTRIBUTING.md) for build and
test commands, coding guidelines, and the pull request checklist. By
participating, you agree to follow the [Code of Conduct](CODE_OF_CONDUCT.md).
Report security issues privately as described in [SECURITY.md](SECURITY.md).

## License

MIT. See [LICENSE](LICENSE).
