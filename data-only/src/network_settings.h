#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

// One atomic NVS blob; no heap, filesystem traversal or writes in the DNS path.
namespace NetworkSettings {
struct Settings {
  uint32_t fixed=0, ip=0, mask=0, gateway=0, dns1=0, dns2=0;
  char hostname[32]="c3data";
};
inline bool operator==(const Settings& a,const Settings& b){return memcmp(&a,&b,sizeof(a))==0;}
inline bool address(const char* text,uint32_t& value){
  if(!text||!*text)return false;
  uint32_t result=0;
  for(unsigned part=0;part<4;++part){
    unsigned n=0,digits=0;
    while(*text>='0'&&*text<='9'){
      if(++digits>3)return false;
      n=n*10+unsigned(*text++-'0');if(n>255)return false;
    }
    if(!digits||(part<3?*text++!='.':*text!='\0'))return false;
    result=(result<<8)|n;
  }
  value=result;return true;
}
inline bool unicast(uint32_t ip){
  unsigned first=ip>>24;
  return first>0&&first<224&&first!=127&&(ip>>16)!=0xa9fe;
}
inline bool hostname(const char* text){
  if(!text||text[0]<'a'||text[0]>'z')return false;
  size_t n=0;
  for(;n<32&&text[n];++n)if(!((text[n]>='a'&&text[n]<='z')||(text[n]>='0'&&text[n]<='9')||text[n]=='-'))return false;
  return n>0&&n<32&&text[n-1]!='-';
}
inline bool valid(const Settings& s){
  if(!hostname(s.hostname))return false;
  if(s.fixed==0)return !s.ip&&!s.mask&&!s.gateway&&!s.dns1&&!s.dns2;
  if(s.fixed!=1||!unicast(s.ip)||!unicast(s.gateway)||!unicast(s.dns1)||
     (s.dns2&&!unicast(s.dns2))||s.dns1==s.ip||s.dns2==s.ip)return false;
  uint32_t host=~s.mask;
  if(!s.mask||host<3||(host&(host+1)))return false; // contiguous /1 .. /30
  if((s.ip&s.mask)!=(s.gateway&s.mask)||s.ip==s.gateway)return false;
  return (s.ip&host)!=0&&(s.ip&host)!=host&&(s.gateway&host)!=0&&(s.gateway&host)!=host;
}
struct Record {
  uint32_t magic=0x49504331, revision=0, stage=0; // 0 stable, 1 awaiting reboot, 2 trial
  Settings current{}, previous{};
};
static_assert(sizeof(Record)==124,"Stable NVS format");
enum class Result {Ok,Unchanged,Invalid,Conflict,Unavailable};
template<class Store> class Manager {
  Store& storage;Record record{};bool available=false;
  bool write(const Record& next){
    if(storage.putBytes("ipcfg",&next,sizeof(next))!=sizeof(next))return false;
    record=next;return true;
  }
 public:
  explicit Manager(Store& store):storage(store){}
  bool load(){
    available=false;size_t bytes=storage.getBytesLength("ipcfg");
    if(!bytes){record=Record{};available=true;return true;}
    Record next;
    if(bytes==60){
      // Read the unreleased static-IP-only trial without discarding its settings.
      uint32_t legacy[15];if(storage.getBytes("ipcfg",legacy,sizeof(legacy))!=sizeof(legacy))return false;
      next.magic=legacy[0];next.revision=legacy[1];next.stage=legacy[2];
      next.current.fixed=legacy[3];next.current.ip=legacy[4];next.current.mask=legacy[5];
      next.current.gateway=legacy[6];next.current.dns1=legacy[7];next.current.dns2=legacy[8];
      next.previous.fixed=legacy[9];next.previous.ip=legacy[10];next.previous.mask=legacy[11];
      next.previous.gateway=legacy[12];next.previous.dns1=legacy[13];next.previous.dns2=legacy[14];
    }else if(bytes!=sizeof(next)||storage.getBytes("ipcfg",&next,sizeof(next))!=sizeof(next))return false;
    if(
       next.magic!=Record{}.magic||next.stage>2||!valid(next.current)||!valid(next.previous))return false;
    record=next;available=true;return true;
  }
  const Settings& settings()const{return record.current;}
  uint32_t revision()const{return record.revision;}
  bool pending()const{return record.stage!=0;}
  bool trial()const{return record.stage==2;}
  bool ready()const{return available;}
  Result prepare(const Settings& settings,uint32_t expected){
    if(!available)return Result::Unavailable;
    if(expected!=record.revision||pending())return Result::Conflict;
    if(!valid(settings))return Result::Invalid;
    if(settings==record.current)return Result::Unchanged;
    Record next=record;next.previous=record.current;next.current=settings;next.stage=1;++next.revision;
    return write(next)?Result::Ok:Result::Unavailable;
  }
  bool start(){
    if(!available)return false;
    if(record.stage==2)return rollback(); // reset/power loss during unconfirmed trial
    if(record.stage==1){Record next=record;next.stage=2;return write(next);}
    return true;
  }
  bool confirm(){
    if(!available||record.stage!=2)return false;
    Record next=record;next.stage=0;next.previous=Settings{};++next.revision;return write(next);
  }
  bool rollback(){
    if(!available||!pending())return false;
    Record next=record;next.current=record.previous;next.previous=Settings{};next.stage=0;++next.revision;
    return write(next);
  }
};
} // namespace NetworkSettings
