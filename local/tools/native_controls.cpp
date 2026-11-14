#include <cassert>
#include <iostream>
#include <WebServer.h>
#include "domain_rules.h"
#include "blocklist_parser.h"
struct IPAddress {
  uint32_t value=0;
  IPAddress()=default;IPAddress(uint32_t n):value(n){}
  IPAddress(unsigned a,unsigned b,unsigned c,unsigned d):value(a|(b<<8)|(c<<16)|(d<<24)){}
  bool fromString(const String& s){unsigned a,b,c,d;char extra;int n=sscanf(s.c_str(),"%u.%u.%u.%u%c",&a,&b,&c,&d,&extra);if(n!=4||a>255||b>255||c>255||d>255)return false;value=a|(b<<8)|(c<<16)|(d<<24);return true;}
  operator uint32_t()const{return value;}
  unsigned operator[](unsigned i)const{return (value>>(i*8))&255;}
  String toString()const{char text[16];snprintf(text,sizeof(text),"%u.%u.%u.%u",(*this)[0],(*this)[1],(*this)[2],(*this)[3]);return text;}
};
static const int MAX_CLIENTS=96,MAX_CUSTOM=200,MAX_BAN=32;
struct Dev {uint32_t ip=0;uint8_t mac[6]={};uint32_t blocked=0,allowed=0;bool banned=false,labelLoaded=false;String label;};
static Dev clients[MAX_CLIENTS];static int numClients=0;
static String customDom[MAX_CUSTOM];static int numCustom=0;
static uint32_t bannedIP[MAX_BAN],allowedIP[MAX_BAN];static int numBanned=0,numAllowed=0;
static bool blockingOn=true;
static bool domainTestBlocked=true;static bool isBlocked(const char*){return domainTestBlocked;}
static WebServer web;
static bool requireAuth(){if(!web.authenticated){web.send(401);return false;}if(!web.csrf){web.send(403);return false;}return true;}
static bool requireReadAuth(){return requireAuth();}
static void getMac(uint32_t,uint8_t* out){memset(out,0,6);}
static bool isBlockedHash(uint64_t){return false;}
#include "controls-under-test.h"

int main(){
  clients[0].ip=IPAddress(192,0,2,10);bannedIP[0]=clients[0].ip;numBanned=1;
  domainTestBlocked=false;assert(shouldBlockClient(clients[0].ip,"example.com"));
  numBanned=0;allowedIP[0]=clients[0].ip;numAllowed=1;domainTestBlocked=true;assert(!shouldBlockClient(clients[0].ip,"example.com"));
  numBanned=0;numAllowed=0;assert(shouldBlockClient(clients[0].ip,"example.com"));
  blockingOn=false;assert(!shouldBlockClient(clients[0].ip,"example.com"));blockingOn=true;
  LittleFS.files["/banned.txt"]="192.0.2.10\n";
  LittleFS.files["/client-access.cfg"]="w\t192.0.2.11\nb\t192.0.2.12\n";
  loadClientAccess();assert(numAllowed==1&&allowedIP[0]==IPAddress(192,0,2,11));
  assert(numBanned==1&&bannedIP[0]==IPAddress(192,0,2,12));
  LittleFS.files.erase("/client-access.cfg");numBanned=1;bannedIP[0]=IPAddress(192,0,2,10);numAllowed=0;
  auto batchRules=[](const char* action,const String& body){web.headers["X-Batch-Action"]=action;handleRuleBatch(body);return web.status;};
  auto batchClients=[](const char* action,const String& body){web.headers["X-Batch-Action"]=action;handleClientBatch(body);return web.status;};
  LittleFS.files["/blocklist.bin"]="ORIGINAL BIN";
  assert(batchRules("add","EXAMPLE.com.\n*.ads.example.net\nexample.com")==200&&numCustom==2);
  auto original=LittleFS.files;
  assert(batchRules("add","new.example.com\nhttps://invalid/path")==400&&LittleFS.files==original&&numCustom==2);
  LittleFS.shortWrite=true;assert(batchRules("add","new.example.com")==507);LittleFS.shortWrite=false;assert(LittleFS.files==original&&numCustom==2);
  LittleFS.failRename=true;assert(batchRules("remove","example.com")==507);LittleFS.failRename=false;assert(LittleFS.files==original&&numCustom==2);
  web.args["d"]="example.com";handleCustom(false);assert(web.status==409);
  web.args["d"]="missing.example.com";handleCustom(true);assert(web.status==404);
  assert(batchRules("remove","*.ads.example.net")==200&&numCustom==1&&customDom[0]=="example.com");
  assert(!customDom[1].length()); // removed slots must not retain old domain text
  assert(batchRules("remove","example.com")==200&&numCustom==0&&!customDom[0].length());
  assert(batchRules("add","restored.example.com")==200&&numCustom==1);
  LittleFS.files.erase("/custom.txt");loadCustom();
  assert(numCustom==0&&!customDom[0].length());
  assert(batchRules("bad","example.com")==400);
  web.authenticated=false;assert(batchRules("add","x.example.com")==401);web.authenticated=true;
  // A boot-created banned row with no DNS traffic must disappear on bulk unban.
  numClients=1;clients[0].ip=IPAddress(192,0,2,10);clients[0].banned=true;
  bannedIP[0]=clients[0].ip;numBanned=1;LittleFS.files["/banned.txt"]="192.0.2.10\n";
  assert(batchClients("unban","192.0.2.10")==200&&numBanned==0);
  assert(numClients==0);
  // Limits count unique devices: a duplicate after 96 valid selections is legal.
  String selected;
  for(int i=0;i<MAX_CLIENTS;++i){clients[i]=Dev{};clients[i].ip=IPAddress(192,0,2,i+1);clients[i].allowed=1;selected+=IPAddress(clients[i].ip).toString()+"\n";}
  numClients=MAX_CLIENTS;selected+="192.0.2.1\n";
  assert(batchClients("unban",selected)==200&&numClients==MAX_CLIENTS);
  original=LittleFS.files;LittleFS.failRename=true;assert(batchClients("ban","192.0.2.1")==507);LittleFS.failRename=false;
  assert(LittleFS.files==original&&numBanned==0&&!clients[0].banned);
  assert(batchClients("ban","192.0.2.1\n192.0.2.2")==200&&numBanned==2);
  assert(batchClients("unban","192.0.2.1")==200&&numBanned==1&&!clients[0].banned&&clients[1].banned);
  assert(batchClients("ban","192.0.2.3\nunknown")==400&&numBanned==1);
  assert(batchClients("unban","192.0.2.2")==200&&numBanned==0);
  assert(batchClients("whitelist","192.0.2.1")==200&&numAllowed==1&&numBanned==0);
  assert(LittleFS.files["/client-access.cfg"]=="w\t192.0.2.1\n");
  assert(batchClients("ban","192.0.2.1")==200&&numBanned==1&&numAllowed==0);
  assert(LittleFS.files["/client-access.cfg"]=="b\t192.0.2.1\n");
  assert(batchClients("unban","192.0.2.1")==200&&numBanned==0);
  LittleFS.failRename=true;assert(batchClients("whitelist","192.0.2.1")==507);LittleFS.failRename=false;
  assert(numAllowed==0&&numBanned==0&&LittleFS.files["/client-access.cfg"].empty());
  assert(batchClients("whitelist","192.0.2.1\n192.0.2.2")==200&&numAllowed==2);
  assert(batchClients("unwhitelist","192.0.2.1")==200&&numAllowed==1);
  assert(LittleFS.files["/blocklist.bin"]=="ORIGINAL BIN");
  assert(LittleFS.files["/blocklist.bin"]=="ORIGINAL BIN");
  std::cout<<"PASS actual single/batch controls: atomic storage faults, validation, duplicate selection, client cleanup and unrelated BIN preservation\n";
}
