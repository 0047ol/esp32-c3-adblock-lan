#include <cassert>
#include <cstdio>
#include "../src/cooperative_body.h"
static unsigned calls=0;
static void work(){++calls;++HostClock::now;}
struct Client{
  uint32_t release;unsigned remaining;bool live=true,fail=false;
  int available(){return (int32_t)(HostClock::now-release)>=0?(int)remaining:0;}
  bool connected(){return live;}
  int read(uint8_t* p,size_t n){if(fail)return -1;if(n>remaining)n=remaining;for(size_t i=0;i<n;++i)p[i]='x';remaining-=n;return (int)n;}
};
int main(){
  uint8_t buffer[4];HostClock::now=0;Client slow{2500,4};
  assert(CooperativeBody::read(slow,buffer,4,0,work)==4&&calls>=2500);
  HostClock::now=0;Client idle{9000,4};assert(CooperativeBody::read(idle,buffer,4,0,work)==0&&HostClock::now==5000);
  HostClock::now=29999;Client total{40000,4};assert(CooperativeBody::read(total,buffer,4,0,work)==0&&HostClock::now==30000);
  HostClock::now=0;Client disconnected{9000,4};disconnected.live=false;assert(CooperativeBody::read(disconnected,buffer,4,0,work)==0&&HostClock::now==0);
  Client failure{0,4};failure.fail=true;assert(CooperativeBody::read(failure,buffer,4,0,work)==0);
  HostClock::now=0xffffff00;Client wrap{0x100,4};assert(CooperativeBody::read(wrap,buffer,4,0xffffff00,work)==4);
  puts("PASS cooperative body: delayed input services work, idle/total bounds, disconnect, read error and clock wrap");
}
