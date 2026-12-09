#pragma once
#include "lan_json.h"
#include "json_syntax.h"
#include <LittleFS.h>
#include <MD5Builder.h>
#include "filesystem_space.h"

namespace LanJson {
struct JsonMeta {uint32_t bytes=0;char tag[35]={};};
// Validate/hash in 256-byte reads, without a whole document in RAM.
inline bool inspectJson(const String& filename,JsonMeta& meta,Progress progress=nullptr){
  File file=LittleFS.open(filename,"r");if(!file||!file.size()||file.size()>MAX_BYTES)return false;
  size_t bytes=file.size();MD5Builder digest;digest.begin();
  struct Reader {
    File& file;MD5Builder& digest;Progress progress;
    size_t read(uint8_t* data,size_t size){size_t n=file.read(data,size);if(n)digest.add(data,n);if(progress)progress();return n;}
  } reader{file,digest,progress};
  if(!JsonSyntax::validStream(reader,bytes))return false;
  digest.calculate();strlcpy(meta.tag,("\""+digest.toString()+"\"").c_str(),sizeof(meta.tag));meta.bytes=bytes;return true;
}

// One temporary file; replace the old document only after validation succeeds.
class JsonStage {
  String target,temp;File file;size_t count=0,expected=0;bool opened=false,failed=false;
  Progress progress;
 public:
  explicit JsonStage(const String& filename,Progress idle=nullptr):target(filename),temp(filename+".tmp"),progress(idle){}
  ~JsonStage(){abort();}
  JsonStage(const JsonStage&)=delete;JsonStage& operator=(const JsonStage&)=delete;
  size_t size()const{return count;}
  bool good()const{return opened&&!failed;}
  bool open(size_t length=0){
    if(opened||length>MAX_BYTES||!target.startsWith("/ds-")||!target.endsWith(".json"))return false;
    if(!FilesystemSpace::available(length))return false;
    file=LittleFS.open(temp,"w");opened=bool(file);expected=length;count=0;failed=!opened;return opened;
  }
  size_t write(const uint8_t* data,size_t n){
    if(!good()||count>MAX_BYTES||n>MAX_BYTES-count||(expected&&(count>expected||n>expected-count))){failed=true;return 0;}
    if(!FilesystemSpace::available(n)){failed=true;return 0;}
    size_t written=file.write(data,n);count+=written;if(written!=n)failed=true;
    if(progress)progress();return written;
  }
  bool seal(JsonMeta& meta){
    if(!good()||!count||(expected&&count!=expected))return false;
    file.flush();file.close();return inspectJson(temp,meta,progress)&&meta.bytes==count;
  }
  bool commit(const JsonMeta& meta,const char* oldTag){
    if(!good()||meta.bytes!=count)return false;
    if(oldTag&&!strcmp(meta.tag,oldTag)){abort();return true;}
    if(!FilesystemSpace::canReplace(target,count)||!LittleFS.rename(temp,target))return false;
    opened=false;return true;
  }
  void abort(){file.close();if(opened)LittleFS.remove(temp);opened=false;}
};
}
