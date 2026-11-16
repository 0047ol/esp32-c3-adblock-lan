#include "network_settings.h"
#include <assert.h>
#include <stdio.h>
#include <vector>
using namespace NetworkSettings;
struct Store {
  std::vector<unsigned char> bytes;bool fail=false;unsigned writes=0;
  size_t getBytesLength(const char*){return bytes.size();}
  size_t getBytes(const char*,void* p,size_t n){if(n!=bytes.size())return 0;memcpy(p,bytes.data(),n);return n;}
  size_t putBytes(const char*,const void* p,size_t n){++writes;if(fail)return 0;bytes.assign((const unsigned char*)p,(const unsigned char*)p+n);return n;}
};
uint32_t ip(const char* text){uint32_t value=0;assert(address(text,value));return value;}
Settings fixed(){Settings s;s.fixed=1;s.ip=ip("192.0.2.20");s.mask=ip("255.255.255.0");s.gateway=ip("192.0.2.1");s.dns1=ip("223.5.5.5");return s;}
int main(){
  uint32_t value=123;
  for(const char* text:{"","1.2.3","1.2.3.256","192.0.2.4.5","1..2.3","192.0.2.4 ","-192.0.2.4","9999.1.1.1"}){assert(!address(text,value));assert(value==123);}
  assert(ip("192.0.2.20")==0xc0000214);puts("PASS strict IPv4 parser");
  for(const char* bad:{"", "UPPER", "1device", "-start", "end-", "device.local", "with space", "abcdefghijklmnopqrstuvwxyz123456"})assert(!hostname(bad));
  assert(hostname("c3-office-2"));
  auto good=fixed();assert(valid(good));assert(valid(Settings{}));
  for(uint32_t mask:{0U,0xffffffffU,0xfffffffeU,0xff00ff00U}){auto s=good;s.mask=mask;assert(!valid(s));}
  for(const char* gateway:{"198.51.100.1","192.0.2.20","192.0.2.0","192.0.2.255"}){auto s=good;s.gateway=ip(gateway);assert(!valid(s));}
  for(const char* own:{"0.1.1." "1","127.0.0.1","224.1.1." "1","169.254.1." "1","192.0.2.0","192.0.2.255"}){auto s=good;s.ip=ip(own);assert(!valid(s));}
  {auto s=good;s.dns1=s.ip;assert(!valid(s));s=good;s.dns2=s.ip;assert(!valid(s));s=Settings{};s.ip=1;assert(!valid(s));}
  puts("PASS mask, subnet, host and resolver validation");
  Store store;Manager<Store> manager(store);assert(manager.load());assert(manager.start());assert(store.writes==0);
  assert(manager.prepare(Settings{},0)==Result::Unchanged);assert(store.writes==0);
  assert(manager.prepare(good,7)==Result::Conflict);assert(store.writes==0);
  assert(manager.prepare(good,0)==Result::Ok);assert(manager.pending());assert(manager.revision()==1);assert(store.writes==1);
  assert(manager.prepare(good,1)==Result::Conflict);assert(!manager.confirm());puts("PASS unchanged settings skip writes and concurrent revision guard");
  Manager<Store> boot(store);assert(boot.load()&&boot.start()&&boot.trial());assert(boot.settings()==good);
  assert(boot.confirm());assert(!boot.pending());assert(boot.revision()==2);
  Manager<Store> stable(store);assert(stable.load()&&stable.start());assert(stable.settings()==good);assert(store.writes==3);
  puts("PASS atomic pending, reboot and authenticated confirmation state");
  assert(stable.prepare(Settings{},2)==Result::Ok);Manager<Store> dhcp(store);assert(dhcp.load()&&dhcp.start());assert(dhcp.settings()==Settings{});
  assert(dhcp.rollback());assert(dhcp.settings()==good&&!dhcp.pending());puts("PASS DHCP trial timeout restores previous static config");
  assert(dhcp.prepare(Settings{},dhcp.revision())==Result::Ok);Manager<Store> trial(store);assert(trial.load()&&trial.start());
  Manager<Store> powerCut(store);assert(powerCut.load()&&powerCut.start());assert(powerCut.settings()==good&&!powerCut.pending());
  puts("PASS reset during trial restores confirmed settings");
  auto old=store.bytes;store.fail=true;assert(powerCut.prepare(Settings{},powerCut.revision())==Result::Unavailable);assert(store.bytes==old);assert(powerCut.settings()==good&&!powerCut.pending());
  store.fail=false;assert(powerCut.prepare(Settings{},powerCut.revision())==Result::Ok);Manager<Store> failedConfirm(store);assert(failedConfirm.load()&&failedConfirm.start());
  store.fail=true;assert(!failedConfirm.confirm());assert(failedConfirm.trial());assert(!failedConfirm.rollback());assert(failedConfirm.trial());
  store.fail=false;assert(failedConfirm.rollback());puts("PASS storage failure preserves pending/confirmed state");
  store.bytes[0]^=1;Manager<Store> corrupt(store);assert(!corrupt.load());assert(!corrupt.ready());assert(corrupt.prepare(good,0)==Result::Unavailable);puts("PASS corrupt record never silently overwritten");
  Store legacy;uint32_t legacyWords[15]={0x49504331,3,0};legacy.bytes.assign((unsigned char*)legacyWords,(unsigned char*)legacyWords+sizeof(legacyWords));
  Manager<Store> migrated(legacy);assert(migrated.load()&&migrated.start());assert(strcmp(migrated.settings().hostname,"c3adblock")==0);
  auto renamed=migrated.settings();strcpy(renamed.hostname,"c3-office-2");assert(migrated.prepare(renamed,3)==Result::Ok);assert(migrated.start());assert(migrated.confirm());
  Manager<Store> renamedBoot(legacy);assert(renamedBoot.load()&&renamedBoot.start());assert(strcmp(renamedBoot.settings().hostname,"c3-office-2")==0);
  puts("PASS hostname validation, legacy migration and DHCP hostname persistence");
}
