#pragma once
#include <cstdarg>
#define HIGH 1
#define LOW 0
#define INPUT_PULLUP 2
inline void pinMode(int,int){} inline int digitalRead(int){return 1;}
struct HS: public Stream { void begin(int){} int available(){return 0;} int read(){return -1;}
 size_t printf(const char*f,...){va_list a;va_start(a,f);int n=vprintf(f,a);va_end(a);return n;}
 using Print::println; size_t println(const String&s){return Print::println(s.c_str());} };
extern HS Serial;
