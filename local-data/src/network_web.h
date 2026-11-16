#pragma once
#include "network_settings.h"
#include "bounded_http.h"

struct NetworkStore {
  size_t getBytesLength(const char* key){Preferences p;if(!p.begin("wifi",true))return 0;size_t n=p.getBytesLength(key);p.end();return n;}
  size_t getBytes(const char* key,void* out,size_t size){Preferences p;if(!p.begin("wifi",true))return 0;size_t n=p.getBytes(key,out,size);p.end();return n;}
  size_t putBytes(const char* key,const void* value,size_t size){Preferences p;if(!p.begin("wifi",false))return 0;size_t n=p.putBytes(key,value,size);p.end();return n;}
};
static NetworkStore networkStore;
static NetworkSettings::Manager<NetworkStore> networkConfig(networkStore);
static uint32_t networkTrialStarted=0,networkRestartAt=0;
static constexpr uint32_t NETWORK_CONFIRM_MS=120000;
static bool networkChangePending(){return networkConfig.pending();}
static const char* networkHostname(){return networkConfig.settings().hostname;}
static IPAddress networkAddress(uint32_t ip){return IPAddress(uint8_t(ip>>24),uint8_t(ip>>16),uint8_t(ip>>8),uint8_t(ip));}
static bool applyNetworkSettings(){
  const auto& s=networkConfig.settings();
  if(!s.fixed)return WiFi.config(IPAddress(uint32_t(0)),IPAddress(uint32_t(0)),IPAddress(uint32_t(0)));
  return WiFi.config(networkAddress(s.ip),networkAddress(s.gateway),networkAddress(s.mask),networkAddress(s.dns1),networkAddress(s.dns2));
}
static void networkTick(){
  uint32_t now=millis();
  if(networkRestartAt&&int32_t(now-networkRestartAt)>=0){ESP.restart();return;}
  if(networkConfig.trial()&&now-networkTrialStarted>=NETWORK_CONFIRM_MS){
    if(networkConfig.rollback())ESP.restart();
    else networkTrialStarted=now- NETWORK_CONFIRM_MS+5000; // retry failed NVS rollback without a busy loop
  }
}
static void handleNetworkRead(){
  if(!requireReadAuth())return;
  const auto& s=networkConfig.settings();
  JsonResponse j(web);j.object();j.number("revision",networkConfig.revision());j.boolean("available",networkConfig.ready());
  j.text("mode",s.fixed?"static":"dhcp");
  j.text("hostname",s.hostname);
  j.text("ip",networkAddress(s.ip).toString());j.text("mask",networkAddress(s.mask).toString());
  j.text("gateway",networkAddress(s.gateway).toString());j.text("dns1",networkAddress(s.dns1).toString());j.text("dns2",networkAddress(s.dns2).toString());
  j.text("currentIp",WiFi.localIP().toString());j.text("currentMask",WiFi.subnetMask().toString());j.text("currentGateway",WiFi.gatewayIP().toString());
  j.text("currentDns1",WiFi.dnsIP(0).toString());j.text("currentDns2",WiFi.dnsIP(1).toString());
  j.boolean("pending",networkConfig.pending());
  uint32_t elapsed=millis()-networkTrialStarted;
  j.number("confirmSeconds",networkConfig.trial()&&elapsed<NETWORK_CONFIRM_MS?(NETWORK_CONFIRM_MS-elapsed+999)/1000:0);
  j.endObject();j.finish();
}
static void routeNetworkWrite(const String& body){
  if(!requireAuth())return;
  if(fwStarted){web.send(409,"text/plain","network_conflict");return;}
  if(web.uri()=="/api/network/confirm"){
    if(web.method()!=HTTP_POST){web.send(405,"text/plain","method_not_allowed");return;}
    uint32_t revision=0;
    if(!number(body,UINT32_MAX,revision)||revision!=networkConfig.revision()){web.send(409,"text/plain","network_conflict");return;}
    if(!networkConfig.trial()){web.send(409,"text/plain","network_not_pending");return;}
    if(!networkConfig.confirm()){web.send(507,"text/plain","network_save_failed");return;}
    web.send(200,"text/plain","ok");return;
  }
  if(web.uri()!="/api/network"||web.method()!=HTTP_PUT){web.send(405,"text/plain","method_not_allowed");return;}
  if(body.length()>192||strlen(body.c_str())!=body.length()){web.send(400,"text/plain","invalid_network_settings");return;}
  String fields[8];unsigned count=0;int start=0;
  for(unsigned i=0;i<=body.length();++i)if(i==body.length()||body[i]=='\n'){
    if(count>=8){web.send(400,"text/plain","invalid_network_settings");return;}
    fields[count++]=body.substring(start,i);start=i+1;
  }
  uint32_t revision=0;NetworkSettings::Settings next;
  bool valid=count==8&&number(fields[0],UINT32_MAX,revision)&&(fields[1]=="dhcp"||fields[1]=="static")&&NetworkSettings::hostname(fields[7].c_str());
  if(valid){memset(next.hostname,0,sizeof(next.hostname));memcpy(next.hostname,fields[7].c_str(),fields[7].length());}
  next.fixed=fields[1]=="static";
  if(valid&&next.fixed)valid=NetworkSettings::address(fields[2].c_str(),next.ip)&&NetworkSettings::address(fields[3].c_str(),next.mask)&&
    NetworkSettings::address(fields[4].c_str(),next.gateway)&&NetworkSettings::address(fields[5].c_str(),next.dns1)&&
    (!fields[6].length()||NetworkSettings::address(fields[6].c_str(),next.dns2));
  if(!valid||!NetworkSettings::valid(next)){web.send(400,"text/plain","invalid_network_settings");return;}
  auto result=networkConfig.prepare(next,revision);
  if(result==NetworkSettings::Result::Conflict){web.send(409,"text/plain","network_conflict");return;}
  if(result==NetworkSettings::Result::Unavailable){web.send(507,"text/plain","network_save_failed");return;}
  if(result==NetworkSettings::Result::Invalid){web.send(400,"text/plain","invalid_network_settings");return;}
  bool changed=result==NetworkSettings::Result::Ok;
  web.send(200,"application/json",changed?"{\"changed\":true}":"{\"changed\":false}");
  if(changed)networkRestartAt=millis()+1500;
}
