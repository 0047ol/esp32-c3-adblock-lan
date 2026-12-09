// Reuse route/auth/transport fixtures, exercise the actual index and merger.
#define main full_service_regression_main
#include "native_data_service.cpp"
#undef main

static void exactIndex(){
  using namespace LanJson;
  File file=LittleFS.open(path(items[0].id));DoctorSpan spans[256];size_t count=0;
  assert(scanDoctorCatalog(file,spans,256,count,progress));
  assert(reportIndex.matches(items[0])&&reportIndex.entries==count);
  for(size_t i=0;i<count;++i)assert(spans[i].id==reportIndex.spans[i].id&&spans[i].start==reportIndex.spans[i].start&&spans[i].end==reportIndex.spans[i].end);
}
int main(){
  using namespace LanJson;
  LittleFS.files.clear();restart();
  assert(call("/api/datasets",HTTP_POST,"{\"name\":\"index\",\"slug\":\"index\"}")==201);
  String base="/api/datasets/"+idText(items[0].id),report="/data/index/report";
  String catalog="[";
  for(unsigned i=1;i<=17;++i){if(i>1)catalog+=",";catalog+=String("{\"id\":")+String(i)+",\"path\":\"C:/data\",\"doctors\":[\""+String(std::string(1000,'x'))+"\"]}";}
  catalog+="]";
  assert(call((base+"/content").c_str(),HTTP_PUT,catalog,items[0].tag)==200);
  assert(call((base+"/source").c_str(),HTTP_PUT,"{\"mode\":\"post\",\"url\":\"\",\"seconds\":60,\"key\":\"fixture-report-key\"}",items[0].tag)==200);
  auto saved=LittleFS.files;
  String update="{\"id\":3,\"path\":\"D:/changed\",\"doctors\":[\"short\"]}";
  size_t before=LittleFS.readBytes,checks=LittleFS.infoCalls;
  assert(call(report.c_str(),HTTP_POST,update,"",true,"fixture-report-key")==204);
  size_t cold=LittleFS.readBytes-before,spaceChecks=LittleFS.infoCalls-checks;auto expected=LittleFS.files;exactIndex();
  // Opening the stage and validating the post-commit reserve each query space once.
  assert(spaceChecks==2+(items[0].bytes+511)/512);
  LittleFS.files=saved;restart();assert(reportIndex.id==0);
  String unchanged="{\"id\":1,\"path\":\"C:/data\",\"doctors\":[\""+String(std::string(1000,'x'))+"\"]}";
  assert(call(report.c_str(),HTTP_POST,unchanged,"",true,"fixture-report-key")==204);exactIndex();
  before=LittleFS.readBytes;
  assert(call(report.c_str(),HTTP_POST,update,"",true,"fixture-report-key")==204);
  size_t hot=LittleFS.readBytes-before;
  assert(LittleFS.files==expected&&cold>=hot+catalog.length());exactIndex();
  // Shorten, append, then lengthen: downstream offsets must remain exact.
  for(const char* row:{"{\"id\":18,\"path\":\"E:/\",\"doctors\":[]}","{\"id\":1,\"path\":\"E:/\",\"doctors\":[\"a longer replacement value\"]}"}){
    assert(call(report.c_str(),HTTP_POST,row,"",true,"fixture-report-key")==204);exactIndex();
  }
  auto preserved=LittleFS.files;String tag=items[0].tag;
  LittleFS.failRename=true;
  assert(call(report.c_str(),HTTP_POST,"{\"id\":2,\"path\":\"F:/\",\"doctors\":[]}","",true,"fixture-report-key")==507);
  LittleFS.failRename=false;
  assert(LittleFS.files==preserved&&String(items[0].tag)==tag);exactIndex();
  assert(call(report.c_str(),HTTP_POST,"{\"id\":2,\"path\":\"F:/\",\"doctors\":[]}","",true,"fixture-report-key")==204);exactIndex();
  // Manual replacement invalidates the remembered ETag before the next POST.
  assert(call((base+"/source").c_str(),HTTP_PUT,"{\"mode\":\"manual\",\"url\":\"\",\"seconds\":60}",items[0].tag)==200);
  assert(call((base+"/content").c_str(),HTTP_PUT,"[{\"id\":99,\"path\":\"G:/\",\"doctors\":[]}]",items[0].tag)==200);
  assert(call((base+"/source").c_str(),HTTP_PUT,"{\"mode\":\"post\",\"url\":\"\",\"seconds\":60}",items[0].tag)==200);
  assert(call(report.c_str(),HTTP_POST,update,"",true,"fixture-report-key")==204);exactIndex();
  assert(reportIndex.entries==2&&reportIndex.spans[0].id==99&&reportIndex.spans[1].id==3);
  // Switching endpoints must never reuse another endpoint's offsets.
  uint32_t first=items[0].id;
  assert(call("/api/datasets",HTTP_POST,"{\"name\":\"other\",\"slug\":\"other\"}")==201);
  String other="/api/datasets/"+idText(items[1].id);
  assert(call((other+"/content").c_str(),HTTP_PUT,"[]",items[1].tag)==200);
  assert(call((other+"/source").c_str(),HTTP_PUT,"{\"mode\":\"post\",\"url\":\"\",\"seconds\":60,\"key\":\"fixture-report-key\"}",items[1].tag)==200);
  assert(call("/data/other/report",HTTP_POST,update,"",true,"fixture-report-key")==204&&reportIndex.id==items[1].id);
  assert(call(report.c_str(),HTTP_POST,"{\"id\":10,\"path\":\"F:/\",\"doctors\":[]}","",true,"fixture-report-key")==204&&reportIndex.id==first);exactIndex();
  // Exact 2 KiB threshold: the next byte uses the streaming staging path.
  for(unsigned size:{2047u,2048u,2049u}){
    String prefix="{\"id\":3,\"path\":\"D:/changed\",\"doctors\":[\""+String(std::string(1000,'x'))+"\",\"";
    String body=prefix+String(std::string(size-prefix.length()-3,'y'))+"\"]}";
    assert(body.length()==size);
    size_t staged=LittleFS.reportWriteBytes;
    assert(call(report.c_str(),HTTP_POST,body,"",true,"fixture-report-key")==204);exactIndex();
    assert(LittleFS.reportWriteBytes-staged==(size<=2048?0:size));
    size_t writes=LittleFS.writeBytes;staged=LittleFS.reportWriteBytes;
    assert(call(report.c_str(),HTTP_POST,body,"",true,"fixture-report-key")==204);
    assert(LittleFS.writeBytes-writes==(size<=2048?0:size));
    assert(LittleFS.reportWriteBytes-staged==(size<=2048?0:size));
    if(size<=2048){
      size_t capacity=LittleFS.capacity;LittleFS.capacity=LittleFS.usedBytes();
      assert(call(report.c_str(),HTTP_POST,body,"",true,"fixture-report-key")==204&&LittleFS.writeBytes==writes);
      LittleFS.capacity=capacity;
    }
  }
  printf("PASS report index: cold reads=%zu, warm reads=%zu, avoided=%zu bytes; exact output/offsets, failure retention, restart, ETag invalidation, endpoint isolation\n",cold,hot,cold-hot);
  printf("PASS packed merge writes: %zu live space checks for %lu output bytes; exact ceiling(bytes/512)+1 checks\n",spaceChecks,(unsigned long)expected[path(items[0].id).value].size());
  puts("PASS bounded report buffer: exact 2047/2048/2049 boundary; unchanged small reports write zero Flash bytes, including full-filesystem case; large reports still stream");
}
