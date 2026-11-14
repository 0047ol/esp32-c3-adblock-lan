#pragma once
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
namespace HostStringFaults {static bool failNextConcat=false;}
namespace HostClock {static uint32_t now=0;}
inline uint32_t millis(){return HostClock::now;}
inline void delay(unsigned){}
class String {
 public:
  std::string value;
  String()=default;String(const char* s):value(s?s:""){};String(const std::string& s):value(s){}
  String(char c):value(1,c){};String(unsigned n):value(std::to_string(n)){};String(int n):value(std::to_string(n)){}
  const char* c_str()const{return value.c_str();}size_t length()const{return value.size();}
  bool reserve(size_t n){value.reserve(n);return true;}bool concat(const char* s,size_t n){value.append(s,n);return true;}
  bool concat(const String& s){if(HostStringFaults::failNextConcat){HostStringFaults::failNextConcat=false;return false;}value+=s.value;return true;}
  char operator[](size_t i)const{return value[i];}
  String& operator+=(const String& s){value+=s.value;return *this;}
  bool operator==(const String& s)const{return value==s.value;}bool operator!=(const String& s)const{return !(*this==s);}
  bool startsWith(const String& s)const{return value.compare(0,s.length(),s.value)==0;}
  bool endsWith(const String& s)const{return length()>=s.length()&&value.compare(length()-s.length(),s.length(),s.value)==0;}
  int indexOf(char c,int start=0)const{auto p=value.find(c,std::max(0,start));return p==value.npos?-1:(int)p;}
  int indexOf(const String& s,int start=0)const{auto p=value.find(s.value,std::max(0,start));return p==value.npos?-1:(int)p;}
  String substring(int a,int b=INT32_MAX)const{a=std::max(0,std::min(a,(int)length()));b=std::max(a,std::min(b,(int)length()));return value.substr(a,b-a);}
  void trim(){auto a=value.find_first_not_of(" \t\r\n"),b=value.find_last_not_of(" \t\r\n");value=a==value.npos?"":value.substr(a,b-a+1);}
  void toLowerCase(){for(char& c:value)c=std::tolower((unsigned char)c);}
  auto begin()const->decltype(value.begin()){return value.begin();}auto end()const->decltype(value.end()){return value.end();}
};
inline String operator+(const String& a,const String& b){String result=a;result.concat(b);return result;}
// Recent glibc exposes strlcpy under its miscellaneous feature set.
// Use that declaration instead of redefining its fortified inline wrapper.
#if defined(__GLIBC__) && defined(__USE_MISC)
#if __GLIBC_PREREQ(2, 38)
#define HOST_SYSTEM_STRLCPY 1
#endif
#endif
#ifndef HOST_SYSTEM_STRLCPY
inline size_t strlcpy(char* out,const char* s,size_t n){size_t len=strlen(s);if(n){memcpy(out,s,std::min(n-1,len));out[std::min(n-1,len)]=0;}return len;}
#endif
#undef HOST_SYSTEM_STRLCPY
struct SerialMock{template<class...T>void printf(const char*,T...) {}void println(const char*){}};static SerialMock Serial __attribute__((unused));
