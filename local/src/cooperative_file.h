#pragma once
#include <stddef.h>
#include <stdint.h>

namespace CooperativeFile {
// Fixed-length output, no chunk framing or whole-file allocation. The sender
// must honor partial writes; on failure the caller closes the HTTP connection.
template<class File,class Sender>
bool send(File& file,size_t bytes,Sender& output,void (*progress)()){
  uint8_t buffer[512];
  while(bytes){
    size_t wanted=bytes<sizeof(buffer)?bytes:sizeof(buffer);
    size_t count=file.read(buffer,wanted);
    if(!count||count>wanted||output(buffer,count)!=count)return false;
    bytes-=count;
    if(progress)progress();
  }
  return true;
}
}
