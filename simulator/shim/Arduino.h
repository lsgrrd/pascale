#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <ctime>
#include <string>
#include <algorithm>
#define PROGMEM
#define pgm_read_byte(a) (*(const uint8_t*)(a))
#define pgm_read_word(a) (*(const uint16_t*)(a))
#define pgm_read_dword(a) (*(const uint32_t*)(a))
#define pgm_read_ptr(a) (*(void* const*)(a))
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT 0
#define HEX 16
#define DEC 10
#define MSBFIRST 1
#define F(x) x
#define bitRead(v,b) (((v)>>(b))&1)
#define PI 3.1415926535897932384626433832795
#define HALF_PI 1.5707963267948966192313216916398
#define TWO_PI 6.283185307179586476925286766559
#define DEG_TO_RAD 0.017453292519943295769236907684886
#define RAD_TO_DEG 57.295779513082320876798154814105
#define radians(d) ((d)*0.017453292519943295)
#define degrees(r) ((r)*57.29577951308232)
#define constrain(a,l,h) ((a)<(l)?(l):((a)>(h)?(h):(a)))
typedef uint8_t byte; typedef bool boolean;
using std::min; using std::max; using std::isnan;
extern unsigned long fakeMillis;
inline unsigned long millis(){return fakeMillis;}
inline unsigned long micros(){return fakeMillis*1000;}
inline void delay(unsigned long){} inline void delayMicroseconds(unsigned){} inline void yield(){}
inline void pinMode(int,int){} inline void digitalWrite(int,int){} inline int digitalRead(int){return 0;}
inline long map(long x,long a,long b,long c,long d){const long run=b-a;if(!run)return -1;return (x-a)*(d-c)/run+c;}
inline char*ltoa(long v,char*b,int base){sprintf(b,base==16?"%lx":"%ld",v);return b;}
class String{std::string s;public:
 String(){} String(const char*c):s(c?c:""){} String(char c):s(1,c){}
 String(int v):s(std::to_string(v)){} String(unsigned v):s(std::to_string(v)){}
 String(long v):s(std::to_string(v)){} String(unsigned long v):s(std::to_string(v)){}
 String(float v,int d=2){char b[40];snprintf(b,40,"%.*f",d,v);s=b;} String(double v,int d=2){char b[40];snprintf(b,40,"%.*f",d,v);s=b;}
 unsigned length()const{return s.size();} const char*c_str()const{return s.c_str();}
 void toCharArray(char*b,unsigned n)const{snprintf(b,n,"%s",s.c_str());}
 char operator[](unsigned i)const{return s[i];} char charAt(unsigned i)const{return s[i];}
 String&operator+=(const String&o){s+=o.s;return*this;}
 friend String operator+(String a,const String&b){a+=b;return a;} bool operator==(const String&o)const{return s==o.s;}
};
struct SerialT{template<class...A>void print(A...){}template<class...A>void println(A...){}template<class...A>void printf(A...){}};
extern SerialT Serial;
#include "Print.h"
#define digitalPinToBitMask(p) 0
inline long arnd(long a){return a?::random()%a:0;} inline long arnd(long a,long b){return a+arnd(b-a);}
#define random arnd
