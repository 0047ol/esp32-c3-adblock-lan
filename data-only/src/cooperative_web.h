#pragma once
#include <WebServer.h>
#include <lwip/sockets.h>
#include <errno.h>
#include "cooperative_write.h"

namespace CooperativeWrite {
template<class Client>
size_t socketWrite(Client& client,const uint8_t* data,size_t size,void (*progress)()){
  auto send=[&](const uint8_t* part,size_t length)->int{
    const int fd=client.fd();if(fd<0)return -1;
    int n=::send(fd,part,length,MSG_DONTWAIT);
    if(n>=0)return n;
    return errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR?0:-1;
  };
  size_t n=write(send,data,size,progress);
  if(n!=size)client.stop();
  return n;
}
}

// The framework already dispatches headers/page/chunks through these hooks.
// One bounded implementation also protects statistics and the management page.
class CooperativeWebServer:public WebServer {
  void (*progress)();
 protected:
  size_t _currentClientWrite(const char* data,size_t size)override{
    return CooperativeWrite::socketWrite(_currentClient,(const uint8_t*)data,size,progress);
  }
  size_t _currentClientWrite_P(PGM_P data,size_t size)override{
    // ESP32 program Flash is memory mapped; no whole-page heap copy.
    return _currentClientWrite(data,size);
  }
 public:
  CooperativeWebServer(uint16_t port,void (*work)()):WebServer(port),progress(work){}
};
