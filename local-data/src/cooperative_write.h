#pragma once
#include <Arduino.h>

namespace CooperativeWrite {
// Sender returns bytes accepted, 0 for temporary backpressure, -1 for fatal.
// All waits stay outside SDK's seconds-long blocking write so DNS/IDLE run.
template<class Sender>
size_t write(Sender& send,const uint8_t* data,size_t size,void (*progress)(),
             uint32_t idleMs=3000,uint32_t totalMs=30000){
  size_t sent=0;uint32_t start=millis(),last=start;
  while(sent<size){
    uint32_t now=millis();
    if(uint32_t(now-start)>=totalMs||uint32_t(now-last)>=idleMs)break;
    int n=send(data+sent,size-sent);
    if(n<0||size_t(n)>size-sent)break;
    if(n){sent+=size_t(n);last=millis();}
    if(progress)progress();
    if(!n)delay(1);
  }
  return sent;
}

template<class Client>
size_t socketWrite(Client& client,const uint8_t* data,size_t size,void (*progress)())
#ifdef ARDUINO_ARCH_ESP32
;
#else
{size_t n=client.write(data,size);if(progress)progress();return n;}
#endif
}
