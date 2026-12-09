#include "lan_json.h"
#include <Arduino.h>
#include <LittleFS.h>
#include <MD5Builder.h>
#include <esp_system.h>
#include "data_fields.h"
#include "bounded_http.h"
#include "text_storage.h"
#include "json_file.h"
#include "json_response.h"
#include "doctor_report.h"
#include <memory>
#include <new>
#include "cooperative_write.h"
#ifdef ARDUINO_ARCH_ESP32
#include "cooperative_web.h"
#include "reply_streams.h"
#endif

namespace LanJson {
// One bound for creation and reload; the on-Flash format stays compatible.
static constexpr unsigned LIMIT=ENDPOINT_LIMIT,STORED_LIMIT=ENDPOINT_LIMIT;
enum class SourceStatus:uint8_t {Manual,Ready,Updated,Unchanged,DownloadFailed,InvalidJson,StorageFailed};
struct Item {uint32_t id=0;char name[97]={},slug[33]={},tag[35]={};uint32_t bytes=0;bool enabled=false,remote=false,report=false,hasSource=false;uint32_t seconds=86400,lastAttempt=0;SourceStatus sourceStatus=SourceStatus::Manual;};
static Item items[STORED_LIMIT];static unsigned count=0;static bool ready=false;
static WebServer* http;static bool (*authWrite)();
static bool (*authRead)();
static Download downloadJson=nullptr;static unsigned sourceCursor=0;static uint32_t lastDispatch=0;static uint16_t scanAfterMs=250;
static Progress work=nullptr;
static const char* INDEX="/datasets.cfg";
static String path(uint32_t id){char name[24];snprintf(name,sizeof(name),"/ds-%08lx.json",(unsigned long)id);return name;}
static String sourcePath(uint32_t id){char name[24];snprintf(name,sizeof(name),"/ds-%08lx.src",(unsigned long)id);return name;}
static String idText(uint32_t id){char value[9];snprintf(value,sizeof(value),"%08lx",(unsigned long)id);return value;}
static String escape(const char* value){String s;for(const uint8_t* p=(const uint8_t*)value;*p;++p){if(*p=='"'||*p=='\\')s+='\\';s+=(char)*p;}return s;}
static void error(int code,const char* message){http->sendHeader("Cache-Control","no-store");http->send(code,"application/json; charset=utf-8",String("{\"error\":\"")+message+"\"}");}
static bool readAuth(){http->sendHeader("Cache-Control","no-store");if(authRead())return true;http->send(401,"text/plain; charset=utf-8","需要登录");return false;}
static void cors(){http->sendHeader("Access-Control-Allow-Origin","*");http->sendHeader("Access-Control-Allow-Methods","GET, OPTIONS");http->sendHeader("Access-Control-Allow-Headers","If-None-Match");http->sendHeader("Access-Control-Expose-Headers","ETag");}
static void tag(Item& item,const String& raw){MD5Builder digest;digest.begin();digest.add((uint8_t*)raw.c_str(),raw.length());digest.calculate();strlcpy(item.tag,("\""+digest.toString()+"\"").c_str(),sizeof(item.tag));item.bytes=raw.length();}
static bool inspect(Item& item){
  JsonMeta meta;if(!inspectJson(path(item.id),meta,work))return false;
  strlcpy(item.tag,meta.tag,sizeof(item.tag));item.bytes=meta.bytes;return true;
}
static bool readSource(const Item& item,DataFields::Source& source){
  // An absent manual-source file is normal. Remember its presence in the
  // Item's existing padding; metadata reads must not reopen a missing file
  // (the pinned SDK logs each failed exists() and probes Flash twice).
  if(!item.hasSource)return !item.remote&&!item.report;
  File file=LittleFS.open(sourcePath(item.id),"r");if(!file||file.size()>2304)return false;
  String raw;if(!raw.reserve(file.size()))return false;uint8_t buffer[128];
  while(file.available()){size_t n=file.read(buffer,sizeof(buffer));if(!n||!raw.concat((const char*)buffer,n))return false;}
  return DataFields::Parser(raw.c_str(),raw.length()).readSource(source);
}
static const char* sourceStatus(SourceStatus status){
  switch(status){
    case SourceStatus::Ready:return "已配置，等待更新";
    case SourceStatus::Updated:return "最近更新成功";
    case SourceStatus::Unchanged:return "最近检查成功，内容未变";
    case SourceStatus::DownloadFailed:return "下载失败，旧数据保留";
    case SourceStatus::InvalidJson:return "JSON 无效或超过 256 KiB，旧数据保留";
    case SourceStatus::StorageFailed:return "存储失败，旧数据保留";
    default:return "手动编辑";
  }
}
static String metadata(const Item& item){
  DataFields::Source source;if(!readSource(item,source))return String();
  const char* mode=source.mode==1?"remote":source.mode==2?"post":"manual";
  return String("{\"id\":\"")+idText(item.id)+"\",\"name\":\""+escape(item.name)+"\",\"path\":\"/data/"+item.slug+"\",\"enabled\":"+(item.enabled?"true":"false")+",\"bytes\":"+item.bytes+",\"etag\":\""+escape(item.tag)+"\",\"source\":{\"mode\":\""+mode+"\",\"url\":\""+escape(source.url)+"\",\"seconds\":"+item.seconds+",\"keyConfigured\":"+(source.key[0]?"true":"false")+",\"reportUrl\":\"/data/"+item.slug+"/report\",\"status\":\""+sourceStatus(item.sourceStatus)+"\",\"error\":"+(item.sourceStatus>=SourceStatus::DownloadFailed?"true":"false")+"}}";
}
static bool saveIndex(int omit=-1,const Item* replacement=nullptr,bool append=false){
  size_t expected=10;
  for(unsigned i=0;i<count;++i){const Item* entry=(int)i==omit?replacement:&items[i];if(entry)expected+=13+strlen(entry->slug)+strlen(entry->name);}
  if(append&&replacement)expected+=13+strlen(replacement->slug)+strlen(replacement->name);
  String text="datasets1\n";
  if(!text.reserve(expected))return false;
  auto add=[&](const Item& item){text+=idText(item.id)+"\t"+(item.enabled?"1":"0")+"\t"+item.slug+"\t"+item.name+"\n";};
  for(unsigned i=0;i<count;++i){if((int)i==omit){if(replacement)add(*replacement);}else add(items[i]);}
  if(append&&replacement)add(*replacement);return text.length()==expected&&TextStorage::replace(INDEX,text);
}
static bool parseId(const String& value,uint32_t& id){
  if(value.length()!=8)return false;id=0;for(char c:value){unsigned v=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:16;if(v>15)return false;id=(id<<4)|v;}return id!=0;
}
static bool load(){
  count=0;if(!LittleFS.exists(INDEX))return true;
  File f=LittleFS.open(INDEX,"r");if(!f||f.size()>10+STORED_LIMIT*142||f.readStringUntil('\n')!="datasets1")return false;
  while(f.available()){
    if(count>=STORED_LIMIT)return false;String line=f.readStringUntil('\n');int a=line.indexOf('\t'),b=line.indexOf('\t',a+1),c=line.indexOf('\t',b+1);
    if(a!=8||b!=10||c<12)return false;Item item;
    if(!parseId(line.substring(0,a),item.id)||(line[9]!='0'&&line[9]!='1'))return false;
    String slug=line.substring(b+1,c),name=line.substring(c+1);
    if(strlen(slug.c_str())!=slug.length()||strlen(name.c_str())!=name.length()||!DataFields::slug(slug.c_str())||!DataFields::label(name.c_str()))return false;
    for(unsigned i=0;i<count;++i)if(items[i].id==item.id||slug==items[i].slug||name==items[i].name)return false;
    strlcpy(item.slug,slug.c_str(),sizeof(item.slug));strlcpy(item.name,name.c_str(),sizeof(item.name));item.enabled=line[9]=='1';
    if(!inspect(item)){item.enabled=false;strlcpy(item.tag,"\"unavailable\"",sizeof(item.tag));}
    item.hasSource=LittleFS.exists(sourcePath(item.id));
    DataFields::Source source;if(!readSource(item,source))return false;
    item.remote=source.mode==1;item.report=source.mode==2;item.seconds=source.seconds;item.lastAttempt=millis();
    item.sourceStatus=item.remote?SourceStatus::Ready:SourceStatus::Manual;
    items[count++]=item;
  }return true;
}
static void cleanOrphans(){
  LittleFS.remove("/datasets.cfg.tmp");
  File root=LittleFS.open("/");File f=root.openNextFile();
  while(f){String filename=f.name();f.close();if(!filename.startsWith("/"))filename="/"+filename;
    bool temp=filename.endsWith(".tmp");uint32_t id=0;bool owned=false;
    for(const char* suffix:{".json",".json.tmp",".src",".src.tmp",".report.tmp"})if(filename.length()==12+strlen(suffix)&&filename.endsWith(suffix))owned=true;
    if(owned&&filename.startsWith("/ds-")&&parseId(filename.substring(4,12),id)){
      bool referenced=false;for(unsigned i=0;i<count;++i)if(items[i].id==id)referenced=true;
      if(temp||!referenced)LittleFS.remove(filename);
    }f=root.openNextFile();
  }
}
#ifdef ARDUINO_ARCH_ESP32
static ReplyStreams<WiFiClient,File,3,2872> replies;
void pollReads(){
  static uint32_t last=0;uint32_t now=millis();if(now==last)return;last=now;
  replies.step(now,[](WiFiClient& c,const uint8_t* bytes,size_t len)->int{
    if(c.fd()<0)return -1;
    int n=::send(c.fd(),bytes,len,MSG_DONTWAIT);
    return n<0&&(errno==EWOULDBLOCK||errno==EAGAIN||errno==EINTR)?0:n;
  });
}
static void finishReaders(uint32_t id){while(replies.reading(id)){pollReads();if(work)work();delay(1);}}
#else
void pollReads(){}
static void finishReaders(uint32_t){}
#endif
static void read(const Item& item,bool publicly){
  http->sendHeader("Cache-Control","no-cache");http->sendHeader("X-Content-Type-Options","nosniff");
  if(publicly&&!item.enabled){error(404,"endpoint_disabled");return;}
#ifdef ARDUINO_ARCH_ESP32
  if(publicly){
    pollReads();
    // A conditional hit needs no body slot. Otherwise reject a full queue
    // before opening LittleFS, including when file descriptors are scarce.
    if(replies.full()&&http->header("If-None-Match")!=item.tag){
      http->sendHeader("Retry-After","1");error(503,"read_capacity_busy");return;
    }
  }
#endif
  File f=LittleFS.open(path(item.id),"r");if(!f||!item.bytes){error(503,"storage_unavailable");return;}
  http->sendHeader("ETag",item.tag);if(http->header("If-None-Match")==item.tag){http->send(304);return;}
#ifdef ARDUINO_ARCH_ESP32
  if(publicly){
    const size_t bytes=f.size();if(bytes!=item.bytes){error(503,"storage_unavailable");return;}
    auto client=http->client();client.setNoDelay(true);
    http->setContentLength(bytes);http->send(200,"application/json; charset=utf-8","");
    if(replies.add(client,f,bytes,item.id,millis()))pollReads();
    return;
  }
#endif
  // WiFiClient::write(Stream&) advances the file even after a short socket
  // write. Retry the unsent bytes explicitly and service DNS between chunks.
  http->setContentLength(f.size());http->send(200,"application/json; charset=utf-8","");
  auto client=http->client();uint8_t buffer[1024];size_t remaining=f.size();uint32_t started=millis();
  while(remaining){
    size_t wanted=remaining<sizeof(buffer)?remaining:sizeof(buffer),n=f.read(buffer,wanted);
    if(n!=wanted){Serial.println("[data] response file read failed");client.stop();return;}
    size_t offset=0;
    while(offset<n){
      size_t sent=CooperativeWrite::socketWrite(client,buffer+offset,n-offset,work);
      if(!sent||sent>n-offset||(uint32_t)(millis()-started)>30000){Serial.printf("[data] response interrupted: %u remaining, %u sent, %lu ms\n",(unsigned)remaining,(unsigned)sent,(unsigned long)(millis()-started));client.stop();return;}
      offset+=sent;if(work)work();
    }
    remaining-=n;
    // Pace long replies, giving the TCP/IP and idle tasks a scheduling slot.
    delay(2);
  }
}
static bool matches(const Item& item){
  if(!http->hasHeader("If-Match")){error(428,"if_match_required");return false;}
  if(http->header("If-Match")!=item.tag){error(412,"data_changed_reload_first");return false;}return true;
}
// Intercept content PUT before BoundedHttp: keep metadata requests small and
// stream the document to a temporary Flash file rather than a 256 KiB String.
class ContentUpload:public RequestHandler {
  std::unique_ptr<JsonStage> stage;Item* target=nullptr;
  bool accepted=false,replied=false;size_t expected=0;
  void fail(HTTPRaw& raw,int code,const char* message){
    raw.totalSize=size_t(-1);
    error(code,message);replied=true;accepted=false;stage.reset();http->client().stop();
  }
 public:
  bool canHandle(HTTPMethod method,String uri)override{
    return method==HTTP_PUT&&uri.startsWith("/api/datasets/")&&uri.endsWith("/content");
  }
  bool canRaw(String)override{return true;}
  void raw(WebServer&,String uri,HTTPRaw& raw)override{
    if(raw.status==RAW_ABORTED){stage.reset();accepted=false;return;}
    if(raw.status!=RAW_START)return;
    // RAW_START precedes WebServer's response-length reset. An early error
    // must not inherit the Content-Length of the previous streamed response.
    http->setContentLength(CONTENT_LENGTH_NOT_SET);
    stage.reset();target=nullptr;accepted=false;replied=false;expected=0;
    // An early rejection must also end the framework's outer raw-body loop.
    // Otherwise it reads again from a closed socket and stalls unrelated DNS.
    raw.totalSize=size_t(-1);
    if(!authWrite()){replied=true;http->client().stop();return;}
    if(!ready){fail(raw,503,"catalog_unavailable_preserved");return;}
    String id=uri.substring(14,uri.length()-8);
    for(unsigned i=0;i<count;++i)if(idText(items[i].id)==id)target=&items[i];
    if(!target){fail(raw,404,"endpoint_not_found");return;}
    if(!matches(*target)){replied=true;http->client().stop();return;}
    if(target->remote||target->report){fail(raw,409,"source_read_only");return;}
    String length=http->header("Content-Length");bool valid=length.length()>0;
    for(char c:length){
      if(c<'0'||c>'9'||expected>MAX_BYTES/10){valid=false;break;}
      expected=expected*10+c-'0';if(expected>MAX_BYTES){valid=false;break;}
    }
    if(!valid){fail(raw,413,"max_262144_bytes_or_invalid_length");return;}
    if(!expected){fail(raw,400,"invalid_json");return;}
    String type=http->header("Content-Type");int parameter=type.indexOf(';');
    if(parameter>=0)type=type.substring(0,parameter);type.trim();type.toLowerCase();
    if(type!="application/json"&&type!="text/plain"){fail(raw,415,"unsupported_content_type");return;}
    stage.reset(new(std::nothrow) JsonStage(path(target->id),work));
    if(!stage){fail(raw,503,"insufficient_heap");return;}
    if(!stage->open(expected)){fail(raw,507,"storage_write_failed");return;}
    raw.totalSize=0;
    auto client=http->client();uint32_t started=millis();
    while(stage->size()<expected){
      size_t wanted=expected-stage->size();if(wanted>sizeof(raw.buf))wanted=sizeof(raw.buf);
      size_t n=CooperativeBody::read(client,raw.buf,wanted,started,work);raw.totalSize+=n;
      if(n!=wanted){Serial.printf("[data] short upload: expected=%u stored=%u read=%u wanted=%u total=%u elapsed=%lu\n",(unsigned)expected,(unsigned)stage->size(),(unsigned)n,(unsigned)wanted,(unsigned)raw.totalSize,(unsigned long)(millis()-started));fail(raw,400,"incomplete_body");return;}
      if((uint32_t)(millis()-started)>30000){fail(raw,408,"upload_timeout");return;}
      if(stage->write(raw.buf,n)!=n){fail(raw,507,"storage_write_failed");return;}
    }
    accepted=true;
  }
  bool handle(WebServer&,HTTPMethod,String)override{
    if(replied){stage.reset();return true;}
    if(!accepted||!stage||!target){error(400,"incomplete_body");stage.reset();return true;}
    if(!authWrite()||!matches(*target)){stage.reset();return true;}
    JsonMeta meta;
    if(!stage->seal(meta)){error(400,"invalid_json");stage.reset();return true;}
    if(strcmp(meta.tag,target->tag))finishReaders(target->id);
    if(!stage->commit(meta,target->tag)){error(507,"storage_write_failed");stage.reset();return true;}
    strlcpy(target->tag,meta.tag,sizeof(target->tag));target->bytes=meta.bytes;
    http->sendHeader("ETag",target->tag);http->send(200,"application/json","{\"ok\":true}");
    stage.reset();accepted=false;return true;
  }
};
static bool apiKeyMatches(const char* expected,const String& supplied){
  size_t a=strlen(expected),b=supplied.length();uint16_t diff=(uint16_t)(a^b);size_t n=a>b?a:b;
  for(size_t i=0;i<n;++i){uint8_t x=i<a?(uint8_t)expected[i]:0,y=i<b?(uint8_t)supplied[i]:0;diff|=x^y;}return diff==0&&a>0;
}
// Pack separators and adjacent records into the same bounded Flash write.
// Every flush still uses JsonStage's live space check and short-write guard.
class ReportStage {
  JsonStage& stage;uint8_t buffer[512];size_t used=0;
 public:
  explicit ReportStage(JsonStage& output):stage(output){}
  bool flush(){if(!used)return true;if(stage.write(buffer,used)!=used)return false;used=0;return true;}
  size_t write(const uint8_t* data,size_t length){
    size_t copied=0;
    while(copied<length){size_t n=length-copied;if(n>sizeof(buffer)-used)n=sizeof(buffer)-used;
      memcpy(buffer+used,data+copied,n);used+=n;copied+=n;
      if(used==sizeof(buffer)&&!flush())return 0;
    }return copied;
  }
  template<class Input> bool copy(Input& in,size_t start,size_t length){
    if(!in.seek(start))return false;
    while(length){size_t n=length;if(n>sizeof(buffer)-used)n=sizeof(buffer)-used;
      if(in.read(buffer+used,n)!=n)return false;used+=n;length-=n;
      if(used==sizeof(buffer)&&!flush())return false;if(work)work();
    }return true;
  }
};
// Reuse the existing 256-entry span workspace for the last validated document.
// Any manual/remote replacement changes its ETag and forces a complete rescan.
// No document bodies, decoded names or API keys are retained in this cache.
struct ReportIndex {
  DoctorSpan spans[256];size_t entries=0;uint32_t id=0,bytes=0;char tag[35]={};
  bool matches(const Item& item)const{return id==item.id&&!strcmp(tag,item.tag);}
  void remember(const Item& item,size_t size){id=item.id;bytes=size;strlcpy(tag,item.tag,sizeof(tag));}
};
static ReportIndex reportIndex;
template<class Input, class Release>
static int mergeReport(Item& item,Input& incoming, Release release){
  if(!incoming)return 400;const size_t reportBytes=incoming.size();DoctorReport update;
  if(!parseDoctorReport(incoming,0,reportBytes,update,work))return 400;
  File current=LittleFS.open(path(item.id),"r");
  if(!current)return 409;
  if(!reportIndex.matches(item)||reportIndex.bytes!=current.size()){
    reportIndex.id=0;
    if(!scanDoctorCatalog(current,reportIndex.spans,256,reportIndex.entries,work))return 409;
    reportIndex.remember(item,current.size());
  }
  auto& spans=reportIndex.spans;size_t entries=reportIndex.entries;
  int replaced=-1;for(size_t i=0;i<entries;++i)if(spans[i].id==update.id){replaced=(int)i;break;}
  if(replaced<0&&entries>=256)return 409;
  if(replaced>=0){DoctorReport existing;if(!parseDoctorReport(current,spans[replaced].start,spans[replaced].end-spans[replaced].start,existing,work))return 409;if(!strcmp(existing.pathTag,update.pathTag)&&!strcmp(existing.doctorsTag,update.doctorsTag))return 204;}
  size_t mergedBytes=2;for(size_t i=0;i<entries;++i)mergedBytes+=spans[i].end-spans[i].start;if(entries)mergedBytes+=entries-1;if(replaced<0){mergedBytes+=reportBytes;if(entries)++mergedBytes;}else mergedBytes+=reportBytes-(spans[replaced].end-spans[replaced].start);
  if(mergedBytes>MAX_BYTES)return 413;
  JsonStage stage(path(item.id),work);if(!stage.open(mergedBytes))return 507;
  ReportStage merged(stage);
  const uint8_t open='[',close=']';if(merged.write(&open,1)!=1)return 507;bool comma=false;
  auto separator=[&]()->bool{if(!comma){comma=true;return true;}const uint8_t c=',';return merged.write(&c,1)==1;};
  for(size_t i=0;i<entries;++i){if(!separator())return 507;if((int)i==replaced){if(!merged.copy(incoming,0,reportBytes))return 507;}else if(!merged.copy(current,spans[i].start,spans[i].end-spans[i].start))return 507;}
  if(replaced<0){if(!separator()||!merged.copy(incoming,0,reportBytes))return 507;}
  if(merged.write(&close,1)!=1||!merged.flush())return 507;current.close();JsonMeta meta;
  if(!stage.seal(meta))return 413;char previous[35];strlcpy(previous,item.tag,sizeof(previous));
  if(!release())return 507;
  if(strcmp(meta.tag,previous))finishReaders(item.id);
  if(!stage.commit(meta,previous))return 507;strlcpy(item.tag,meta.tag,sizeof(item.tag));item.bytes=meta.bytes;
  // Update offsets only after the atomic replacement succeeds. Failed writes,
  // validation and renames therefore leave both old document and index valid.
  size_t offset=1;
  for(size_t i=0;i<entries;++i){
    size_t length=(int)i==replaced?reportBytes:spans[i].end-spans[i].start;
    spans[i].start=offset;spans[i].end=offset+length;offset+=length+1;
  }
  if(replaced<0){spans[entries]={update.id,uint32_t(offset),uint32_t(offset+reportBytes)};++entries;}
  reportIndex.entries=entries;reportIndex.remember(item,item.bytes);return 204;
}
// The common small report uses a single bounded workspace. It is never a
// whole-document cache: larger reports keep the original streaming Flash path.
// In particular, unchanged small reports need no temporary Flash writes.
static uint8_t smallReport[2048];
class MemoryReport {
  const uint8_t* data;size_t length,offset=0;
 public:
  MemoryReport(const uint8_t* bytes,size_t count):data(bytes),length(count){}
  explicit operator bool()const{return data!=nullptr;}
  size_t size()const{return length;}
  bool seek(size_t position){if(position>length)return false;offset=position;return true;}
  size_t read(uint8_t* out,size_t count){if(count>length-offset)count=length-offset;memcpy(out,data+offset,count);offset+=count;return count;}
};
class ReportUpload:public RequestHandler {
  Item* target=nullptr;String temp;size_t expected=0;File file;bool accepted=false,replied=false;
  // Stop WebServer's outer raw loop too: otherwise rejected POSTs wait for
  // another body read after the socket was closed, blocking management/DNS.
  void fail(HTTPRaw& raw,int code,const char* message){raw.totalSize=size_t(-1);file.close();if(temp.length())LittleFS.remove(temp);error(code,message);replied=true;accepted=false;http->client().stop();}
 public:
  bool canHandle(HTTPMethod method,String uri)override{return method==HTTP_POST&&uri.startsWith("/data/")&&uri.endsWith("/report");}
  bool canRaw(String)override{return true;}
  void raw(WebServer&,String uri,HTTPRaw& raw)override{
    if(raw.status==RAW_ABORTED){file.close();if(temp.length())LittleFS.remove(temp);accepted=false;return;}if(raw.status!=RAW_START)return;
    http->setContentLength(CONTENT_LENGTH_NOT_SET);file.close();target=nullptr;temp="";expected=0;accepted=false;replied=false;
    if(!ready){fail(raw,503,"catalog_unavailable_preserved");return;}String slug=uri.substring(6,uri.length()-7);
    for(unsigned i=0;i<count;++i)if(slug==items[i].slug)target=&items[i];
    if(!target||!target->enabled||!target->report){fail(raw,404,"report_endpoint_unavailable");return;}
    DataFields::Source source;if(!readSource(*target,source)||source.mode!=2||!source.key[0]){fail(raw,404,"report_endpoint_unavailable");return;}
    if(!apiKeyMatches(source.key,http->header("X-API-Key"))){fail(raw,401,"invalid_api_key");return;}
    String length=http->header("Content-Length");bool valid=length.length()>0;
    for(char c:length){if(c<'0'||c>'9'||expected>MAX_BYTES/10){valid=false;break;}expected=expected*10+c-'0';if(expected>MAX_BYTES){valid=false;break;}}
    if(!valid||!expected){fail(raw,413,"max_262144_bytes_or_invalid_length");return;}
    String type=http->header("Content-Type");int parameter=type.indexOf(';');if(parameter>=0)type=type.substring(0,parameter);type.trim();type.toLowerCase();
    if(type!="application/json"){fail(raw,415,"application_json_required");return;}
    const bool small=expected<=sizeof(smallReport);
    if(!small){
      if(!FilesystemSpace::available(expected)){fail(raw,507,"storage_write_failed");return;}
      temp=String("/ds-")+idText(target->id)+".report.tmp";file=LittleFS.open(temp,"w");if(!file){fail(raw,507,"storage_write_failed");return;}
    }
    auto client=http->client();uint32_t started=millis();size_t received=0;
    // File.size() can lag buffered writes; count accepted bytes independently.
    while(received<expected){size_t want=expected-received;if(want>sizeof(raw.buf))want=sizeof(raw.buf);uint8_t* destination=small?smallReport+received:raw.buf;size_t n=CooperativeBody::read(client,destination,want,started,work);raw.totalSize+=n;
      if(n!=want){raw.totalSize=expected;fail(raw,400,"incomplete_body");return;}if((uint32_t)(millis()-started)>30000){raw.totalSize=expected;fail(raw,408,"upload_timeout");return;}
      if(!small&&file.write(raw.buf,n)!=n){raw.totalSize=expected;fail(raw,507,"storage_write_failed");return;}received+=n;if(work)work();}
    file.flush();file.close();accepted=true;
  }
  bool handle(WebServer&,HTTPMethod,String)override{
    if(replied)return true;if(!accepted||!target){error(400,"incomplete_body");if(temp.length())LittleFS.remove(temp);return true;}
    DataFields::Source source;if(!readSource(*target,source)||source.mode!=2||!apiKeyMatches(source.key,http->header("X-API-Key"))){LittleFS.remove(temp);error(401,"invalid_api_key");return true;}
    int result;
    if(expected<=sizeof(smallReport)){MemoryReport incoming(smallReport,expected);result=mergeReport(*target,incoming,[](){return true;});}
    else{File incoming=LittleFS.open(temp,"r");result=mergeReport(*target,incoming,[&](){
      incoming.close();if(!LittleFS.remove(temp))return false;temp="";return true;
    });}
    if(temp.length())LittleFS.remove(temp);accepted=false;temp="";
    if(result==204){http->sendHeader("ETag",target->tag);http->send(204);return true;}
    if(result==400){error(400,"invalid_report_json_or_fields");return true;}if(result==409){error(409,"current_data_invalid_duplicate_id_or_256_computer_limit");return true;}
    if(result==413){error(413,"merged_data_exceeds_262144_bytes");return true;}error(507,"storage_write_failed_original_preserved");return true;
  }
};
static bool refresh(Item& item){
  item.lastAttempt=millis();
  DataFields::Source source;String detail;JsonStage stage(path(item.id),work);JsonMeta meta;
  if(!readSource(item,source)||!source.url[0]||!downloadJson||!downloadJson(source.url,stage,detail))item.sourceStatus=SourceStatus::DownloadFailed;
  else if(!stage.seal(meta))item.sourceStatus=SourceStatus::InvalidJson;
  else {
    bool same=!strcmp(meta.tag,item.tag);
    if(!same)finishReaders(item.id);
    if(!stage.commit(meta,item.tag))item.sourceStatus=SourceStatus::StorageFailed;
    else{strlcpy(item.tag,meta.tag,sizeof(item.tag));item.bytes=meta.bytes;item.sourceStatus=same?SourceStatus::Unchanged:SourceStatus::Updated;}
  }
  item.lastAttempt=lastDispatch=millis();scanAfterMs=250;
  return item.sourceStatus==SourceStatus::Updated||item.sourceStatus==SourceStatus::Unchanged;
}
static void manage(const String& body){
  const auto method=http->method();if(method==HTTP_GET){if(!readAuth())return;}else if(!authWrite())return;
  if(!ready){error(503,"catalog_unavailable_preserved");return;}
  String uri=http->uri();
  if(uri=="/api/datasets"){
    if(method==HTTP_GET){
      // Check sources before committing HTTP 200; never retain the whole catalog.
      for(unsigned i=0;i<count;++i){
        DataFields::Source source;
        if(!readSource(items[i],source)){error(503,"source_unavailable_preserved");return;}
        if(work)work();
      }
      JsonResponse response(*http);response.object();
      response.number("limit",LIMIT);response.number("maxBytes",MAX_BYTES);response.array("items");
      for(unsigned i=0;i<count;++i){
        String entry=metadata(items[i]);
        if(!entry.length()){http->client().stop();return;}
        if(i)response.write(',');response.print(entry);
        if(work)work();
      }
      response.endArray();response.endObject();response.finish();return;
    }
    if(method!=HTTP_POST){error(405,"method_not_allowed");return;}
    DataFields::Values fields;if(body.length()>512||!DataFields::Parser(body.c_str(),body.length()).read(fields)||fields.fields!=3||!DataFields::label(fields.name)||!DataFields::slug(fields.slug)){error(400,"invalid_name_or_path");return;}
    if(count>=LIMIT){String reason="max_"+String(LIMIT)+"_endpoints";error(409,reason.c_str());return;}
    for(unsigned i=0;i<count;++i)if(!strcmp(items[i].slug,fields.slug)||!strcmp(items[i].name,fields.name)){error(409,"duplicate_name_or_path");return;}
    Item item;strlcpy(item.name,fields.name,sizeof(item.name));strlcpy(item.slug,fields.slug,sizeof(item.slug));item.enabled=true;
    do{item.id=esp_random();}while(!item.id||LittleFS.exists(path(item.id))||LittleFS.exists(sourcePath(item.id)));
    if(!TextStorage::replace(path(item.id),"{}\n")){error(507,"storage_write_failed");return;}
    tag(item,"{}\n");if(!saveIndex(-1,&item,true)){LittleFS.remove(path(item.id));error(507,"catalog_write_failed");return;}
    items[count++]=item;http->send(201,"application/json; charset=utf-8",metadata(item));return;
  }
  String tail=uri.substring(14);bool content=tail.endsWith("/content"),sourceRoute=tail.endsWith("/source"),refreshRoute=tail.endsWith("/refresh");
  if(content)tail=tail.substring(0,tail.length()-8);else if(sourceRoute)tail=tail.substring(0,tail.length()-7);else if(refreshRoute)tail=tail.substring(0,tail.length()-8);
  int found=-1;for(unsigned i=0;i<count;++i)if(idText(items[i].id)==tail)found=i;
  if(found<0){error(404,"endpoint_not_found");return;}Item& item=items[found];
  if(content&&method==HTTP_GET){read(item,false);return;}
  if(!matches(item))return;
  if(sourceRoute&&method==HTTP_PUT){
    DataFields::Source source;if(!DataFields::Parser(body.c_str(),body.length()).readSource(source)){error(400,"invalid_source_or_interval");return;}
    DataFields::Source previous;if(!readSource(item,previous)){error(503,"source_unavailable_preserved");return;}
    // Inactive settings remain on Flash so a confirmed mode switch can reuse
    // them. Only the selected mode runs; no extra per-endpoint RAM is needed.
    if(!source.url[0]&&source.mode!=1)strlcpy(source.url,previous.url,sizeof(source.url));
    if(!source.keyProvided&&!source.clearKey)strlcpy(source.key,previous.key,sizeof(source.key));
    if(source.clearKey)source.key[0]=0;
    if((source.mode==2||source.key[0])&&(strlen(source.key)<16||strlen(source.key)>128)){error(400,"post_mode_requires_16_to_128_character_key");return;}
    const char* mode=source.mode==1?"remote":source.mode==2?"post":"manual";
    String config=String("{\"mode\":\"")+mode+"\",\"url\":\""+escape(source.url)+"\",\"seconds\":"+source.seconds+",\"key\":\""+escape(source.key)+"\"}";
    if(!TextStorage::replace(sourcePath(item.id),config)){error(507,"source_write_failed");return;}
    item.hasSource=true;item.remote=source.mode==1;item.report=source.mode==2;item.seconds=source.seconds;item.lastAttempt=millis();item.sourceStatus=item.remote?SourceStatus::Ready:SourceStatus::Manual;
    http->send(200,"application/json; charset=utf-8",metadata(item));return;
  }
  if(refreshRoute&&method==HTTP_POST){
    if(!item.enabled||!item.remote){error(409,!item.enabled?"endpoint_disabled":"manual_source");return;}
    if(!refresh(item)){error(502,"remote_update_failed_original_preserved");return;}
    http->sendHeader("ETag",item.tag);http->send(200,"application/json; charset=utf-8",metadata(item));return;
  }
  if(sourceRoute||refreshRoute){error(405,"method_not_allowed");return;}
  if(!content&&method==HTTP_DELETE){
    finishReaders(item.id);
    if(!saveIndex(found)){error(507,"catalog_write_failed");return;}
    String filename=path(item.id);LittleFS.remove(sourcePath(item.id));for(unsigned i=found;i+1<count;++i)items[i]=items[i+1];items[--count]=Item{};
    LittleFS.remove(filename);http->send(200,"application/json","{\"ok\":true}");return;
  }
  if(!content&&method==HTTP_PATCH){
    DataFields::Values fields;if(body.length()>512||!DataFields::Parser(body.c_str(),body.length()).read(fields)||!fields.fields){error(400,"invalid_metadata");return;}
    Item changed=item;
    if(fields.fields&1){if(!DataFields::label(fields.name)){error(400,"invalid_name");return;}for(unsigned i=0;i<count;++i)if((int)i!=found&&!strcmp(items[i].name,fields.name)){error(409,"duplicate_name");return;}strlcpy(changed.name,fields.name,sizeof(changed.name));}
    if(fields.fields&2){if(!DataFields::slug(fields.slug)){error(400,"invalid_path");return;}for(unsigned i=0;i<count;++i)if((int)i!=found&&!strcmp(items[i].slug,fields.slug)){error(409,"duplicate_path");return;}strlcpy(changed.slug,fields.slug,sizeof(changed.slug));}
    if(fields.fields&4)changed.enabled=fields.enabled;
    if(changed.enabled!=item.enabled)changed.lastAttempt=millis();
    if(!saveIndex(found,&changed)){error(507,"catalog_write_failed");return;}item=changed;
    http->send(200,"application/json; charset=utf-8",metadata(item));return;
  }error(405,"method_not_allowed");
}
class PublicHandler:public RequestHandler {
 public:
  bool canHandle(HTTPMethod,String uri)override{return uri.startsWith("/data/")||uri=="/data.json"||uri=="/api/data";}
  bool handle(WebServer&,HTTPMethod method,String uri)override{
    if(method==HTTP_OPTIONS){cors();http->send(204);return true;}
    if(method!=HTTP_GET){error(405,"method_not_allowed");return true;}
    cors();if(!ready){error(503,"catalog_unavailable_preserved");return true;}
    String slug=uri.substring(6);for(unsigned i=0;i<count;++i)if(uri.startsWith("/data/")&&slug==items[i].slug){read(items[i],true);return true;}
    error(404,"endpoint_not_found");return true;
  }
};
void begin(WebServer& server,bool (*authorizeWrite)(),bool (*authorizeRead)(),Download download,Progress progress){
  reportIndex.id=0;
  http=&server;authWrite=authorizeWrite;authRead=authorizeRead;downloadJson=download;work=progress;sourceCursor=0;lastDispatch=millis();scanAfterMs=250;ready=load();if(ready)cleanOrphans();
  server.addHandler(new ContentUpload());server.addHandler(new ReportUpload());server.addHandler(new BoundedHttp(server,"/api/datasets",2304,authWrite,manage,work));server.addHandler(new PublicHandler());
  for(const char* route:{"/editor","/viewer"})server.on(route,HTTP_GET,[]{if(!readAuth())return;http->sendHeader("Location","/#dataService");http->send(303);});
  Serial.printf("[data] %u endpoints; catalog %s; legacy file preserved\n",count,ready?"ready":"unavailable");
}
void tick(){
  const uint32_t now=millis();
  if(!ready||!downloadJson||!count||uint32_t(now-lastDispatch)<scanAfterMs)return;
  // Walk an idle catalog at most four times per second. Wake sooner for a
  // known deadline, so the scan interval does not round up remote refreshes.
  lastDispatch=now;scanAfterMs=250;
  for(unsigned n=0;n<count;++n){
    if(sourceCursor>=count)sourceCursor=0;
    Item& item=items[sourceCursor++];if(!item.enabled||!item.remote)continue;
    const uint32_t period=item.seconds*1000UL,age=now-item.lastAttempt;
    if(age>=period){refresh(item);return;}
    if(period-age<scanAfterMs)scanAfterMs=uint16_t(period-age);
  }
}
}
