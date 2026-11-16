#include <cassert>
#include <iostream>
#include <WebServer.h>
#include "json_response.h"
struct IPAddress {
  uint32_t value=0;
  IPAddress(uint32_t n=0):value(n){}
  IPAddress(unsigned a,unsigned b,unsigned c,unsigned d):value(a|(b<<8)|(c<<16)|(d<<24)){}
  String toString()const{char out[16];snprintf(out,sizeof(out),"%u.%u.%u.%u",value&255,(value>>8)&255,(value>>16)&255,value>>24);return out;}
};
struct WiFiMock {
  IPAddress localIP(){return {192,0,2,20};}IPAddress subnetMask(){return {255,255,255,0};}
  IPAddress gatewayIP(){return {192,0,2,1};}IPAddress dnsIP(unsigned){return {223,5,5,5};}
  bool config(IPAddress,IPAddress,IPAddress,IPAddress={},IPAddress={}){return true;}
} WiFi;
struct Preferences {
  static std::vector<unsigned char> bytes;static bool fail;static unsigned writes;
  bool begin(const char*,bool){return true;}void end(){}
  size_t getBytesLength(const char*){return bytes.size();}
  size_t getBytes(const char*,void* out,size_t n){if(n!=bytes.size())return 0;memcpy(out,bytes.data(),n);return n;}
  size_t putBytes(const char*,const void* value,size_t n){++writes;if(fail)return 0;bytes.assign((const unsigned char*)value,(const unsigned char*)value+n);return n;}
};
std::vector<unsigned char> Preferences::bytes;bool Preferences::fail=false;unsigned Preferences::writes=0;
struct EspMock{unsigned restarts=0;void restart(){++restarts;}} ESP;
WebServer web;bool fwStarted=false;
static bool requireAuth(){if(!web.authenticated){web.send(401);return false;}if(!web.csrf){web.send(403);return false;}return true;}
static bool requireReadAuth(){if(!web.authenticated){web.send(401);return false;}return true;}
static bool number(const String& value,uint32_t max,uint32_t& out){
  if(!value.length())return false;uint32_t n=0;
  for(char c:value){if(c<'0'||c>'9'||n>max/10||(n==max/10&&unsigned(c-'0')>max%10))return false;n=n*10+c-'0';}out=n;return true;
}
#include "network_web.h"
int main(){
  assert(networkConfig.load());assert(applyNetworkSettings());assert(!networkChangePending());
  web.route="/api/network";web.verb=HTTP_PUT;
  const String payload="0\nstatic\n192.0.2.20\n255.255.255.0\n192.0.2.1\n223.5.5.5\n\nc3adblock";
  web.authenticated=false;routeNetworkWrite(payload);assert(web.status==401&&Preferences::writes==0);
  handleNetworkRead();assert(web.status==401);
  web.authenticated=true;web.csrf=false;routeNetworkWrite(payload);assert(web.status==403&&Preferences::writes==0);web.csrf=true;
  for(const char* bad:{"0\nstatic\n256.0.0.1\n255.255.255.0\n192.0.2.1\n223.5.5.5\n\nc3adblock","0\ndhcp","0\ndhcp\n\n\n\n\n\n"}){routeNetworkWrite(bad);assert(web.status==400&&Preferences::writes==0);}
  String nul=payload;nul.value.insert(nul.value.begin()+25,'\0');routeNetworkWrite(nul);assert(web.status==400);
  fwStarted=true;routeNetworkWrite(payload);assert(web.status==409);fwStarted=false;
  routeNetworkWrite(payload);assert(web.status==200&&networkConfig.pending()&&networkRestartAt>0);
  routeNetworkWrite(payload);assert(web.status==409&&Preferences::writes==1);
  HostClock::now=networkRestartAt;networkTick();assert(ESP.restarts==1);networkRestartAt=0;
  assert(networkConfig.start()&&networkConfig.trial());assert(applyNetworkSettings());networkTrialStarted=millis();
  handleNetworkRead();assert(web.response.indexOf("\"currentIp\":\"192.0.2.20\"")>=0&&web.response.indexOf("\"confirmSeconds\":120")>=0);
  web.route="/api/network/confirm";web.verb=HTTP_POST;
  routeNetworkWrite("0");assert(web.status==409&&networkConfig.trial());
  routeNetworkWrite("1");assert(web.status==200&&!networkConfig.pending());
  HostClock::now+=120001;networkTick();assert(ESP.restarts==1);
  web.route="/api/network";web.verb=HTTP_PUT;routeNetworkWrite("2\ndhcp\n\n\n\n\n\nc3adblock");assert(web.status==200);
  networkRestartAt=0;assert(networkConfig.start());networkTrialStarted=millis();HostClock::now+=120001;networkTick();assert(ESP.restarts==2&&networkConfig.settings().fixed==1);
  std::cout<<"PASS actual network HTTP: auth, CSRF, size/fields, NUL, concurrency, deferred restart, confirmation, timeout rollback\n";
}
