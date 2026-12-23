#!/usr/bin/env bash
set -u
cd "$(dirname "$0")/.."

BIN=./ccat
ABS_BIN=$(pwd)/ccat
FIX=tests/fixtures
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

pass=0
fail=0
ok() { pass=$((pass + 1)); }
bad() { fail=$((fail + 1)); printf 'FAIL: %s\n' "$*" >&2; }

strip_ansi() { perl -pe 's/\e\[[0-9;]*m//g'; }
has_ansi() { LC_ALL=C grep -q "$(printf '\033')"; }

# 1. Plain mode is byte-identical to the input for every fixture.
for f in "$FIX"/*; do
  "$BIN" --color=never "$f" > "$TMP/out"
  if cmp -s "$f" "$TMP/out"; then ok; else bad "plain passthrough $f"; fi
done

# 2. Parity with system cat for flags both support.
printf 'alpha\n\n\n\tbeta\nlast' > "$TMP/feat"
printf 'ctrl\001\002\177\tend\n' > "$TMP/ctrl"
printf '\303\251\377\n' > "$TMP/high"
printf 'one\r\ntwo\r\n' > "$TMP/crlf"

run_parity() {
  local file=$1
  shift
  cat "$@" "$file" > "$TMP/ref"
  "$BIN" --color=never "$@" "$file" > "$TMP/out"
  if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "cat parity: $* on $(basename "$file")"; fi
}

for flag in -n -b -s -v -t -e -u; do
  run_parity "$TMP/feat" "$flag"
done
run_parity "$TMP/ctrl" -v
run_parity "$TMP/ctrl" -t
run_parity "$TMP/ctrl" -e

# GNU cat -v also escapes bytes >= 0x80 with M- notation.
"$BIN" --color=never -v "$TMP/high" > "$TMP/out"
printf 'M-CM-)M-^?\n' > "$TMP/ref"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "-v high bytes (GNU M- notation)"; fi
run_parity "$TMP/feat" -n -b
run_parity "$TMP/feat" -n -s
# GNU cat -b -e leaves blank lines as bare $ (BSD pads them).
printf '%6d\talpha$\n$\n$\n%6d\t\tbeta$\n%6d\tlast' 1 2 3 > "$TMP/ref"
"$BIN" --color=never -b -e "$TMP/feat" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "-b -e GNU blank line behavior"; fi
run_parity "$TMP/crlf" -v
run_parity "$TMP/crlf" -n

"$BIN" --color=always -v "$TMP/high" > "$TMP/col"
strip_ansi < "$TMP/col" > "$TMP/out"
printf 'M-CM-)M-^?\n' > "$TMP/ref"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "colored -v high bytes strip"; fi

# 3. GNU-style flags -E, -T, -A.
"$BIN" --color=never -A "$TMP/ctrl" > "$TMP/a"
"$BIN" --color=never -v -E -T "$TMP/ctrl" > "$TMP/b"
if cmp -s "$TMP/a" "$TMP/b"; then ok; else bad "-A equals -vET"; fi

"$BIN" --color=never -e "$TMP/ctrl" > "$TMP/a"
"$BIN" --color=never -v -E "$TMP/ctrl" > "$TMP/b"
if cmp -s "$TMP/a" "$TMP/b"; then ok; else bad "-e equals -vE"; fi

"$BIN" --color=never -t "$TMP/ctrl" > "$TMP/a"
"$BIN" --color=never -v -T "$TMP/ctrl" > "$TMP/b"
if cmp -s "$TMP/a" "$TMP/b"; then ok; else bad "-t equals -vT"; fi

printf 'a\tb\n' > "$TMP/tab"
"$BIN" --color=never -A "$TMP/tab" > "$TMP/out"
printf 'a^Ib$\n' > "$TMP/ref"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "-A exact output"; fi

printf '\n' > "$TMP/blank"
"$BIN" --color=never -E "$TMP/blank" > "$TMP/out"
printf '$\n' > "$TMP/ref"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "-E blank line"; fi

# GNU streaming semantics across files and CRLF -E handling.
printf 'a' > "$TMP/pa"
printf '\n\n' > "$TMP/pb"
printf 'one' > "$TMP/pone"
printf 'two\n' > "$TMP/ptwo"
printf 'a\r\n' > "$TMP/crlf1"
printf 'a\r' > "$TMP/cr_end"
printf '\n' > "$TMP/nl_only"
printf 'a\rb\n' > "$TMP/crmid"

# GNU cat keeps line state across files: continuation gets no new number.
{ printf '%6d\tone' 1; printf 'two\n'; } > "$TMP/ref"
"$BIN" --color=never -n "$TMP/pone" "$TMP/ptwo" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "GNU -n continuation across files"; fi

# -s across files: file1 "a" + file2 "\n\n" => "a\n\n".
printf 'a\n\n' > "$TMP/ref"
"$BIN" --color=never -s "$TMP/pa" "$TMP/pb" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "GNU -s across files without trailing newline"; fi

{ printf '%6d\ta\n' 1; printf '%6d\t\n' 2; } > "$TMP/ref"
"$BIN" --color=never -n -s "$TMP/pa" "$TMP/pb" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "GNU -n -s across files without trailing newline"; fi

printf 'a$\n$\n' > "$TMP/ref"
"$BIN" --color=never -E "$TMP/pa" "$TMP/pb" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "GNU -E closes line across files"; fi

# -E renders CRLF as ^M$; -e does too via -v; -T leaves CR raw.
printf 'a^M$\n' > "$TMP/ref"
"$BIN" --color=never -E "$TMP/crlf1" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "-E CRLF as ^M\$"; fi
"$BIN" --color=never -e "$TMP/crlf1" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "-e CRLF as ^M\$"; fi
printf 'a\r\n' > "$TMP/ref"
"$BIN" --color=never -T "$TMP/crlf1" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "-T leaves CR raw"; fi

# CR at file end followed by newline in next file: ^M$ with -E.
printf 'a^M$\n' > "$TMP/ref"
"$BIN" --color=never -E "$TMP/cr_end" "$TMP/nl_only" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "-E CR across file boundary"; fi

# CR at EOF with -E is flushed raw.
printf 'a\r' > "$TMP/ref"
"$BIN" --color=never -E "$TMP/cr_end" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "-E trailing CR at EOF"; fi

# CR not followed by LF is left raw with -E.
printf 'a\rb$\n' > "$TMP/ref"
"$BIN" --color=never -E "$TMP/crmid" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "-E lone CR raw"; fi

# CR at file end followed by content in next file: raw CR then continuation.
printf 'b\n' > "$TMP/bcontent"
printf 'a\rb$\n' > "$TMP/ref"
"$BIN" --color=never -E "$TMP/cr_end" "$TMP/bcontent" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "-E CR followed by content across files"; fi

# Zero-size regular files (procfs) still read to EOF.
if [ -r /proc/version ]; then
  cat /proc/version > "$TMP/ref"
  "$BIN" --color=never /proc/version > "$TMP/out"
  if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "procfs zero-size regular file"; fi
else
  ok
fi

"$BIN" --color=always -E "$TMP/crlf1" > "$TMP/col"
strip_ansi < "$TMP/col" > "$TMP/out"
printf 'a^M$\n' > "$TMP/ref"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "-E CRLF colored strip"; fi

# Same input/output file protection (append to same file).
printf 'same\n' > "$TMP/same"
cp "$TMP/same" "$TMP/same.orig"
if "$BIN" --color=never "$TMP/same" >> "$TMP/same" 2> "$TMP/err"; then
  bad "same input/output should fail"
else
  ok
fi
if cmp -s "$TMP/same" "$TMP/same.orig" && grep -q "input file is output file" "$TMP/err"; then
  ok
else
  bad "same input/output message/content"
fi

# POSIXLY_CORRECT stops option parsing at first operand.
if POSIXLY_CORRECT=1 "$BIN" --color=never "$TMP/feat" -n > "$TMP/out" 2> "$TMP/err"; then
  bad "POSIXLY_CORRECT should treat -n as file"
else
  ok
fi
grep -q -- "-n" "$TMP/err" && ok || bad "POSIXLY_CORRECT missing file error"

# Long option unique prefixes and ambiguity.
"$BIN" --color=never --squeeze "$TMP/feat" > "$TMP/out"
"$BIN" --color=never -s "$TMP/feat" > "$TMP/ref"
cmp -s "$TMP/ref" "$TMP/out" && ok || bad "long option unique prefix --squeeze"
"$BIN" --color=never --number-n "$TMP/feat" > "$TMP/out"
"$BIN" --color=never -b "$TMP/feat" > "$TMP/ref"
cmp -s "$TMP/ref" "$TMP/out" && ok || bad "long option prefix --number-n"
if "$BIN" --color=never --num "$TMP/feat" > /dev/null 2> "$TMP/err"; then
  bad "ambiguous long option should fail"
else
  ok
fi
grep -q "ambiguous" "$TMP/err" && ok || bad "ambiguous option message"
"$BIN" --color=always --the dracula "$FIX/sample.c" > "$TMP/col"
has_ansi < "$TMP/col" && ok || bad "long option prefix --the"

# -- terminates options; file named -n and stdin via -- -.
printf 'dashfile\n' > "$TMP/-n"
( cd "$TMP" && "$ABS_BIN" --color=never -- -n ) > "$TMP/out"
printf 'dashfile\n' > "$TMP/ref"
cmp -s "$TMP/ref" "$TMP/out" && ok || bad "-- with dash-named file"
printf 'stdin-dash\n' | "$BIN" --color=never -- - > "$TMP/out"
printf 'stdin-dash\n' > "$TMP/ref"
cmp -s "$TMP/ref" "$TMP/out" && ok || bad "-- with stdin operand"

# 4. Multiple files, stdin, and concatenation semantics.
cat "$FIX/sample.c" "$FIX/sample.py" > "$TMP/ref"
"$BIN" --color=never "$FIX/sample.c" "$FIX/sample.py" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "multiple files"; fi

printf 'one' > "$TMP/a"
printf 'two\n' > "$TMP/b"
cat "$TMP/a" "$TMP/b" > "$TMP/ref"
"$BIN" --color=never "$TMP/a" "$TMP/b" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "no trailing newline concatenation"; fi

# GNU cat keeps line state across files: continuation gets no new number.
{ printf '%6d\tone' 1; printf 'two\n'; } > "$TMP/ref"
"$BIN" --color=never -n "$TMP/a" "$TMP/b" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "-n across files without trailing newline"; fi

printf 'x\n' > "$TMP/n1"
printf 'y\n' > "$TMP/n2"
{ printf '%6d\tx\n' 1; printf '%6d\ty\n' 2; } > "$TMP/ref"
"$BIN" --color=never -n "$TMP/n1" "$TMP/n2" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "-n across files with trailing newlines"; fi

{ printf '%6d\tone\n' 1; printf '\n'; printf '%6d\ttwo\n' 2; } > "$TMP/ref"
"$BIN" --color=never -b "$TMP/pone" "$TMP/pb" "$TMP/ptwo" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "GNU -b across files without trailing newline"; fi

printf 'a\0b\n' > "$TMP/nul"
"$BIN" --color=never -v "$TMP/nul" > "$TMP/out"
printf 'a^@b\n' > "$TMP/ref"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "-v NUL as ^@"; fi

printf 'once\n' | "$BIN" --color=never - - > "$TMP/out"
printf 'once\n' > "$TMP/ref"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "repeated stdin operands"; fi

"$BIN" --color=never "$TMP/feat" -n > "$TMP/out"
"$BIN" --color=never -n "$TMP/feat" > "$TMP/ref"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "options after operands"; fi

printf '\n\n\n' > "$TMP/b1"
printf '\n\n' > "$TMP/b2"
# GNU cat -s squeezes blank lines across file boundaries too.
printf '\n' > "$TMP/ref"
"$BIN" --color=never -s "$TMP/b1" "$TMP/b2" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "-s across files"; fi

: > "$TMP/empty"
"$BIN" --color=never "$TMP/empty" > "$TMP/out"
if [ ! -s "$TMP/out" ]; then ok; else bad "empty file output"; fi

cat "$FIX/sample.c" "$FIX/sample.py" > "$TMP/ref"
"$BIN" --color=never "$FIX/sample.c" - < "$FIX/sample.py" > "$TMP/out"
if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "- reads stdin in file list"; fi

"$BIN" < "$FIX/sample.py" > "$TMP/out"
if cmp -s "$FIX/sample.py" "$TMP/out"; then ok; else bad "stdin plain"; fi

# 5. Binary passthrough and long lines.
printf 'abc\000def\n\001\002\377' > "$TMP/bin"
"$BIN" --color=always "$TMP/bin" > "$TMP/out"
if cmp -s "$TMP/bin" "$TMP/out"; then ok; else bad "binary passthrough with color=always"; fi

perl -e 'print "a" x 200000, "\n"' > "$TMP/long"
"$BIN" --color=never "$TMP/long" > "$TMP/out"
if cmp -s "$TMP/long" "$TMP/out"; then ok; else bad "long line passthrough"; fi
"$BIN" --color=always --lang c "$TMP/long" | strip_ansi | cmp -s - "$TMP/long" && ok || bad "long line highlight strip"

# Bulk highlighter across 1 MiB read-chunk boundaries.
perl -e 'print "int main(void) { int x = 0; " x 40000; print "return 0; }\n"' > "$TMP/bigline.c"
"$BIN" --color=never "$TMP/bigline.c" > "$TMP/out"
if cmp -s "$TMP/bigline.c" "$TMP/out"; then ok; else bad "bigline plain"; fi
"$BIN" --color=always "$TMP/bigline.c" > "$TMP/col"
if has_ansi < "$TMP/col" && strip_ansi < "$TMP/col" | cmp -s - "$TMP/bigline.c" &&
   grep -qF $'\x1b[0;38;2;198;120;221mreturn' "$TMP/col"; then
  ok
else
  bad "bigline highlight across chunk boundary"
fi
perl -e 'print "int x = 1; // line\n" x 80000' > "$TMP/bigfile.c"
"$BIN" --color=always "$TMP/bigfile.c" > "$TMP/col"
if has_ansi < "$TMP/col" && strip_ansi < "$TMP/col" | cmp -s - "$TMP/bigfile.c"; then
  ok
else
  bad "bigfile bulk highlight strip"
fi

# Mapped line-mode path must match the read path for all formatting flags.
for flags in -n -b -s -E -T -A -v -e -t; do
  "$BIN" --color=never $flags "$TMP/bigfile.c" > "$TMP/out"
  cat "$TMP/bigfile.c" | "$BIN" --color=never $flags > "$TMP/ref"
  cmp -s "$TMP/ref" "$TMP/out" && ok || bad "mapped/read flag parity $flags"
done
perl -e 'print "line\r\n" x 300000' > "$TMP/bigcrlf"
for flags in -E -e -nE -A; do
  "$BIN" --color=never $flags "$TMP/bigcrlf" > "$TMP/out"
  cat "$TMP/bigcrlf" | "$BIN" --color=never $flags > "$TMP/ref"
  cmp -s "$TMP/ref" "$TMP/out" && ok || bad "mapped CRLF flag parity $flags"
done
"$BIN" --color=always -nE "$TMP/bigfile.c" > "$TMP/col"
strip_ansi < "$TMP/col" > "$TMP/out"
"$BIN" --color=never -nE "$TMP/bigfile.c" > "$TMP/ref"
cmp -s "$TMP/ref" "$TMP/out" && ok || bad "mapped colored flags strip"
"$BIN" --color=always -E "$TMP/bigcrlf" > "$TMP/col"
strip_ansi < "$TMP/col" > "$TMP/out"
"$BIN" --color=never -E "$TMP/bigcrlf" > "$TMP/ref"
cmp -s "$TMP/ref" "$TMP/out" && ok || bad "mapped CRLF colored -E strip"
perl -e 'print "x\n" x 600000; print "one\r"' > "$TMP/bigend"
printf '\n' > "$TMP/nl_only"
"$BIN" --color=never -nE "$TMP/bigend" "$TMP/nl_only" > "$TMP/out"
cat "$TMP/bigend" "$TMP/nl_only" | "$BIN" --color=never -nE > "$TMP/ref"
cmp -s "$TMP/ref" "$TMP/out" && ok || bad "mapped-to-read cross-file CR state"

# Parallel highlighter on >4 MiB files: thread-count invariance.
perl -e 'open my $fh, "<", "tests/fixtures/sample.c" or die; local $/; my $s = <$fh>; print $s x 20000' > "$TMP/par.c"
"$BIN" --color=always "$TMP/par.c" > "$TMP/par_multi"
CCAT_THREADS=1 "$BIN" --color=always "$TMP/par.c" > "$TMP/par_single"
if cmp -s "$TMP/par_multi" "$TMP/par_single" && has_ansi < "$TMP/par_multi" &&
   strip_ansi < "$TMP/par_multi" | cmp -s - "$TMP/par.c"; then
  ok
else
  bad "parallel vs single-thread output"
fi

# A block comment crossing the 2 MiB chunk boundary forces sequential fallback.
perl -e '
my $target = 2*1024*1024;
my $line = "int x = 0;\n";
my $n = int(($target - 40) / length($line));
print $line x $n;
my $used = $n * length($line);
print "/*";
print " " x ($target - 1 - $used - 2);
print "\n still comment */\n";
print "return 0;\n";
print $line x 250000;
' > "$TMP/par_comment.c"
"$BIN" --color=always "$TMP/par_comment.c" > "$TMP/col"
if has_ansi < "$TMP/col" && strip_ansi < "$TMP/col" | cmp -s - "$TMP/par_comment.c" &&
   grep -qF $'\x1b[0;38;2;198;120;221mreturn' "$TMP/col"; then
  ok
else
  bad "parallel comment fallback"
fi
CCAT_THREADS=1 "$BIN" --color=always "$TMP/par_comment.c" > "$TMP/col2"
if cmp -s "$TMP/col" "$TMP/col2"; then ok; else bad "parallel fallback thread invariance"; fi

# Parallel binary detection scans the whole mapped file.
perl -e 'print "int x = 0;\n" x 200000; print "\0"; print "int y = 1;\n" x 200000' > "$TMP/par_bin.c"
"$BIN" --color=always "$TMP/par_bin.c" > "$TMP/out"
cmp -s "$TMP/par_bin.c" "$TMP/out" && ok || bad "parallel binary full scan"

# Python triple-quoted string crossing the 2 MiB chunk boundary.
perl -e '
my $target = 2*1024*1024;
my $line = "x = 1\n";
my $n = int(($target - 40) / length($line));
print $line x $n;
my $used = $n * length($line);
print "\"\"\"";
print " " x ($target - 1 - $used - 3);
print "\n still string \"\"\"\n";
print "print(\"ok\")\n";
print $line x 400000;
' > "$TMP/par_py.py"
"$BIN" --color=always "$TMP/par_py.py" > "$TMP/col"
strip_ansi < "$TMP/col" > "$TMP/out"
cmp -s "$TMP/out" "$TMP/par_py.py" && ok || bad "parallel python triple-string fallback strip"
CCAT_THREADS=1 "$BIN" --color=always "$TMP/par_py.py" > "$TMP/col2"
cmp -s "$TMP/col" "$TMP/col2" && ok || bad "parallel python fallback invariance"

# HTML tag crossing the 2 MiB chunk boundary.
perl -e '
my $target = 2*1024*1024;
my $line = "<p>x</p>\n";
my $n = int(($target - 80) / length($line));
print "<html>\n", $line x $n;
my $used = 7 + $n * length($line);
my $tag = "<div class=\"x\"";
print $tag;
print " " x ($target - 1 - $used - length($tag));
print "\n>";
print "text</div>\n";
print $line x 300000;
' > "$TMP/par.html"
"$BIN" --color=always "$TMP/par.html" > "$TMP/col"
strip_ansi < "$TMP/col" > "$TMP/out"
cmp -s "$TMP/out" "$TMP/par.html" && ok || bad "parallel html tag fallback strip"
CCAT_THREADS=1 "$BIN" --color=always "$TMP/par.html" > "$TMP/col2"
cmp -s "$TMP/col" "$TMP/col2" && ok || bad "parallel html fallback invariance"

# 6. Highlight invariants: ANSI stripping restores the exact input.
printf '<p>a & b</p>\n' > "$TMP/amp.html"
"$BIN" --color=always "$TMP/amp.html" > "$TMP/col"
strip_ansi < "$TMP/col" > "$TMP/out"
cmp -s "$TMP/out" "$TMP/amp.html" && ok || bad "HTML unclosed ampersand"
printf '[unclosed link and `unclosed code\n' > "$TMP/unclosed.md"
"$BIN" --color=always "$TMP/unclosed.md" > "$TMP/col"
strip_ansi < "$TMP/col" > "$TMP/out"
cmp -s "$TMP/out" "$TMP/unclosed.md" && ok || bad "Markdown unclosed constructs"

for f in "$FIX"/*; do
  case "$f" in
    *plain.unknown)
      "$BIN" --color=always "$f" > "$TMP/out"
      if cmp -s "$f" "$TMP/out"; then ok; else bad "unknown extension must stay uncolored"; fi
      continue
      ;;
  esac
  "$BIN" --color=always --theme default "$f" > "$TMP/col"
  if has_ansi < "$TMP/col"; then ok; else bad "no highlight emitted for $f"; fi
  strip_ansi < "$TMP/col" > "$TMP/out"
  if cmp -s "$f" "$TMP/out"; then ok; else bad "strip invariant $f"; fi
done

# 7. Colored output with cat flags strips back to plain output.
for flags in "-n" "-b" "-s" "-E" "-T" "-A" "-nE" "-bE" "-sE"; do
  "$BIN" --color=always $flags "$TMP/feat" > "$TMP/col"
  strip_ansi < "$TMP/col" > "$TMP/out"
  "$BIN" --color=never $flags "$TMP/feat" > "$TMP/ref"
  if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "colored flags $flags"; fi
done

for f in "$FIX/sample.c" "$FIX/sample.py" "$FIX/sample.md"; do
  "$BIN" --color=always -n "$f" | strip_ansi > "$TMP/out"
  cat -n "$f" > "$TMP/ref"
  if cmp -s "$TMP/ref" "$TMP/out"; then ok; else bad "colored -n parity $f"; fi
done

# 8. Themes and color depths.
"$BIN" --list-themes > "$TMP/themes"
count=$(wc -l < "$TMP/themes" | tr -d ' ')
if [ "$count" -ge 5 ]; then ok; else bad "expected at least 5 themes"; fi
while read -r t; do
  "$BIN" --color=always --theme "$t" "$FIX/sample.c" > "$TMP/col"
  if has_ansi < "$TMP/col" && strip_ansi < "$TMP/col" | cmp -s - "$FIX/sample.c"; then
    ok
  else
    bad "theme $t"
  fi
  "$BIN" --color=always --ansi256 --theme "$t" "$FIX/sample.c" > "$TMP/col"
  if has_ansi < "$TMP/col" && strip_ansi < "$TMP/col" | cmp -s - "$FIX/sample.c" &&
     perl -ne 'while (/38;5;(\d+)/g) { exit 1 if $1 > 255 }' "$TMP/col"; then
    ok
  else
    bad "ansi256 theme $t"
  fi
done < "$TMP/themes"

"$BIN" --color=always --theme ccat "$FIX/sample.c" > "$TMP/a"
"$BIN" --color=always --theme default "$FIX/sample.c" > "$TMP/b"
if cmp -s "$TMP/a" "$TMP/b"; then ok; else bad "theme alias ccat"; fi

CCAT_THEME=monokai "$BIN" --color=always "$FIX/sample.c" > "$TMP/col"
if grep -qF $'\x1b[0;38;2;249;38;114m' "$TMP/col"; then ok; else bad "CCAT_THEME env"; fi

"$BIN" --color=always "$FIX/sample.c" > "$TMP/col"
if grep -qF '38;2;' "$TMP/col"; then ok; else bad "truecolor escapes missing"; fi
"$BIN" --color=always --ansi256 "$FIX/sample.c" > "$TMP/col"
if grep -qF '38;5;' "$TMP/col"; then ok; else bad "--ansi256 escapes missing"; fi
strip_ansi < "$TMP/col" | cmp -s - "$FIX/sample.c" && ok || bad "--ansi256 strip invariant"

# 9. Token-specific colors (default theme).
printf '/* c */\n#include <stdio.h>\nint main(void) {\n  const char *s = "hi\\n";\n  return 42; // done\n}\n' > "$TMP/t.c"
"$BIN" --color=always --theme default "$TMP/t.c" > "$TMP/col"

check_contains() {
  local needle=$1 desc=$2
  if grep -qF "$needle" "$TMP/col"; then ok; else bad "token color: $desc"; fi
}
check_contains $'\x1b[0;3;38;2;127;132;142m/*' "comment italic"
check_contains $'\x1b[0;38;2;224;108;117m#include' "preprocessor"
check_contains $'\x1b[0;38;2;229;192;123mint' "type"
check_contains $'\x1b[0;38;2;97;175;239mmain' "function"
check_contains $'\x1b[0;38;2;152;195;121m"' "string"
check_contains $'\x1b[0;38;2;86;182;194m\\n' "escape"
check_contains $'\x1b[0;38;2;198;120;221mreturn' "keyword"
check_contains $'\x1b[0;38;2;209;154;102m42' "number"

printf 'double d = .5;\n' > "$TMP/dot.c"
"$BIN" --color=always --theme default "$TMP/dot.c" > "$TMP/col"
if grep -qF $'\x1b[0;38;2;209;154;102m.5' "$TMP/col"; then ok; else bad "fast lexer leading-dot number"; fi

# 10. Detection: extension, shebang, forced language, stdin.
"$BIN" --color=always "$FIX/sample.py" > "$TMP/col"
if grep -qF $'\x1b[0;38;2;198;120;221mdef' "$TMP/col"; then ok; else bad "python extension detection"; fi

printf '#!/usr/bin/env python3\nimport os\n' > "$TMP/script"
"$BIN" --color=always "$TMP/script" > "$TMP/col"
if grep -qF $'\x1b[0;38;2;198;120;221mimport' "$TMP/col"; then ok; else bad "python shebang detection"; fi

printf '#!/bin/bash\necho hi\n' > "$TMP/script2"
"$BIN" --color=always "$TMP/script2" > "$TMP/col"
if grep -qF $'\x1b[0;38;2;229;192;123mecho' "$TMP/col"; then ok; else bad "shell shebang detection"; fi

"$BIN" --color=always --lang python < "$FIX/sample.py" > "$TMP/col"
if has_ansi < "$TMP/col" && strip_ansi < "$TMP/col" | cmp -s - "$FIX/sample.py"; then
  ok
else
  bad "forced --lang on stdin"
fi
"$BIN" --color=always < "$FIX/sample.py" > "$TMP/col"
if has_ansi < "$TMP/col"; then ok; else bad "stdin shebang highlight"; fi
"$BIN" --color=always --lang c < "$FIX/sample.c" | has_ansi && ok || bad "forced --lang c on stdin"

"$BIN" --color=always --lang none "$FIX/sample.c" > "$TMP/out"
if cmp -s "$FIX/sample.c" "$TMP/out"; then ok; else bad "--lang none"; fi

# 11. Color enablement rules.
if "$BIN" "$FIX/sample.c" | has_ansi; then bad "auto color should be off when piped"; else ok; fi
"$BIN" --color=always "$FIX/sample.c" | has_ansi && ok || bad "--color=always when piped"
"$BIN" --color=always --no-color "$FIX/sample.c" > "$TMP/out"
if cmp -s "$FIX/sample.c" "$TMP/out"; then ok; else bad "--no-color overrides always"; fi
"$BIN" --color=never "$FIX/sample.c" > "$TMP/out"
if cmp -s "$FIX/sample.c" "$TMP/out"; then ok; else bad "--color=never"; fi
"$BIN" --color "$FIX/sample.c" | has_ansi && ok || bad "--color alone forces color"

# 12. CLI help and error handling.
"$BIN" --help > "$TMP/help"
if grep -q "Usage: ccat" "$TMP/help"; then ok; else bad "--help"; fi
"$BIN" --version | grep -q "ccat" && ok || bad "--version"
"$BIN" --list-langs | grep -q "^python" && ok || bad "--list-langs"

expect_fail() {
  local desc=$1
  shift
  if "$BIN" "$@" > /dev/null 2> "$TMP/err"; then
    bad "expected failure: $desc"
  else
    ok
  fi
}
expect_fail "missing file" "$TMP/missing"
if grep -q "ccat:" "$TMP/err"; then ok; else bad "missing file error message"; fi
expect_fail "unknown theme" --theme nope "$FIX/sample.c"
expect_fail "unknown language" --lang nope "$FIX/sample.c"
expect_fail "bad color mode" --color=bogus "$FIX/sample.c"
expect_fail "bad option" -z "$FIX/sample.c"
expect_fail "theme missing argument" --theme
expect_fail "lang missing argument" --lang
expect_fail "boolean long option with argument" --number=x "$FIX/sample.c"

if "$BIN" --color=never "$TMP/missing" "$TMP/feat" > "$TMP/out" 2> "$TMP/err"; then
  bad "missing file should set exit status"
else
  ok
fi
if cmp -s "$TMP/out" "$TMP/feat" && grep -q "missing" "$TMP/err"; then
  ok
else
  bad "missing file continues to next file"
fi

if "$BIN" --color=never "$TMP" > "$TMP/out" 2> "$TMP/err"; then
  bad "directory input should fail"
else
  ok
fi
grep -q "ccat:" "$TMP/err" && ok || bad "directory error message"

if "$BIN" --color=never "$FIX/sample.c" >&- 2> "$TMP/err"; then
  bad "closed stdout should fail"
else
  ok
fi
if [ "$(grep -c 'write error' "$TMP/err")" -eq 1 ]; then ok; else bad "write error reported once"; fi

ln -s "$ABS_BIN" "$TMP/mylink"
if "$TMP/mylink" --color=never "$TMP/missing" > /dev/null 2> "$TMP/err"; then
  bad "symlink invocation missing file should fail"
else
  ok
fi
grep -q "^mylink:" "$TMP/err" && ok || bad "argv[0] program name in errors"

# 13. Binary detection covers the whole non-mmap stream, not just chunk one.
perl -e 'print "int x = 1;\n" x 90000, "\0\1\2\n"' > "$TMP/latebin.c"
"$BIN" --color=always --lang c < "$TMP/latebin.c" > "$TMP/out"
cmp -s "$TMP/latebin.c" "$TMP/out" && ok || bad "late NUL in piped highlight is raw passthrough"

# 14. Unterminated normal strings stop at end of line in every path.
printf 'char *s = "oops\nint main() {}\n' > "$TMP/unterm.c"
"$BIN" --color=always "$TMP/unterm.c" > "$TMP/col"
grep -qF $'\x1b[0;38;2;229;192;123mint' "$TMP/col" && ok || bad "unterminated string bulk stops at EOL"
"$BIN" --color=always -n "$TMP/unterm.c" > "$TMP/col"
grep -qF $'\x1b[0;38;2;229;192;123mint' "$TMP/col" && ok || bad "unterminated string line mode stops at EOL"

# 15. Multiline shell quotes keep string state in line mode too.
printf "echo 'hello\nworld'\necho after\n" > "$TMP/multiline.sh"
"$BIN" --color=always -n "$TMP/multiline.sh" > "$TMP/col"
grep -qF $'\x1b[0;38;2;152;195;121mworld' "$TMP/col" && ok || bad "shell multiline single quote in line mode"

printf '\n%d passed, %d failed\n' "$pass" "$fail"
[ "$fail" -eq 0 ]
