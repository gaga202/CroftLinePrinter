#pragma once
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <string>
#include <algorithm>
#include <cstdarg>
#include <cstdlib>
using std::min; using std::max;
#define F(x) x
template<class T,class L,class H> T constrain(T v,L l,H h){return v<l?l:(v>h?h:v);}
unsigned long millis(); void delay(unsigned long);
class String { public: String(int v):s(std::to_string(v)){} void trim(){size_t a=s.find_first_not_of(" \t");size_t b=s.find_last_not_of(" \t"); s = a==std::string::npos? "" : s.substr(a,b-a+1);} int indexOf(char c) const {auto p=s.find(c);return p==std::string::npos?-1:(int)p;} String substring(int a,int b=-1) const {return String(b<0?s.substr(a):s.substr(a,b-a));} long toInt() const {return atol(s.c_str());} String& operator+=(char c){s+=c;return *this;} bool operator!=(const char*o) const {return s!=o;} std::string s; String(){} String(const char*c):s(c?c:""){} String(const std::string&x):s(x){}
 const char* c_str() const {return s.c_str();} size_t length() const {return s.size();}
 void toUpperCase(){for(auto&c:s)c=toupper(c);} void toLowerCase(){for(auto&c:s)c=tolower(c);}
 bool startsWith(const String&p) const {return s.compare(0,p.s.size(),p.s)==0;}
 bool operator==(const char*o) const {return s==o;} String operator+(const char*o) const {return String(s+o);} String operator+(const String&o) const {return String(s+o.s);} };
class Print { public: size_t printf(const char*f,...){char b[256];va_list a;va_start(a,f);vsnprintf(b,256,f,a);va_end(a);return print(b);} size_t println(const String&s){return println(s.c_str());} virtual ~Print(){} virtual size_t write(uint8_t)=0; virtual size_t write(const uint8_t*b,size_t n){for(size_t i=0;i<n;i++)write(b[i]);return n;}
 virtual void flush(){} size_t print(const char*s){return write((const uint8_t*)s,strlen(s));} size_t print(char c){return write((uint8_t)c);}
 size_t println(const char*s){print(s);return write('\n');} size_t println(){return write('\n');} };
class Stream: public Print { public: size_t write(uint8_t c) override {putchar(c);return 1;} };
