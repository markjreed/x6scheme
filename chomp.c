
void chomp(char *p) {
  while (*p) 
    p++;
  if (*--p == '\n')
    *p = '\0';
}

