/*
 * (load 'name) — read and evaluate a Scheme source file from disk.
 *
 * The file is opened on device 8 (the SD card, or the host directory under
 * x16emu -fsroot) and evaluated form by form in the global environment,
 * like the prelude. The name is a symbol: (load 'fizzbuzz.scm), or use
 * |...| for names with spaces or capitals.
 *
 * Text is read a line at a time. Each complete top-level form is evaluated
 * as soon as it has been read, and only the unconsumed text is kept, so the
 * buffer has to hold just one form (LOAD_BUF_SIZE bytes, allocated while
 * loading). Lines may end in LF or CR.
 *
 * Errors: if the file can't be opened, the DOS status message is printed
 * and load fails with "File error". An error inside the file stops the load
 * at that form; "In NAME, line N:" is printed before the REPL reports the
 * error itself.
 */
#include "argcheck.h"
#include "eval.h"
#include "heap.h"
#include "lists.h"
#include "nonstdio.h"
#include "read.h"
#include "symbol.h"
#include "types.h"
#include <cbm.h>
#include <string.h>

#define LOAD_DEVICE     8
#define LOAD_BUF_SIZE   768   /* longest single top-level form, in bytes */
#define LOAD_MAX_DEPTH  4     /* nested loads (a loaded file that loads) */
#define LOAD_LFN_BASE   2     /* logical file / secondary address per depth */
#define CMD_CHANNEL     15
#define ST_EOF          0x40

static unsigned char load_depth = 0;

/* Read the drive's status line ("00, OK,00,00") from the command channel.
   Returns the numeric code (0-19 means OK) and prints the message if it is
   an error. */
static unsigned char check_dos_status(void) {
  static char msg[41];
  unsigned char i = 0, ch, code;
  cbm_k_setlfs(CMD_CHANNEL, LOAD_DEVICE, CMD_CHANNEL);
  cbm_k_setnam("");
  if (cbm_k_open())
    return 255;                     /* no drive */
  cbm_k_chkin(CMD_CHANNEL);
  for (;;) {
    ch = cbm_k_basin();
    if (ch == 13 || ch == 10 || i >= sizeof(msg) - 1)
      break;
    msg[i++] = ch;
    if (cbm_k_readst())
      break;
  }
  msg[i] = '\0';
  cbm_k_clrch();
  cbm_k_close(CMD_CHANNEL);
  clear_status();
  code = (i >= 2 && msg[0] >= '0' && msg[0] <= '9' && msg[1] >= '0' &&
          msg[1] <= '9') ? (msg[0] - '0') * 10 + (msg[1] - '0') : 255;
  if (code >= 20)
    putln(msg);
  return code;
}

/* Append one line from file lfn to buf at *len (without its line end).
   Returns 0 at end of file, 1 if more may follow, -1 on a read error, or
   -2 if the line doesn't fit. */
static signed char read_line(unsigned char lfn, char *buf, unsigned int *len) {
  unsigned char ch, st;
  signed char more = 1;
  cbm_k_chkin(lfn);
  for (;;) {
    ch = cbm_k_basin();
    st = cbm_k_readst();
    if (st & ~ST_EOF) {
      more = -1;
      break;
    }
    if (ch == 10 || ch == 13) {
      if (st & ST_EOF)
        more = 0;
      break;
    }
    if (*len >= LOAD_BUF_SIZE - 2) {   /* room for '\n' and NUL */
      more = -2;
      break;
    }
    buf[(*len)++] = ch;
    if (st & ST_EOF) {
      more = 0;
      break;
    }
  }
  cbm_k_clrch();
  return more;
}

/* Parse and evaluate every complete form in buf[0..*len), then move any
   incomplete trailing form to the front. Returns 0 to keep going, or 1 if
   an error stopped the load (_eval_error is set). */
static char eval_complete_forms(char *buf, unsigned int *len, node_t *env) {
  node_t *expr, *result;
  uint16_t start;
  init_parser(buf);
  for (;;) {
    start = parser_pos();
    expr = read_node();
    if (parse_error() == et_incomplete) {
      *len -= start;                  /* keep the unfinished form */
      memmove(buf, buf + start, *len + 1);
      return 0;
    }
    if (parse_error() != et_ok) {
      _eval_error = parse_error();
      return 1;
    }
    if (!expr) {                      /* everything consumed */
      *len = 0;
      return 0;
    }
    gc_push_root(expr);
    result = eval(expr, env);
    gc_pop_root();
    if (!result && _eval_error)
      return 1;
  }
}

node_t *builtin_load(node_t *args) {
  parser_state_t saved;
  const char *name;
  char *buf;
  unsigned int len = 0, line = 0;
  unsigned char lfn;
  signed char more = 1;
  char failed = 0;

  if (!check_args(args, "s"))
    return NULL;
  if (load_depth >= LOAD_MAX_DEPTH) {
    _eval_error = et_depth;
    return NULL;
  }
  name = sym_name(car(args));

  lfn = LOAD_LFN_BASE + load_depth;
  cbm_k_setlfs(lfn, LOAD_DEVICE, lfn);
  cbm_k_setnam(name);
  if (cbm_k_open() || check_dos_status() >= 20) {
    cbm_k_close(lfn);
    clear_status();
    _eval_error = et_io;
    return NULL;
  }

  buf = mem_take_top(LOAD_BUF_SIZE);  /* from the top of free main RAM */
  if (!buf) {
    cbm_k_close(lfn);
    clear_status();
    putln("Not enough memory to load");
    _eval_error = et_io;
    return NULL;
  }

  ++load_depth;
  parser_save(&saved);               /* we may be inside the REPL's parse */
  while (more > 0) {
    more = read_line(lfn, buf, &len);
    ++line;
    if (more < 0) {
      putln(more == -2 ? "Form too long" : "Read error");
      _eval_error = et_io;
      failed = 1;
      break;
    }
    buf[len++] = '\n';                /* ends the line and any ; comment */
    buf[len] = '\0';
    if (eval_complete_forms(buf, &len, gc_get_base())) {
      failed = 1;
      break;
    }
  }
  if (!failed && len > 0) {
    _eval_error = et_syntax;          /* unbalanced parens at end of file */
    failed = 1;
  }
  parser_restore(&saved);
  --load_depth;

  mem_give_top(buf, LOAD_BUF_SIZE);
  cbm_k_close(lfn);
  clear_status();

  if (failed) {
    fresh_line();
    putstr("In ");
    putstr((char *)name);
    putstr(", line ");
    putint(line);
    putln(":");
    return NULL;
  }
  _eval_error = et_ok;
  gc_seal_request();   /* the library's code becomes permanent at the next gc() */
  return unspecified;
}
