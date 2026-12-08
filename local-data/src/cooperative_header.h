#pragma once
#include <Arduino.h>

namespace CooperativeHeader {
// Uses the SDK's existing line String; never buffers the entire request.
// The deadline and byte budget span the request line and ALL header lines.
template<class Client>
class Reader {
  Client& client;void (*progress)();uint32_t started;size_t count=0;int readable=0;
  // This parser is the sole consumer. available() enters lwIP even when
  // WiFiClient already buffered the bytes; reuse its advertised lower bound.
  // Do not read ahead into a POST body that belongs to the framework.
  int next(){
    while(uint32_t(millis()-started)<5000){
      if(readable<=0)readable=client.available();
      if(readable>0){
        --readable;
        int value=client.read();
        if(value<0||++count>4096)break;
        if(progress&&(count&63u)==0)progress();
        return value;
      }
      if(!client.connected())break;
      if(progress)progress();
      delay(1);
    }
    client.stop();return -1;
  }
 public:
  Reader(Client& value,void (*work)()):client(value),progress(work),started(millis()){}
  bool line(String& output){
    output=String();
    for(;;){
      int value=next();if(value<0)return false;
      if(value=='\r'){
        if(next()=='\n')return true;
        client.stop();return false;
      }
      if(value=='\n'||value==0){client.stop();return false;}
      char character=char(value);
      if(!output.concat(&character,1)){client.stop();return false;}
    }
  }
};
}
