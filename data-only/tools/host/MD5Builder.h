#pragma once
#include "Arduino.h"
// Test-only deterministic digest. ESP32 links the platform MD5 implementation.
class MD5Builder {
  uint64_t hash=0;
 public:
  void begin(){hash=14695981039346656037ULL;}void add(uint8_t* s,size_t n){while(n--){hash^=*s++;hash*=1099511628211ULL;}}
  void calculate(){}String toString(){char out[33];snprintf(out,sizeof(out),"%016llx%016llx",(unsigned long long)hash,(unsigned long long)hash);return out;}
};
