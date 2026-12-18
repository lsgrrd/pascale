#pragma once
#include "Arduino.h"
class Print{public:virtual size_t write(uint8_t)=0;virtual ~Print(){} void print(const String&s){for(unsigned i=0;i<s.length();i++)write(s[i]);} void println(const String&s){print(s);write('\n');}};
