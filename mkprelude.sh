#!/bin/sh
# mkprelude.sh — convert prelude.scm (Scheme source) into prelude.c, a C file
# defining `const char prelude[]` with the source baked in as a string.
#
# Comments (';' to end of line) and blank lines are stripped so they don't
# consume program space in the binary. Each surviving source line becomes
# one concatenated C string literal with a trailing space (so tokens never
# run together across line boundaries).
#
# Usage: sh mkprelude.sh prelude.scm > prelude.c

set -eu

in="${1:-prelude.scm}"

printf '/* Generated from %s by mkprelude.sh — DO NOT EDIT. */\n' "$in"
printf '#include "prelude.h"\n\n'
printf 'const char prelude[] =\n'

# For each line: drop ';' comments, trim, skip blanks, escape \ and ",
# emit as "   ... " with a trailing space inside the quotes.
sed 's/;.*$//' "$in" | while IFS= read -r line; do
  # trim leading/trailing whitespace
  trimmed=$(printf '%s' "$line" | sed 's/^[[:space:]]*//; s/[[:space:]]*$//')
  [ -z "$trimmed" ] && continue
  # escape backslashes then double-quotes
  escaped=$(printf '%s' "$trimmed" | sed 's/\\/\\\\/g; s/"/\\"/g')
  printf '  "%s "\n' "$escaped"
done

printf '  ;\n'
