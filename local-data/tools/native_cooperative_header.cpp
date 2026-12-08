#include <cassert>
#include <cstdio>
#include "../src/cooperative_header.h"
static unsigned calls=0;
static void work(){++calls;++HostClock::now;}
struct Client{
  std::string input;size_t position=0,split=0;uint32_t release=0;bool open=true;
  unsigned probes=0;
  int available(){++probes;if(!open)return 0;size_t end=split&&int32_t(HostClock::now-release)<0?split:input.size();return end>position?int(end-position):0;}
  bool connected(){return open;}
  int read(){return open&&position<input.size()?static_cast<unsigned char>(input[position++]):-1;}
  void stop(){open=false;}
};
int main(){
  HostClock::now=0;String line;
  Client fragmented{"GET / HTTP/1.1\r\nHost: device\r\n\r\nBODY",0,21,2500};
  CooperativeHeader::Reader<Client> good(fragmented,work);
  assert(good.line(line)&&line=="GET / HTTP/1.1");
  assert(good.line(line)&&line=="Host: device"&&HostClock::now>=2500);
  assert(good.line(line)&&line==""&&fragmented.input.substr(fragmented.position)=="BODY"&&calls>=2500);
  HostClock::now=0;Client joined{std::string(128,'x')+"\r\n\r\nBODY"};CooperativeHeader::Reader<Client> packed(joined,work);
  assert(packed.line(line)&&line.length()==128&&packed.line(line)&&line==""&&joined.probes==1&&joined.input.substr(joined.position)=="BODY");
  HostClock::now=0;Client stalled{"G"};CooperativeHeader::Reader<Client> timeout(stalled,work);
  assert(!timeout.line(line)&&HostClock::now==5000&&!stalled.open);
  HostClock::now=0;Client exact{std::string(4094,'x')+"\r\n"};CooperativeHeader::Reader<Client> boundary(exact,work);
  assert(boundary.line(line)&&line.length()==4094);
  HostClock::now=0;Client excessive{std::string(4095,'x')+"\r\n"};CooperativeHeader::Reader<Client> tooBig(excessive,work);
  assert(!tooBig.line(line)&&!excessive.open);
  HostClock::now=0;Client many{"GET / HTTP/1.1\r\n"+std::string(4080,'x')+"\r\n"};CooperativeHeader::Reader<Client> total(many,work);
  assert(total.line(line)&&!total.line(line)&&!many.open);
  HostClock::now=0xfffffff0;Client wrap{"G"};CooperativeHeader::Reader<Client> wrapped(wrap,work);
  assert(!wrapped.line(line)&&uint32_t(HostClock::now-0xfffffff0)==5000);
  for(const char* invalid:{"bad\n","bad\rx", "x\r\n"}){
    HostClock::now=0;Client input{invalid};input.open=invalid[0]!='x';CooperativeHeader::Reader<Client> reader(input,work);
    assert(!reader.line(line)&&!input.open);
  }
  puts("PASS actual header reader: delayed fragments service DNS, body preserved, shared size/deadline, exact boundary, rollover, malformed lines and disconnect");
}
