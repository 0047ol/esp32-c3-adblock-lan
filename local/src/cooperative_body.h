#pragma once
#include <Arduino.h>

namespace CooperativeBody {
// readBytes can wait for seconds inside one socket read. Keep DNS progressing
// while an authenticated sender pauses, with both idle and total bounds.
template<class Client>
size_t read(Client& client,uint8_t* data,size_t wanted,uint32_t started,void (*progress)()){
  size_t received=0;uint32_t last=millis();
  while(received<wanted){
    uint32_t now=millis();
    if((uint32_t)(now-started)>=30000||(uint32_t)(now-last)>=5000)break;
    int available=client.available();
    if(available>0){
      size_t n=wanted-received;if(n>(size_t)available)n=available;
      int got=client.read(data+received,n);
      if(got<=0||(size_t)got>n)break;
      received+=(size_t)got;last=millis();
    }else if(!client.connected())break;
    if(progress)progress();
    if(received<wanted)delay(1);
  }
  return received;
}
}
