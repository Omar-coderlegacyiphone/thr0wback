/* running the app's helper (thr0wback-run) and reading what it prints; plain C, so it's tested on a computer */
#ifndef T0RUN_H
#define T0RUN_H
#include <stddef.h>

typedef void (*t0_line_f)(void *ctx, const char *line);

/* runs path with one argument: writes input (if any) to its stdin, then each line it prints (stdout and stderr)
 * to line(), until it and what it started have all closed their output. When *stop turns non-zero, a Return is
 * written to its stdin once (ios3_boot web stops on Return). The exit status (0-255), 128 + the signal if a
 * signal ended it, or -1 if it couldn't start (why: in a line) */
int t0_run(const char *path, const char *arg, const char *input, volatile int *stop, t0_line_f line, void *ctx);

/* s as a JavaScript string literal in quotes: \\ \' \" escaped, other characters outside ' '-'~' as \u00XX,
 * non-ASCII bytes as '?'. Always complete (cut short at a whole character if out is too small); its length */
size_t t0_js_quote(const char *s, char *out, size_t cap);

#endif
