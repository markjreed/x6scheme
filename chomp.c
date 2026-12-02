#include "charset.h"   /* '\n' must be the X16's CR, as returned by getline */
void chomp(char *p) {
  while (*p)
    p++;
  if (*--p == '\n')
    *p = '\0';
}
