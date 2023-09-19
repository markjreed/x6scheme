int chrin(void);
void chrout(unsigned char ch);
int getin(void);
char *getline(char *buffer, int size);
void init_io(void);
void putb_hex(unsigned char val, unsigned char with_dollar);
void putln(unsigned char *s);
void putlong(long value);
void putstr(unsigned char *s);
#ifndef NULL
   #define NULL 0
#endif

