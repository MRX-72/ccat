# Changelog

All notable changes to ccat are documented in this file.

The format follows Keep a Changelog, and versions use Semantic Versioning.

## [Unreleased]

## [0.4.0] - 2026-12-22

### Added

- `ccat` command with syntax highlighting for 18 languages and 10 themes.
- Automatic language detection by extension, filename, and shebang.
- GNU-compatible `cat` options: `-A -b -e -E -n -s -t -T -u -v`.
- `--color`, `--theme`, `--ansi256`, `--lang`, `--list-themes`, and
  `--list-langs`.
- `NO_COLOR`, `CCAT_THEME`, `CCAT_THREADS`, and `POSIXLY_CORRECT` support.
- Parallel highlighting for large files with ordered output and sequential
  fallback.
- Manual page, bash and zsh completions, and `install.sh`.
- MIT license, contribution guidelines, code of conduct, security policy, and
  issue templates.
- GitHub Actions CI for Linux, macOS, and sanitizer builds.
- Test suite with 225 checks and sanitizer coverage.
