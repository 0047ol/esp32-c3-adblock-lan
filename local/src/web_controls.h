#pragma once
#include "client_fields.h"
#include "bounded_http.h"
#include "text_storage.h"

static String clientKey(const Dev& c){
  bool known=false;for(uint8_t b:c.mac)if(b)known=true;
  char key[18];if(known)snprintf(key,sizeof(key),"m%02x%02x%02x%02x%02x%02x",c.mac[0],c.mac[1],c.mac[2],c.mac[3],c.mac[4],c.mac[5]);else snprintf(key,sizeof(key),"i%08lx",(unsigned long)c.ip);return key;
}
static bool labelKey(const String& key){if(!((key.length()==13&&key[0]=='m')||(key.length()==9&&key[0]=='i')))return false;for(unsigned i=1;i<key.length();++i)if(!isxdigit((unsigned char)key[i])||isupper((unsigned char)key[i]))return false;return true;}
static String clientIpKey(const Dev& c){char key[10];snprintf(key,sizeof(key),"i%08lx",(unsigned long)c.ip);return key;}
static bool validLabels(){
  File file=LittleFS.open("/client-names.cfg","r");if(!file)return !LittleFS.exists("/client-names.cfg");
  if(file.size()>14000)return false;unsigned lines=0;String keys="\n";
  if(!keys.reserve(1345))return false;
  while(file.available()){
    String line=file.readStringUntil('\n');int at=line.indexOf('\t');String key=line.substring(0,at),name=line.substring(at+1);
    if(++lines>96||at<1||!labelKey(key)||strlen(name.c_str())!=name.length()||!ClientFields::label(name.c_str())||keys.indexOf("\n"+key+"\n")>=0)return false;
    if(!keys.concat(key)||!keys.concat("\n"))return false;
  }return true;
}
static void refreshLabels(){
  bool needed=false;
  for(int i=0;i<numClients;++i){uint8_t mac[6];getMac(clients[i].ip,mac);bool known=false;for(uint8_t b:mac)if(b)known=true;
    if(known&&memcmp(mac,clients[i].mac,6)){memcpy(clients[i].mac,mac,6);clients[i].label="";clients[i].labelLoaded=false;}
    if(!clients[i].labelLoaded)needed=true;
  }if(!needed)return;
  if(!validLabels())return;
  File file=LittleFS.open("/client-names.cfg","r");
  for(int i=0;i<numClients;++i)if(!clients[i].labelLoaded)clients[i].label="";
  unsigned lines=0;
  while(file&&file.available()&&lines++<96){String line=file.readStringUntil('\n');int separator=line.indexOf('\t');if(separator<1)continue;
    String key=line.substring(0,separator),label=line.substring(separator+1);if(!labelKey(key)||!ClientFields::label(label.c_str()))continue;
    for(int i=0;i<numClients;++i)if(!clients[i].labelLoaded&&(clientKey(clients[i])==key||(clientIpKey(clients[i])==key&&!clients[i].label.length())))clients[i].label=label;
  }for(int i=0;i<numClients;++i)clients[i].labelLoaded=true;
}
static void handleClientLabel(const String& body){
  if(!requireAuth())return;ClientFields::Values fields;
  if(body.length()>512||!ClientFields::Parser(body.c_str(),body.length()).read(fields)||fields.fields!=1||!ClientFields::label(fields.name,true)){web.send(400,"text/plain; charset=utf-8","备注最多 24 字，不含控制字符。");return;}
  refreshLabels();
  IPAddress ip;int found=-1;if(ip.fromString(web.header("X-Client-IP")))for(int i=0;i<numClients;++i)if(clients[i].ip==(uint32_t)ip)found=i;
  if(found<0){web.send(404,"text/plain; charset=utf-8","客户端已不存在，请刷新。");return;}
  String key=clientKey(clients[found]),text;File f=LittleFS.open("/client-names.cfg","r");
  if(!labelKey(key)){web.send(503,"text/plain","insufficient_heap");return;}
  if(!validLabels()){web.send(503,"text/plain","labels_unavailable_preserved");return;}
  if(!text.reserve((f?f.size():0)+112)){web.send(503,"text/plain","insufficient_heap");return;}
  size_t expected=0;
  unsigned lines=0;while(f&&f.available()){
    String line=f.readStringUntil('\n');int separator=line.indexOf('\t');
    if(++lines>96||separator<1||!labelKey(line.substring(0,separator))||!ClientFields::label(line.substring(separator+1).c_str())){web.send(503,"text/plain","labels_invalid_preserved");return;}
    if(line.substring(0,separator)!=key&&line.substring(0,separator)!=clientIpKey(clients[found])){text+=line+"\n";expected+=line.length()+1;}else --lines;
  }f.close();
  if(fields.name[0]){if(lines>=96){web.send(409,"text/plain; charset=utf-8","最多保存 96 个客户端备注。");return;}text+=key+"\t"+fields.name+"\n";expected+=key.length()+strlen(fields.name)+2;}
  if(text.length()!=expected||!TextStorage::replace("/client-names.cfg",text)){web.send(507,"text/plain; charset=utf-8","保存失败，原备注保留。");return;}
  for(int i=0;i<numClients;++i)clients[i].labelLoaded=false;refreshLabels();web.send(200,"application/json","{\"ok\":true}");
}
static bool normalizedMember(const String& set,const char* value){
  if(!*value)return false;
  const char* start=set.c_str();const char* at=start;size_t n=strlen(value);
  while((at=strstr(at,value))){if((at==start||at[-1]=='\n')&&at[n]=='\n')return true;++at;}
  return false;
}
template<class F> static bool walkNewRules(const String& normalized,F fn){
  int pos=1;
  while(pos<(int)normalized.length()){
    int end=normalized.indexOf('\n',pos);if(end<pos||end-pos>255)return false;char domain[256];size_t n=end-pos;
    memcpy(domain,normalized.c_str()+pos,n);domain[n]=0;pos=end+1;
    bool exists=false;for(int i=0;i<numCustom;++i)if(customDom[i]==domain)exists=true;
    if(!exists)fn(domain);
  }return true;
}
static void saveRuleChanges(const String& normalized,bool remove){
  unsigned nextCount=0;size_t bytes=0;
  for(int i=0;i<numCustom;++i)if(!remove||!normalizedMember(normalized,customDom[i].c_str())){++nextCount;bytes+=customDom[i].length()+1;}

  if(!remove&&!walkNewRules(normalized,[&](const char* value){++nextCount;bytes+=strlen(value)+1;})){web.send(400,"text/plain","invalid_rules");return;}
  if(nextCount>MAX_CUSTOM){web.send(409,"text/plain; charset=utf-8","最多保存 200 条规则，本次未写入。");return;}
  if(nextCount==(unsigned)numCustom){web.send(200,"text/plain; charset=utf-8","规则未变化。");return;}
  size_t total=LittleFS.totalBytes(),used=LittleFS.usedBytes();if(total<used||total-used<bytes+8192){web.send(507,"text/plain","insufficient_storage");return;}
  File f=LittleFS.open("/custom.txt.tmp","w");if(!f){web.send(507,"text/plain","storage_unavailable");return;}size_t written=0;
  auto write=[&](const char* value){written+=f.print(value);written+=f.print('\n');};
  for(int i=0;i<numCustom;++i)if(!remove||!normalizedMember(normalized,customDom[i].c_str()))write(customDom[i].c_str());
  bool complete=remove||walkNewRules(normalized,write);f.flush();f.close();File check=LittleFS.open("/custom.txt.tmp","r");bool ok=complete&&check&&check.size()==bytes&&written==bytes;check.close();
  if(!ok||!LittleFS.rename("/custom.txt.tmp","/custom.txt")){LittleFS.remove("/custom.txt.tmp");web.send(507,"text/plain; charset=utf-8","保存失败，原规则保留。");return;}
  loadCustom();web.send(200,"text/plain; charset=utf-8","规则已保存。");
}
static void handleRuleBatch(const String& body){
  if(!requireAuth())return;String action=web.header("X-Batch-Action");bool remove=action=="remove";
  if(!remove&&action!="add"){web.send(400,"text/plain","invalid_action");return;}
  String normalized="\n";unsigned lines=0;int position=0;
  while(position<(int)body.length()){
    int end=body.indexOf('\n',position);if(end<0)end=body.length();String value=body.substring(position,end);value.trim();position=end+1;if(!value.length())continue;
    char domain[256];if(++lines>200||!DomainRules::normalize(value.c_str(),value.length(),domain)){web.send(400,"text/plain; charset=utf-8","规则无效或超过 200 条，本次未写入。");return;}
    if(!normalizedMember(normalized,domain)&&(!normalized.concat(domain)||!normalized.concat("\n"))){web.send(503,"text/plain","insufficient_heap");return;}
  }if(!lines){web.send(400,"text/plain","empty_batch");return;}
  saveRuleChanges(normalized,remove);
}
static void handleCustom(bool remove){
  String input=web.arg("d");char domain[256];
  if(!DomainRules::normalize(input.c_str(),input.length(),domain)){web.send(400,"text/plain; charset=utf-8","域名无效，请填写 example.com 或 *.example.com，不要填写完整 URL。");return;}
  bool exists=false;for(int i=0;i<numCustom;++i)if(customDom[i]==domain)exists=true;
  if(!remove&&exists){web.send(409,"text/plain; charset=utf-8","规则已存在。");return;}
  if(remove&&!exists){web.send(404,"text/plain; charset=utf-8","规则不存在。");return;}
  String normalized="\n";
  if(!normalized.concat(domain)||!normalized.concat("\n")){web.send(503,"text/plain","insufficient_heap");return;}
  saveRuleChanges(normalized,remove);
}
static bool saveClientAccess(const uint32_t* nextBans,unsigned banCount,const uint32_t* nextAllows,unsigned allowCount){
  String text;
  if(!text.reserve((banCount+allowCount)*18))return false;
  auto append=[&](const uint32_t* values,unsigned count,char kind){for(unsigned i=0;i<count;++i){String address=IPAddress(values[i]).toString();if(address.length()<7||!text.concat(String(kind)+"\t"+address+"\n"))return false;}return true;};
  if(!append(nextBans,banCount,'b')||!append(nextAllows,allowCount,'w')||!TextStorage::replace("/client-access.cfg",text))return false;
  memcpy(bannedIP,nextBans,banCount*sizeof(uint32_t));numBanned=banCount;
  memcpy(allowedIP,nextAllows,allowCount*sizeof(uint32_t));numAllowed=allowCount;
  for(int i=0;i<numClients;++i){
    clients[i].banned=isBannedIP(clients[i].ip);
    if(!clients[i].banned&&!isAllowedIP(clients[i].ip)&&!clients[i].blocked&&!clients[i].allowed){
      for(int j=i;j+1<numClients;++j)clients[j]=clients[j+1];
      clients[--numClients]=Dev{};--i;
    }
  }
  return true;
}
static void handleBan(){
  if(!requireAuth())return;IPAddress ip;
  if(!ip.fromString(web.arg("ip"))||ip==IPAddress(0,0,0,0)||ip[0]>=224){web.send(400,"text/plain; charset=utf-8","客户端 IP 无效。");return;}
  bool allowMode=web.uri()=="/whitelist",remove=allowMode?isAllowedIP(ip):isBannedIP(ip);
  uint32_t nextBans[MAX_BAN],nextAllows[MAX_BAN];unsigned bans=0,allows=0;
  for(int i=0;i<numBanned;++i)if(bannedIP[i]!=(uint32_t)ip)nextBans[bans++]=bannedIP[i];
  for(int i=0;i<numAllowed;++i)if(allowedIP[i]!=(uint32_t)ip)nextAllows[allows++]=allowedIP[i];
  if(!remove){if(allowMode){if(allows>=MAX_BAN){web.send(409,"text/plain; charset=utf-8","最多添加 32 台白名单设备。");return;}nextAllows[allows++]=ip;}
    else {if(bans>=MAX_BAN){web.send(409,"text/plain; charset=utf-8","最多禁用 32 个 IP。");return;}nextBans[bans++]=ip;}}
  if(!saveClientAccess(nextBans,bans,nextAllows,allows)){web.send(507,"text/plain; charset=utf-8","保存失败，原配置已保留。");return;}
  web.send(200,"text/plain","ok");
}
static void handleClientBatch(const String& body){
  if(!requireAuth())return;String action=web.header("X-Batch-Action");if(action!="ban"&&action!="unban"&&action!="whitelist"&&action!="unwhitelist"){web.send(400,"text/plain","invalid_action");return;}
  uint32_t selected[MAX_CLIENTS];unsigned selectedCount=0;int position=0;
  while(position<(int)body.length()){
    int end=body.indexOf('\n',position);if(end<0)end=body.length();String value=body.substring(position,end);value.trim();position=end+1;if(!value.length())continue;IPAddress ip;bool found=false;
    if(ip.fromString(value))for(int i=0;i<numClients;++i)if(clients[i].ip==(uint32_t)ip)found=true;
    if(!found){web.send(400,"text/plain; charset=utf-8","客户端已不存在，本次未修改。");return;}
    bool duplicate=false;for(unsigned i=0;i<selectedCount;++i)if(selected[i]==(uint32_t)ip)duplicate=true;
    if(duplicate)continue;
    if(selectedCount>=MAX_CLIENTS){web.send(400,"text/plain","too_many_clients");return;}
    selected[selectedCount++]=(uint32_t)ip;
  }if(!selectedCount){web.send(400,"text/plain","empty_batch");return;}
  uint32_t nextBans[MAX_BAN],nextAllows[MAX_BAN];unsigned bans=numBanned,allows=numAllowed;memcpy(nextBans,bannedIP,bans*sizeof(uint32_t));memcpy(nextAllows,allowedIP,allows*sizeof(uint32_t));
  for(unsigned i=0;i<selectedCount;++i){uint32_t* current=(action=="whitelist"||action=="unwhitelist")?nextAllows:nextBans;unsigned& count=(action=="whitelist"||action=="unwhitelist")?allows:bans;int found=-1;
    for(unsigned j=0;j<count;++j)if(current[j]==selected[i])found=j;bool add=action=="ban"||action=="whitelist";
    if(add){if(found<0){if(count>=MAX_BAN){web.send(409,"text/plain; charset=utf-8",action=="whitelist"?"最多白名单 32 台设备，本次未修改。":"最多禁用 32 个 IP，本次未修改。");return;}current[count++]=selected[i];}
      uint32_t* other=current==nextBans?nextAllows:nextBans;unsigned& otherCount=current==nextBans?allows:bans;for(unsigned j=0;j<otherCount;++j)if(other[j]==selected[i]){for(unsigned k=j;k+1<otherCount;++k)other[k]=other[k+1];--otherCount;break;}}
    else if(found>=0){for(unsigned j=found;j+1<count;++j)current[j]=current[j+1];--count;}
  }
  if(!saveClientAccess(nextBans,bans,nextAllows,allows)){web.send(507,"text/plain; charset=utf-8","保存失败，原配置保留。");return;}
  web.send(200,"text/plain; charset=utf-8",action=="whitelist"?"白名单设备已保存，已解除禁用。":action=="unwhitelist"?"设备已移出白名单。":"设备访问状态已保存。");
}
static void handlePublicCheck(){
  if(!requireReadAuth())return;String input=web.arg("d");char domain[256];
  if(!DomainRules::normalize(input.c_str(),input.length(),domain)||!strncmp(domain,"*.",2)){web.send(400,"text/plain; charset=utf-8","请输入完整域名，不要填写 URL 或通配符。");return;}
  const char* current=domain;String match;
  while(current&&*current){if(isBlockedHash(BlocklistInput::hash(current,strlen(current)))){match=current;break;}
    if(current!=domain&&isBlockedHash(BlocklistInput::hash(current,strlen(current),true))){match="*."+String(current);break;}
    const char* dot=strchr(current,'.');if(!dot||!strchr(dot+1,'.'))break;current=dot+1;
  }web.send(200,"application/json; charset=utf-8",String("{\"domain\":\"")+domain+"\",\"matched\":"+(match.length()?"true":"false")+",\"rule\":"+(match.length()?"\""+match+"\"":"null")+"}");
}
static void routeClientControls(const String& body){if(web.method()!=HTTP_POST){web.send(405);return;}if(web.uri()=="/api/clients/label")handleClientLabel(body);else if(web.uri()=="/api/clients/batch")handleClientBatch(body);else web.send(404);}
static void routeRuleControls(const String& body){if(web.method()==HTTP_POST&&web.uri()=="/api/rules/batch")handleRuleBatch(body);else web.send(405);}
