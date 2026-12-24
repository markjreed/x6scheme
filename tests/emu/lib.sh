# Helpers for running the X16 build headless in the emulator. Sourced by
# smoke.sh and measure.sh; run from the repository root.
#
# The emulator pastes a BASIC input file as keystrokes: LOAD and RUN the
# PRG, then one REPL line each. Pasted lines must be under 80 characters.
# (Since ISO mode, v0.2.0, a pasted backquote arrives as ASCII and works.)
# The REPL doesn't echo input, and prints a "> " prompt line
# after each result, which is how output is matched back to input lines.
#
# Input files: one REPL line each; lines starting with ';' are comments.
# A line starting with ".. " continues the previous input (the REPL is
# still reading an unfinished form, so no "> " prompt separates them); the
# marker is stripped before pasting.

X16EMU=${X16EMU:-x16emu}
EMU_OUT=tests/emu/out
EMU_TIMEOUT=${EMU_TIMEOUT:-300}   # safety net only; runs end with poweroff
EMU_FLAGS=${EMU_FLAGS:-}          # extra x16emu options, e.g. -rtc

# emu_run NAME INPUT TRAILER [FILE ...]
#   NAME     base name for tests/emu/out/NAME.{bas,raw}
#   INPUT    file of REPL lines to paste
#   TRAILER  last line to paste: "(poweroff)" for the REPL, or "POWEROFF"
#            if the run ends back in BASIC (e.g. after a panic)
#   FILE     extra files (e.g. .scm sources) to put next to the PRG
# Returns nonzero if the interpreter didn't start (after one retry).
emu_run() {
  name=$1 input=$2 trailer=$3
  shift 3
  root=$EMU_OUT/$name.fsroot
  rm -rf "$root"
  mkdir -p "$root"
  cp x6scheme "$root/X6SCHEME"
  for f in "$@"; do cp "$f" "$root/"; done
  {
    echo 'LOAD"X6SCHEME"'
    echo 'RUN'
    grep -v '^;' "$input" | sed 's/^\.\. //'   # drop comments, continuation marks
    echo "$trailer"
  } > "$EMU_OUT/$name.bas"
  # The interpreter's banner contains "(exit)". Without it the PRG never
  # started (the pasted lines went to BASIC instead), which would look like
  # every test failing; try once more, then report it as what it is.
  emu_once "$root" "$name"
  if ! grep -aq '(exit)' "$EMU_OUT/$name.raw"; then
    echo "($name: the interpreter did not start; retrying)" >&2
    emu_once "$root" "$name"
    if ! grep -aq '(exit)' "$EMU_OUT/$name.raw"; then
      echo "FAIL        $name: the interpreter did not start" \
           "(see $EMU_OUT/$name.raw)" >&2
      return 1
    fi
  fi
}
# one emulator run of tests/emu/out/NAME.bas with fsroot ROOT
emu_once() {
  if command -v timeout > /dev/null 2>&1; then
    timeout "$EMU_TIMEOUT" "$X16EMU" $EMU_FLAGS -fsroot "$1" -bas "$EMU_OUT/$2.bas" \
      -echo -warp > "$EMU_OUT/$2.raw" 2>&1
  else
    "$X16EMU" $EMU_FLAGS -fsroot "$1" -bas "$EMU_OUT/$2.bas" \
      -echo -warp > "$EMU_OUT/$2.raw" 2>&1
  fi
}

# emu_transcript NAME INPUT
#   Pair each REPL input line with the output it produced, as
#       input
#       => output line
#   Reads tests/emu/out/NAME.raw. Output after the last input (the
#   poweroff) is dropped.
emu_transcript() {
  grep -v '^;' "$2" | awk -v raw="$EMU_OUT/$1.raw" '
    /^\.\. / { inputs[n] = inputs[n] "\n" $0; next }   # continuation line
    { inputs[++n] = $0 }
    END {
      started = 0; i = 0
      while ((getline line < raw) > 0) {
        sub(/\r$/, "", line)
        if (!started) { if (line ~ /\(exit\)/) started = 1; continue }
        if (line == "> ") {           # prompt: the next input starts here
          if (++i > n) break
          print inputs[i]
          continue
        }
        if (i == 0 || line == "") continue
        print "=> " line
      }
    }'
}
