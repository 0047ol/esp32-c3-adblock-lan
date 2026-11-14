#include <cassert>
#include <cstdio>
#include "../src/cooperative_write.h"
static unsigned calls=0;
static void work(){++calls;++HostClock::now;}
struct Sender{
  uint32_t release=0;size_t chunk=2,total=0;int error=0;
  int operator()(const uint8_t*,size_t n){
    if(error)return error;
    if(int32_t(HostClock::now-release)<0)return 0;
    size_t sent=std::min(chunk,n);total+=sent;return int(sent);
  }
};
int main(){
  const uint8_t data[8]={};
  HostClock::now=0;Sender slow;slow.release=2500;
  assert(CooperativeWrite::write(slow,data,8,work)==8&&slow.total==8&&calls>=2500);
  HostClock::now=0;Sender stalled;stalled.release=9000;
  assert(CooperativeWrite::write(stalled,data,8,work)==0&&HostClock::now==3000);
  HostClock::now=0;Sender trickle;trickle.chunk=1;
  assert(CooperativeWrite::write(trickle,data,8,work,3000,5)==5&&HostClock::now==5);
  HostClock::now=0;Sender fatal;fatal.error=-1;
  assert(CooperativeWrite::write(fatal,data,8,work)==0&&HostClock::now==0);
  HostClock::now=0;Sender invalid;invalid.error=9;
  assert(CooperativeWrite::write(invalid,data,8,work)==0);
  HostClock::now=0xffffff00;Sender wrap;wrap.release=0x100;
  assert(CooperativeWrite::write(wrap,data,8,work)==8&&wrap.total==8);
  Sender empty;assert(CooperativeWrite::write(empty,data,0,work)==0);
  puts("PASS cooperative write: backpressure services work, partial writes, idle/total timeout, fatal/invalid send, clock wrap and empty body");
}
