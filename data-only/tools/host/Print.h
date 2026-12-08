#pragma once
#include "Arduino.h"
#include <sstream>
#include <iomanip>
class Print {
 public:
  virtual ~Print()=default;
  virtual size_t write(uint8_t)=0;
  size_t write(const char* value){size_t n=0;for(;*value;++value)n+=write(uint8_t(*value));return n;}
  size_t print(const char* value){return write(value);}
  size_t print(const String& value){return write(value.c_str());}
  size_t print(char value){return write(uint8_t(value));}
  template<class T>size_t print(T value){std::ostringstream out;out<<value;return write(out.str().c_str());}
  size_t print(double value,int digits){std::ostringstream out;out<<std::fixed<<std::setprecision(digits)<<value;return write(out.str().c_str());}
};
