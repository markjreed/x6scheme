# Aggregate x16emu -memorystats code fetches by function; see profile.sh.
# usage: gawk -v top=N -f profile.gawk x6scheme.dbg x6scheme.lbl base.txt work.txt
# Prints the top N functions by (work - base) reads at CODE addresses, and
# the total for the cc65 runtime routines: those are the names without a
# leading "_" (C functions and the routines in our .s files have one).

# The debug file: the CODE segment's range, and each function scope's start
# (its symbol's value) and size.
FILENAME ~ /\.dbg$/ {
  n = split($2, kv, ",")
  delete f
  for (i = 1; i <= n; i++) {
    eq = index(kv[i], "=")
    f[substr(kv[i], 1, eq - 1)] = substr(kv[i], eq + 1)
  }
  if ($1 == "seg" && f["name"] == "\"CODE\"") {
    code_lo = strtonum(f["start"])
    code_hi = code_lo + strtonum(f["size"])
  } else if ($1 == "sym") {
    symval[f["id"]] = f["val"]
  } else if ($1 == "scope" && f["size"] > 0 && f["sym"] != "") {
    name = f["name"]
    gsub(/"/, "", name)
    scope_sym[name] = f["sym"]
    scope_size[name] = f["size"]
  }
  next
}

# The label file: names for addresses no scope covers (assembly routines).
FILENAME ~ /\.lbl$/ {
  if (!done_scopes) {
    for (name in scope_sym)
      if (scope_sym[name] in symval) {
        start = strtonum(symval[scope_sym[name]])
        for (a = start; a < start + scope_size[name]; a++)
          owner[a] = name
      }
    done_scopes = 1
  }
  a = strtonum("0x" $2)
  name = $3
  sub(/^\./, "", name)
  if (name !~ /^(L[0-9A-F]+|@.*)$/ && a >= code_lo && a < code_hi)
    label[a] = name
  next
}

# The statistics files: base, then work. Only the "system RAM reads"
# section, and only CODE addresses.
FNR == 1 { file++; section = "" }
/^system RAM reads:/ { section = "reads"; next }
/:$/ { section = ""; next }
section == "reads" && $1 == "r" {
  a = strtonum("0x" $2)
  if (a >= code_lo && a < code_hi)
    count[file][a] += $3
}

END {
  nlabels = asorti(label, addrs, "@ind_num_asc")
  for (a in count[2]) {
    d = count[2][a] - ((a in count[1]) ? count[1][a] : 0)
    if (d == 0)
      continue
    if (a in owner) {
      fn = owner[a]
    } else {                    # nearest label at or below a
      fn = "?"
      lo = 1; hi = nlabels
      while (lo <= hi) {
        mid = int((lo + hi) / 2)
        if (addrs[mid] + 0 <= a) { fn = label[addrs[mid]]; lo = mid + 1 }
        else hi = mid - 1
      }
    }
    by_fn[fn] += d
    total += d
  }
  if (total <= 0) {
    print "no code fetches measured (did the work run?)"
    exit 1
  }
  for (fn in by_fn)
    if (fn !~ /^_/ && fn != "?") runtime += by_fn[fn]
  sort = "sort -rn | head -" top
  for (fn in by_fn)
    printf "%10d %5.1f%%  %s\n", by_fn[fn], 100 * by_fn[fn] / total, fn | sort
  close(sort)
  printf "%10d %5.1f%%  (cc65 runtime: all names without a leading _)\n", runtime, 100 * runtime / total
  printf "%10d        code bytes fetched in total\n", total
}
