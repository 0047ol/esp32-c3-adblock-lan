#pragma once
#include <WebServer.h>
#include <Print.h>
#include <math.h>

// Chunk statistics through a fixed buffer instead of retaining the whole JSON.
class JsonResponse:public Print {
  WebServer& server;char buffer[512];size_t used=0;bool first=true;
  void member(const char* name){if(!first)write(',');first=false;quote(name);write(':');}
 public:
  explicit JsonResponse(WebServer& web):server(web){
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200,"application/json; charset=utf-8","");
  }
  using Print::write;
  size_t write(uint8_t value)override{
    buffer[used++]=char(value);if(used==sizeof(buffer))flush();return 1;
  }
  void flush(){if(used){server.sendContent(buffer,used);used=0;}}
  void finish(){flush();server.sendContent("");}
  void quote(const char* value){
    write('"');
    for(const uint8_t* p=(const uint8_t*)value;*p;++p){
      if(*p<32){char escaped[7];snprintf(escaped,sizeof(escaped),"\\u%04x",*p);print(escaped);}
      else{if(*p=='"'||*p=='\\')write('\\');write(*p);}
    }
    write('"');
  }
  void quote(const String& value){quote(value.c_str());}
  void object(){write('{');first=true;}
  void endObject(){write('}');first=false;}
  void array(const char* name){member(name);write('[');}
  void endArray(){write(']');first=false;}
  void text(const char* name,const String& value){member(name);quote(value);}
  template<class T>void number(const char* name,T value){member(name);print(value);}
  void decimal(const char* name,double value,int digits=1){member(name);if(isfinite(value))print(value,digits);else print("null");}
  void boolean(const char* name,bool value){member(name);print(value?"true":"false");}
};
