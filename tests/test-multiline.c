/*
 * Reproduce the REPL multi-line continuation logic on the host, feeding
 * lines from an array instead of the keyboard, to see where a multi-line
 * def produces a syntax error.
 */
#include "environment.h"
#include "eval.h"
#include "heap.h"
#include "lists.h"
#include "read.h"
#include "symbol.h"
#include "types.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void chrout(unsigned char ch) { putchar(ch); }
void putstr(char *s) { fputs(s, stdout); }
void putln(char *s) { fputs(s, stdout); putchar('\n'); }
void putlong(long v) { printf("%ld", v); }
void debug_printf(char *fmt, ...) { (void)fmt; }
void debug_putc(char ch) { (void)ch; }
void debug_puts(char *s) { (void)s; }
void dump_ast(node_t *n, char l) { (void)n; (void)l; }
void panic(char *m) { fprintf(stderr, "PANIC: %s\n", m); exit(2); }
void load_builtins(node_t *env) { (void)env; }

#define INPUT_BUF_SIZE 640

/* Each scenario is a NULL-terminated run of lines; scenarios are separated
   by an empty-string sentinel "". We just concatenate here into one stream
   and reset between scenarios in main via multiple passes. For simplicity
   this harness runs ONE scenario; set via argv or edit `lines`. */
static const char *lines[] = {
  "(def square",
  "  (lambda (x)",
  "    (* x x)))",
  NULL
};
static int line_i = 0;

/* Stand-in for getline(): copies the next scripted line into dst. */
static char *next_line(char *dst, int size) {
  const char *s;
  if (!lines[line_i]) return NULL;
  s = lines[line_i++];
  strncpy(dst, s, size - 1);
  dst[size - 1] = '\0';
  printf("[line] \"%s\"\n", dst);
  return dst;
}

int main(void) {
  char buffer[INPUT_BUF_SIZE];
  char linebuf[81];
  char *tail;
  node_t *expr, *result = nil;
  node_t *env = make_env(nil);
  eval_init();

  if (!next_line(linebuf, sizeof(linebuf))) return 0;
  strcpy(buffer, linebuf);
  init_parser(buffer);

  for (;;) {
    expr = read_node();
    printf("  read_node -> %s, parse_error=%d, pos=%u\n",
           expr ? "node" : "NULL", (int)parse_error(), (unsigned)parser_pos());

    if (parse_error() == et_incomplete) {
      tail = buffer + strlen(buffer);
      if (tail < buffer + INPUT_BUF_SIZE - 2) { *tail++ = ' '; *tail = '\0'; }
      if (!next_line(tail, (int)(buffer + INPUT_BUF_SIZE - tail))) {
        printf("  (no more input)\n");
        break;
      }
      init_parser(buffer);
      printf("  buffer now: \"%s\"\n", buffer);
      continue;
    }

    if (!expr) break;
    result = eval(expr, env);
    if (!result) { printf("  eval error %d\n", (int)eval_error()); break; }
    printf("  evaluated ok\n");
  }

  if (parse_error() == et_syntax) {
    printf("RESULT: Syntax error\n");
    return 1;
  }
  printf("RESULT: ok\n");
  return 0;
}
