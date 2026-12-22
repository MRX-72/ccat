# Contributing to ccat

Thanks for considering a contribution. `ccat` is a small C11 utility with no
external dependencies, so changes should stay focused, portable, and easy to
audit.

## Reporting bugs

Open an issue with:

- OS, compiler, and `ccat --version`
- the exact command and a minimal input file or reproducer
- actual output and expected output
- whether color was forced with `--color=always`

Report security issues privately as described in [SECURITY.md](SECURITY.md).

## Making changes

1. Fork the repository and create a branch from `main`.
2. Build with `make` and run `make test`.
3. Add or update tests in `tests/run.sh` for behavior changes.
4. Update `README.md`, `ccat.1`, and `CHANGELOG.md` when user-facing behavior
   changes.
5. Commit with a clear message and open a pull request.

## Development checks

```bash
make
make test
```

Sanitizer run:

```bash
make clean
make CFLAGS='-O1 -g -std=c11 -Wall -Wextra -Wpedantic -D_POSIX_C_SOURCE=200809L -fsanitize=address,undefined' LDFLAGS='-fsanitize=address,undefined'
bash tests/run.sh
```

## Guidelines

- Keep the project dependency-free and C11/POSIX compatible.
- Preserve byte-exact plain output and GNU `cat` compatibility.
- Match the existing code style and keep unrelated changes out of a pull
  request.
- Add a language by updating `src/lang.c` and the tables in `README.md`.
- Add a theme by updating `src/theme.c` and the theme list in `README.md`.
- Avoid regressions in parallel highlighting; single-thread and multi-thread
  output must match.

## Code of conduct

By participating, you agree to follow the [Code of Conduct](CODE_OF_CONDUCT.md).
