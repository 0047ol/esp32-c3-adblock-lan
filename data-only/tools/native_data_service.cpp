#include <cassert>
#include <iostream>
#include "../src/data_service.cpp"
static WebServer web;
static String remoteBody="{\"counter\":9007199254740993}",remoteUrl;
static unsigned downloads=0,progressCalls=0;static bool downloadOk=true;
static void progress(){++progressCalls;}
static bool download(const String& url,LanJson::JsonStage& stage,String& error){
  ++downloads;remoteUrl=url;if(!downloadOk){error="test failure";return false;}
  if(!stage.open(remoteBody.length()))return false;
  for(size_t offset=0;offset<remoteBody.length();){size_t n=std::min(size_t(512),remoteBody.length()-offset);if(stage.write((const uint8_t*)remoteBody.c_str()+offset,n)!=n)return false;offset+=n;}
  return true;
}
static bool auth(){if(!web.authenticated){web.send(401);return false;}if(!web.csrf){web.send(403);return false;}return true;}
static bool authRead(){return auth();}
static void restart(){web.handlers.clear();LanJson::begin(web,auth,authRead,download,progress);}
static int call(const char* uri,HTTPMethod verb=HTTP_GET,const String& body="",const String& etag="",bool useRaw=true,const String& apiKey=""){
  web.route=uri;web.verb=verb;web.status=0;web.response="";web.output.clear();web.headers.clear();web.stopped=false;
  web.incoming=body.value;web.readPosition=0;web.readSizes.clear();web.maxChunk=0;web.chunks=0;
  if(etag.length())web.headers["If-Match"]=etag.value;
  if(apiKey.length())web.headers["X-API-Key"]=apiKey.value;
  if(verb!=HTTP_GET&&verb!=HTTP_OPTIONS&&useRaw){
    if(verb!=HTTP_DELETE)web.headers["Content-Length"]=std::to_string(body.length());
    web.headers["Content-Type"]="application/json";
  }
  for(auto& handler:web.handlers)if(handler->canHandle(verb,uri)){
    if(verb!=HTTP_GET&&verb!=HTTP_OPTIONS&&useRaw){
      HTTPRaw raw;raw.status=RAW_START;handler->raw(web,uri,raw);
      if(web.stopped){assert(raw.totalSize==size_t(-1));return web.status;}
      assert(raw.totalSize==body.length()&&web.readPosition==body.length());
      size_t remaining=body.length();for(size_t requested:web.readSizes){assert(requested<=remaining);remaining-=requested;}
      assert(remaining==0);
      raw.status=RAW_END;handler->raw(web,uri,raw);
    }
    handler->handle(web,verb,uri);return web.status;
  }return 404;
}
int main(){
  using namespace LanJson;
  LittleFS.files["/blocklist.bin"]="UNCHANGED HASHES";LittleFS.files["/data.json"]="{\"legacy\":1}";
  restart();assert(ready&&count==0);assert(call("/data.json")==404&&call("/api/data")==404);
  assert(call("/api/datasets")==200&&web.response.indexOf("\"items\":[]")>=0);
  assert(web.response.indexOf(String("\"limit\":")+String(LIMIT))>=0&&web.response.indexOf(String("\"maxBytes\":")+String(MAX_BYTES))>=0);
  web.authenticated=false;assert(call("/api/datasets")==401);assert(call("/api/datasets",HTTP_POST,"{}")==401);web.authenticated=true;
  web.csrf=false;assert(call("/api/datasets",HTTP_POST,"{}")==403);web.csrf=true;
  assert(call("/api/datasets",HTTP_POST,"{\"name\":\"config\",\"slug\":\"config\"}")==201);
  // Missing source files are the normal manual default, not a per-poll lookup.
  const size_t probes=LittleFS.sourceProbes;
  for(unsigned i=0;i<100;++i)assert(call("/api/datasets")==200);
  assert(LittleFS.sourceProbes==probes);
  String id=idText(items[0].id),base="/api/datasets/"+id,filename=path(items[0].id),version=items[0].tag;
  String many="[";for(uint32_t i=1;i<=256;++i){if(i>1)many+=",";many+=String("{\"id\":")+String(i)+",\"path\":\"E:/\",\"doctors\":[]}";}many+="]";LittleFS.files["/catalog-check.tmp"]=many.value;File catalogCheck=LittleFS.open("/catalog-check.tmp","r");DoctorSpan catalogSpans[256];size_t catalogCount=0;assert(scanDoctorCatalog(catalogCheck,catalogSpans,256,catalogCount,work)&&catalogCount==256);catalogCheck.close();LittleFS.remove("/catalog-check.tmp");
  String reportBase="/data/config/report",reportKey="test-report-secret-123";
  assert(call((base+"/content").c_str(),HTTP_PUT,"[{\"id\":1,\"path\":\"E:\\\\\",\"doctors\":[\"A\"]},{\"id\":2,\"path\":\"F:\\\\\",\"doctors\":[\"B\"]}]",version)==200);version=items[0].tag;
  assert(call((base+"/source").c_str(),HTTP_PUT,"{\"mode\":\"post\",\"url\":\"\",\"seconds\":86400,\"key\":\"test-report-secret-123\"}",version)==200);
  assert(items[0].report&&!items[0].remote&&web.response.indexOf(reportKey)<0&&web.response.indexOf("\"keyConfigured\":true")>=0);
  version=items[0].tag;auto reportSaved=LittleFS.files;
  const String replacement="{\"id\":1,\"path\":\"E:\\\\\",\"doctors\":[\"A2\",\"A3\"]}";
  assert(call(reportBase.c_str(),HTTP_POST,replacement)==401&&LittleFS.files[filename.value]==reportSaved[filename.value]);
  assert(call(reportBase.c_str(),HTTP_POST,replacement,"",true,"bad-key")==401&&LittleFS.files[filename.value]==reportSaved[filename.value]);
  assert(call(reportBase.c_str(),HTTP_POST,"{bad", "",true,reportKey)==400&&LittleFS.files[filename.value]==reportSaved[filename.value]);
  for(const char* bad:{R"({"id":0,"path":"E:\\","doctors":[]})",R"({"id":4294967296,"path":"E:\\","doctors":[]})",R"({"id":4,"path":"relative","doctors":[]})",R"({"id":4,"path":"E:\\","doctors":"doctor"})",R"({"id":4,"id":5,"path":"E:\\","doctors":[]})"})assert(call(reportBase.c_str(),HTTP_POST,String(bad),"",true,reportKey)==400&&LittleFS.files[filename.value]==reportSaved[filename.value]);
  // ESP32 stdio can hide unflushed file size; a complete POST must still finish.
  LittleFS.bufferedSize=true;
  int reportResult=call(reportBase.c_str(),HTTP_POST,replacement,"",true,reportKey);if(reportResult!=204)std::cerr<<"report update status="<<reportResult<<" response="<<web.response.value<<"\n";
  LittleFS.bufferedSize=false;
  assert(reportResult==204&&String(items[0].tag)!=version);
  String merged=LittleFS.files[filename.value];assert(merged.indexOf("\"id\":2")>=0&&merged.indexOf("A2")>=0&&merged.indexOf("A3")>=0);
  version=items[0].tag;auto mergedFiles=LittleFS.files;
  String equivalent=" { \"doctors\" : [ \"A2\", \"A3\" ], \"path\" : \"E:\\\\\", \"id\" : 1 } ";
  assert(call(reportBase.c_str(),HTTP_POST,equivalent,"",true,reportKey)==204&&LittleFS.files==mergedFiles&&String(items[0].tag)==version);
  assert(call(reportBase.c_str(),HTTP_POST,"{\"id\":3,\"path\":\"D:\\\\\",\"doctors\":[]}","",true,reportKey)==204);
  assert(LittleFS.files[filename.value].find("\"id\":3")!=std::string::npos&&LittleFS.files[filename.value].find("\"id\":2")!=std::string::npos);
  assert(call(reportBase.c_str(),HTTP_POST,R"({"id":3000000000,"path":"G:\\","doctors":[]})","",true,reportKey)==204);
  assert(LittleFS.files[filename.value].find("3000000000")!=std::string::npos);
  assert(call(reportBase.c_str(),HTTP_POST,R"({"id":4294967295,"path":"H:/","doctors":[]})","",true,reportKey)==204);
  assert(LittleFS.files[filename.value].find("4294967295")!=std::string::npos);
  auto beforeLimitFiles=LittleFS.files;Item beforeLimitItem=items[0];
  LittleFS.files[filename.value]=many.value;
  assert(call(reportBase.c_str(),HTTP_POST,R"({"id":256,"path":"H:/","doctors":["changed"]})","",true,reportKey)==204);
  auto fullCatalogFiles=LittleFS.files;
  assert(call(reportBase.c_str(),HTTP_POST,R"({"id":257,"path":"H:/","doctors":[]})","",true,reportKey)==409&&LittleFS.files==fullCatalogFiles);
  LittleFS.files=beforeLimitFiles;items[0]=beforeLimitItem;
  // Expanded body size also applies to streamed reports and their merged output.
  String bigReport=R"({"id":1,"path":"C:/","doctors":[)";
  for(unsigned n=0;n<250;++n){if(n)bigReport+=",";bigReport+=String("\"")+std::string(1000,'r')+"\"";}
  bigReport+="]}";
  assert(bigReport.length()>100*1024&&bigReport.length()<MAX_BYTES);
  assert(call(reportBase.c_str(),HTTP_POST,bigReport,"",true,reportKey)==204);
  auto bigReportFiles=LittleFS.files;String bigReportTag=items[0].tag;
  bigReport.value.replace(bigReport.value.find("\"id\":1,"),7,"\"id\":6,");
  assert(call(reportBase.c_str(),HTTP_POST,bigReport,"",true,reportKey)==413);
  assert(LittleFS.files==bigReportFiles&&String(items[0].tag)==bigReportTag);
  LittleFS.files=beforeLimitFiles;items[0]=beforeLimitItem;
  const String failingReport=R"({"id":4,"path":"C:\\","doctors":["医生"]})";auto beforeFailedReport=LittleFS.files;LittleFS.failRename=true;
  assert(call(reportBase.c_str(),HTTP_POST,failingReport,"",true,reportKey)==507&&LittleFS.files==beforeFailedReport);LittleFS.failRename=false;
  String catalogBeforeCorrupt=LittleFS.files[filename.value];LittleFS.files[filename.value]="not an array";auto corruptSnapshot=LittleFS.files;
  assert(call(reportBase.c_str(),HTTP_POST,failingReport,"",true,reportKey)==409&&LittleFS.files==corruptSnapshot);LittleFS.files[filename.value]=catalogBeforeCorrupt.value;
  assert(call((base+"/content").c_str(),HTTP_PUT,"[]",version)==412);
  restart();assert(ready&&items[0].report&&!items[0].remote&&call("/api/datasets")==200&&web.response.indexOf(reportKey)<0);
  version=items[0].tag;assert(call((base+"/source").c_str(),HTTP_PUT,"{\"url\":\"https://good.test/a\",\"seconds\":1}",version)==200);
  assert(items[0].remote&&!items[0].report&&call(reportBase.c_str(),HTTP_POST,replacement,"",true,reportKey)==404);
  version=items[0].tag;assert(call((base+"/source").c_str(),HTTP_PUT,"{\"mode\":\"post\",\"url\":\"\",\"seconds\":86400}",version)==200);
  assert(items[0].report&&!items[0].remote&&web.response.indexOf(reportKey)<0);
  DataFields::Source kept;assert(readSource(items[0],kept)&&String(kept.key)==reportKey&&String(kept.url)=="https://good.test/a");
  assert(call((base+"/source").c_str(),HTTP_PUT,"{\"mode\":\"post\",\"url\":\"\",\"seconds\":86400,\"clearKey\":true}",version)==400);
  version=items[0].tag;assert(call((base+"/source").c_str(),HTTP_PUT,"{\"mode\":\"manual\",\"url\":\"\",\"seconds\":86400}",version)==200);version=items[0].tag;
  restart();assert(!items[0].report&&!items[0].remote&&readSource(items[0],kept)&&String(kept.key)==reportKey&&String(kept.url)=="https://good.test/a");
  // Identical metadata is a no-op even when a new Flash commit would fail.
  LittleFS.failRename=true;assert(call(base.c_str(),HTTP_PATCH,"{\"enabled\":true}",version)==200);LittleFS.failRename=false;
  web.authenticated=false;assert(call("/data/config")==200&&web.response==LittleFS.files[filename.value]);assert(call((base+"/content").c_str())==401);web.authenticated=true;
  assert(call((base+"/content").c_str(),HTTP_PUT,"{}") ==428);
  assert(call((base+"/content").c_str(),HTTP_PUT,"{}","\"wrong\"")==412);
  for(const char* invalid:{"null","123","{bad"})assert(call((base+"/content").c_str(),HTTP_PUT,invalid,version)==400);
  assert(call((base+"/content").c_str(),HTTP_PUT,"{\"sensor\":1}",version)==200);version=items[0].tag;
  auto saved=LittleFS.files;
  // Interrupted HTTP transfer and RAW_ABORTED both discard only their own temp file.
  web.route=base+"/content";web.verb=HTTP_PUT;web.headers["If-Match"]=version.value;
  web.headers["Content-Length"]="2048";web.headers["Content-Type"]="application/json";
  web.incoming=std::string(1300,'a');web.readPosition=0;web.stopped=false;web.status=0;
  HTTPRaw interrupted;interrupted.status=RAW_START;
  web.handlers[0]->raw(web,web.route,interrupted);
  assert(web.stopped&&web.status==400&&LittleFS.files==saved);
  web.incoming="{}";web.readPosition=0;web.stopped=false;web.headers["Content-Length"]="2";
  interrupted.totalSize=0;web.handlers[0]->raw(web,web.route,interrupted);
  assert(LittleFS.exists(filename+".tmp"));interrupted.status=RAW_ABORTED;
  web.handlers[0]->raw(web,web.route,interrupted);assert(LittleFS.files==saved);
  LittleFS.failRename=true;assert(call((base+"/content").c_str(),HTTP_PUT,"{\"sensor\":2}",version)==507);assert(LittleFS.files==saved);
  assert(call(base.c_str(),HTTP_PATCH,"{\"name\":\"changed\"}",version)==507);LittleFS.failRename=false;assert(LittleFS.files==saved);
  LittleFS.shortWrite=true;assert(call((base+"/content").c_str(),HTTP_PUT,"{}",version)==507);LittleFS.shortWrite=false;assert(LittleFS.files==saved);
  size_t capacity=LittleFS.capacity;LittleFS.capacity=LittleFS.usedBytes()+100;assert(call((base+"/content").c_str(),HTTP_PUT,"{}",version)==507);LittleFS.capacity=capacity;
  String large=String("{\"x\":\"")+std::string(MAX_BYTES-8,'a')+"\"}";
  unsigned beforeProgress=progressCalls;
  assert(large.length()==MAX_BYTES&&call((base+"/content").c_str(),HTTP_PUT,large,version)==200);version=items[0].tag;
  assert(progressCalls-beforeProgress>=MAX_BYTES/256+MAX_BYTES/1024);
  assert(web.readSizes.size()==MAX_BYTES/1024);
  restart();assert(ready&&items[0].bytes==MAX_BYTES&&call("/data/config")==200&&web.response==large);
  auto atCapacity=LittleFS.files;assert(call((base+"/content").c_str(),HTTP_PUT,large+" ",version)==413&&LittleFS.files==atCapacity);
  assert(web.contentLength==CONTENT_LENGTH_NOT_SET);
  assert(call((base+"/content").c_str(),HTTP_PUT,"{\"sensor\":1}",version)==200);version=items[0].tag;
  String sourceRoute=base+"/source",refreshRoute=base+"/refresh";
  saved=LittleFS.files;
  for(const char* invalid:{"{}","{\"url\":\"ftp://bad\",\"seconds\":1}","{\"url\":\"https://good.test\",\"seconds\":0}","{\"url\":\"https://good.test\",\"seconds\":1.5}","{\"url\":\"https://good.test\",\"seconds\":2592001}"})assert(call(sourceRoute.c_str(),HTTP_PUT,invalid,version)==400);
  assert(LittleFS.files==saved);
  LittleFS.failRename=true;assert(call(sourceRoute.c_str(),HTTP_PUT,"{\"url\":\"https://good.test/a\",\"seconds\":1}",version)==507);LittleFS.failRename=false;assert(LittleFS.files==saved&&!items[0].remote);
  assert(call(sourceRoute.c_str(),HTTP_PUT,"{\"url\":\"https://good.test/a\",\"seconds\":1}",version)==200);
  assert(items[0].remote&&downloads==0&&call((base+"/content").c_str(),HTTP_PUT,"{}",version)==409);
  assert(call(refreshRoute.c_str(),HTTP_POST,"",version)==200&&downloads==1&&remoteUrl=="https://good.test/a");version=items[0].tag;
  assert(LittleFS.files[filename.value]==remoteBody.value);
  remoteBody=large;assert(call(refreshRoute.c_str(),HTTP_POST,"",version)==200&&items[0].bytes==MAX_BYTES);version=items[0].tag;
  auto remoteSaved=LittleFS.files;LittleFS.failRename=true;
  assert(call(refreshRoute.c_str(),HTTP_POST,"",version)==200&&LittleFS.files==remoteSaved);LittleFS.failRename=false;
  for(const String& invalid:{String("null"),String("{bad"),String(std::string(MAX_BYTES+1,' '))}){remoteBody=invalid;assert(call(refreshRoute.c_str(),HTTP_POST,"",version)==502&&LittleFS.files==remoteSaved);}
  downloadOk=false;assert(call(refreshRoute.c_str(),HTTP_POST,"",version)==502&&LittleFS.files==remoteSaved);downloadOk=true;
  remoteBody="{\"changed\":true}";LittleFS.failRename=true;assert(call(refreshRoute.c_str(),HTTP_POST,"",version)==502&&LittleFS.files==remoteSaved);LittleFS.failRename=false;
  unsigned calls=downloads;HostClock::now=999;tick();assert(downloads==calls);HostClock::now=1000;tick();assert(downloads==calls+1);version=items[0].tag;
  assert(call(base.c_str(),HTTP_PATCH,"{\"enabled\":false}",version)==200);HostClock::now+=2000;calls=downloads;tick();assert(downloads==calls);
  assert(call(refreshRoute.c_str(),HTTP_POST,"",version)==409);
  assert(call(base.c_str(),HTTP_PATCH,"{\"enabled\":true}",version)==200);tick();assert(downloads==calls);HostClock::now+=1000;tick();assert(downloads==calls+1);
  HostClock::now=0xfffffe00;assert(call(sourceRoute.c_str(),HTTP_PUT,"{\"url\":\"https://good.test/a\",\"seconds\":1}",version)==200);HostClock::now=600;tick();assert(downloads==calls+2);
  restart();assert(ready&&items[0].remote&&items[0].seconds==1);calls=downloads;tick();assert(downloads==calls);HostClock::now+=1000;tick();assert(downloads==calls+1);version=items[0].tag;
  assert(call(sourceRoute.c_str(),HTTP_PUT,"{\"url\":\"\",\"seconds\":1}",version)==200&&!items[0].remote);
  restart();assert(ready&&!items[0].remote&&items[0].seconds==1);
  // No remote sources: thousands of loop ticks must not walk every item.
  unsigned scans=0;for(unsigned ms=0;ms<1000;++ms){++HostClock::now;const auto before=lastDispatch;tick();if(before!=lastDispatch)++scans;}
  assert(scans==4&&downloads==calls+1);
  assert(call((base+"/content").c_str(),HTTP_PUT,"{\"sensor\":1}",version)==200);version=items[0].tag;
  std::cout<<"PASS actual remote service: source validation, save-before-fetch, readonly, raw integers, same-content, failure retention, scheduling, pause/resume, rollover and restart\n";
  saved=LittleFS.files;LittleFS.failRename=true;
  assert(call(base.c_str(),HTTP_PATCH,"{\"name\":\"renamed\",\"slug\":\"other\"}",version)==507);
  LittleFS.failRename=false;assert(LittleFS.files==saved&&!strcmp(items[0].slug,"config")&&!strcmp(items[0].name,"config"));
  assert(call(base.c_str(),HTTP_PATCH,"{\"name\":\"renamed\",\"slug\":\"other\"}",version)==200);
  assert(call("/data/config")==404);assert(call("/data/other")==200&&web.response=="{\"sensor\":1}");assert(LittleFS.files[filename.value]=="{\"sensor\":1}");
  assert(call(base.c_str(),HTTP_PATCH,"{\"name\":\"bad\",\"slug\":\"../bad\"}",version)==400);assert(!strcmp(items[0].name,"renamed"));
  assert(call(base.c_str(),HTTP_PATCH,"{\"enabled\":false}",version)==200);assert(call("/data/other")==404);assert(call((base+"/content").c_str())==200);
  restart();assert(count==1&&!items[0].enabled&&!strcmp(items[0].name,"renamed")&&!strcmp(items[0].slug,"other"));version=items[0].tag;
  assert(call(base.c_str(),HTTP_PATCH,"{\"enabled\":true}",version)==200);
  assert(call("/data/config")==404&&call("/data/other")==200);
  assert(call(base.c_str(),HTTP_PATCH,"{\"slug\":\"config\"}",version)==200);
  LittleFS.files["/ds-deadbeef.json"]="{}";LittleFS.files["/ds-deadbeef.json.tmp"]="partial";LittleFS.files["/ds-deadbeef.src"]="partial";LittleFS.files[filename.value+".tmp"]="partial";
  restart();assert(!LittleFS.exists("/ds-deadbeef.json")&&!LittleFS.exists("/ds-deadbeef.src")&&!LittleFS.exists(filename+".tmp"));assert(call("/data/config")==200);
  version=items[0].tag;LittleFS.failRename=true;assert(call(base.c_str(),HTTP_DELETE,"",version)==507&&count==1);LittleFS.failRename=false;
  String oldSource=sourcePath(items[0].id);
  assert(call(base.c_str(),HTTP_DELETE,"",version)==200);restart();assert(count==0&&!LittleFS.exists(filename)&&!LittleFS.exists(oldSource));
  LittleFS.failRename=true;auto before=LittleFS.files;assert(call("/api/datasets",HTTP_POST,"{\"name\":\"x\",\"slug\":\"x\"}")==507);LittleFS.failRename=false;assert(LittleFS.files==before);
  LittleFS.failRenameTarget="/datasets.cfg";assert(call("/api/datasets",HTTP_POST,"{\"name\":\"x\",\"slug\":\"x\"}")==507);LittleFS.failRenameTarget="";assert(LittleFS.files==before);
  for(unsigned i=0;i<LIMIT;++i){String n="n"+String(i);assert(call("/api/datasets",HTTP_POST,"{\"name\":\""+n+"\",\"slug\":\""+n+"\"}")==201);}
  assert(call("/api/datasets",HTTP_POST,"{\"name\":\"ninth\",\"slug\":\"ninth\"}")==409);
  String first="/api/datasets/"+idText(items[0].id);version=items[0].tag;
  saved=LittleFS.files;assert(call(first.c_str(),HTTP_PATCH,"{\"name\":\"not-committed\",\"slug\":\"n1\"}",version)==409);assert(LittleFS.files==saved&&!strcmp(items[0].name,"n0"));
  assert(call(first.c_str(),HTTP_PATCH,"{\"name\":\"changed-at-limit\",\"slug\":\"new-at-limit\"}",version)==200);
  assert(call("/data/n0")==404&&call("/data/new-at-limit")==200);
  assert(call(first.c_str(),HTTP_PATCH,"{\"name\":\"n0\",\"slug\":\"n0\"}",version)==200);
  assert(call((first+"/content").c_str(),HTTP_PUT,large,items[0].tag)==200);
  // Partial TCP writes must retry the same bytes; disconnects stop promptly.
  web.maxClientWrite=37;unsigned readsProgress=progressCalls;
  assert(call("/data/n0")==200&&web.response==large&&!web.stopped);
  assert(progressCalls>readsProgress&&web.maxChunk<=1024);
  web.maxClientWrite=0;assert(call("/data/n0")==200&&web.stopped&&web.response.length()==0);
  web.maxClientWrite=size_t(-1);
  // Typical documents fit the partition budget; maximum-size ones may not.
  String small=String("{\"x\":\"")+std::string(4096-8,'s')+"\"}";
  for(unsigned i=0;i<count;++i){String route="/api/datasets/"+idText(items[i].id)+"/content";assert(call(route.c_str(),HTTP_PUT,small,items[i].tag)==200);}
  restart();assert(ready&&count==LIMIT);
  for(unsigned i=0;i<count;++i){String route="/data/"+String(items[i].slug);assert(items[i].bytes==4096&&call(route.c_str())==200&&web.response==small);}
  assert(call("/api/datasets")==200&&web.contentLength==CONTENT_LENGTH_UNKNOWN&&web.maxChunk<=512);
  // Long source URLs must not require a whole 40-80 KiB catalog allocation.
  String sourceConfig=String("{\"url\":\"https://example.test/")+std::string(1000,'u')+"\",\"seconds\":86400}";
  for(unsigned i=0;i<count;++i){String route="/api/datasets/"+idText(items[i].id)+"/source";assert(call(route.c_str(),HTTP_PUT,sourceConfig,items[i].tag)==200);}
  web.maxChunk=0;assert(call("/api/datasets")==200&&web.response.length()>38000&&web.maxChunk<=512);
  assert(web.response.endsWith("]}"));
  for(unsigned i=0;i<count;++i)assert(web.response.indexOf(idText(items[i].id))>=0);
  auto catalogFiles=LittleFS.files;LittleFS.files[sourcePath(items[0].id).value]="broken source";
  assert(call("/api/datasets")==503);LittleFS.files=catalogFiles;
  for(unsigned i=0;i<count;++i){String route="/api/datasets/"+idText(items[i].id)+"/source";assert(call(route.c_str(),HTTP_PUT,"{\"url\":\"\",\"seconds\":86400}",items[i].tag)==200);}
  saved=LittleFS.files;capacity=LittleFS.capacity;LittleFS.capacity=LittleFS.usedBytes()+MAX_BYTES+8192-1;
  String replaceLarge=large;replaceLarge.value[6]='b';
  assert(call((first+"/content").c_str(),HTTP_PUT,replaceLarge,items[0].tag)==507&&LittleFS.files==saved);LittleFS.capacity=capacity;
  auto validFiles=LittleFS.files;LittleFS.files[path(items[0].id).value]="broken";restart();assert(ready&&!items[0].enabled);assert(call("/data/n0")==404);
  LittleFS.files=validFiles;LittleFS.files["/datasets.cfg"]="corrupt catalog";before=LittleFS.files;restart();assert(!ready);assert(call("/api/datasets")==503);assert(LittleFS.files==before);
  LittleFS.files=validFiles;LittleFS.files["/datasets.cfg"]=std::string("datasets1\n12345678\t1\tvalid\tvalid\0hidden\n",39);before=LittleFS.files;restart();assert(!ready&&LittleFS.files==before);
  LittleFS.files=validFiles;LittleFS.files[sourcePath(items[0].id).value]="broken source";before=LittleFS.files;restart();assert(!ready&&LittleFS.files==before);
  LittleFS.files=validFiles;restart();
  // Load the unchanged legacy 16-slot format and extend it past the old limit.
  for(unsigned i=16;i<count;++i){LittleFS.remove(path(items[i].id));LittleFS.remove(sourcePath(items[i].id));}
  count=16;assert(saveIndex());auto legacyFiles=LittleFS.files;
  restart();assert(ready&&count==16&&LittleFS.files==legacyFiles);
  for(unsigned i=count;i<LIMIT;++i){String name="extra"+String(i);assert(call("/api/datasets",HTTP_POST,"{\"name\":\""+name+"\",\"slug\":\""+name+"\"}")==201);}
  assert(call("/api/datasets",HTTP_POST,"{\"name\":\"excess\",\"slug\":\"excess\"}")==409);
  String legacyBase="/api/datasets/"+idText(items[15].id);
  assert(call((legacyBase+"/source").c_str(),HTTP_PUT,"{\"url\":\"\",\"seconds\":86400}",items[15].tag)==200);
  assert(call((legacyBase+"/content").c_str(),HTTP_PUT,large,items[15].tag)==200);
  assert(call("/data/n15")==200&&web.response==large);
  restart();assert(ready&&count==STORED_LIMIT&&items[15].bytes==MAX_BYTES);
  assert(call(legacyBase.c_str(),HTTP_PATCH,"{\"enabled\":false}",items[15].tag)==200);
  assert(call(legacyBase.c_str(),HTTP_DELETE,"",items[15].tag)==200&&count==LIMIT-1);
  restart();assert(ready&&count==LIMIT-1);
  assert(call("/api/datasets",HTTP_POST,"{\"name\":\"replacement\",\"slug\":\"replacement\"}")==201);
  std::cout<<"PASS expanded capacity: "<<MAX_BYTES<<" byte local/remote documents, "<<LIMIT<<" x 4 KiB documents, streamed long-URL catalog, limit rejection and 16-slot upgrade\n";
  LittleFS.files=validFiles;restart();
  BoundedHttp bounded(web,"/bounded",8,auth,[](const String&) {web.send(200);});
  HTTPRaw raw;web.verb=HTTP_POST;web.headers["Content-Length"]="999999";web.status=0;raw.status=RAW_START;bounded.raw(web,"/bounded",raw);assert(web.status==413);
  web.headers["Content-Length"]="2";web.headers["Content-Type"]="application/json-bad";web.status=0;bounded.raw(web,"/bounded",raw);assert(web.status==415);
  web.headers["Content-Type"]="application/json";web.incoming="{";web.readPosition=0;web.readSizes.clear();web.stopped=false;web.status=0;raw.totalSize=0;bounded.raw(web,"/bounded",raw);assert(web.status==400&&web.stopped&&web.readSizes.size()==1);
  assert(LittleFS.files["/blocklist.bin"]=="UNCHANGED HASHES"&&LittleFS.files["/data.json"]=="{\"legacy\":1}");
  std::cout<<"PASS actual data_service: auth/public boundary, CRUD, restart, atomic failure, disk-full, catalog corruption, orphan cleanup, limits, bounded HTTP; BIN and legacy data preserved\n";
}
