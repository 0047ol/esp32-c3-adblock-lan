#pragma once
#include "Arduino.h"
#include <map>
#include <memory>
struct FakeFS;
class File {
 public:
  FakeFS* fs=nullptr;std::string filename;size_t position=0,entry=0,pending=0;bool directory=false,valid=false;
  std::vector<std::string> entries;
  File()=default;File(FakeFS* f,std::string p,bool dir=false);
  explicit operator bool()const{return valid;}size_t size()const;bool available()const{return valid&&position<size();}
  size_t read(uint8_t*,size_t);size_t write(const uint8_t*,size_t);String readStringUntil(char);bool seek(size_t p){if(!valid||directory||p>size())return false;position=p;return true;}
  size_t print(const String& s){return write((const uint8_t*)s.c_str(),s.length());}
  void flush(){pending=0;}void close(){pending=0;valid=false;}const char* name()const{return filename.c_str();}File openNextFile();
};
struct FakeFS {
  std::map<std::string,std::string> files;size_t capacity=0x150000;
  bool failRename=false,shortWrite=false,bufferedSize=false;std::string failRenameTarget;
  bool failInfo=false;size_t infoCalls=0,sourceProbes=0,readBytes=0,writeBytes=0,reportWriteBytes=0;
  bool exists(const String& p){if(p.endsWith(".src"))++sourceProbes;return files.count(p.value);}
  File open(const String& p,const char* mode="r"){if(p=="/")return File(this,"/",true);if(mode[0]=='w')files[p.value]="";if(!exists(p))return File();return File(this,p.value);}
  bool remove(const String& p){return files.erase(p.value)>0;}
  bool rename(const String& from,const String& to){if(failRename||to.value==failRenameTarget||!exists(from))return false;files[to.value]=files[from.value];files.erase(from.value);return true;}
  size_t totalBytes()const{return capacity;}size_t usedBytes()const{size_t n=0;for(auto& p:files)n+=p.second.size();return n;}
};
static FakeFS LittleFS;
inline File::File(FakeFS* f,std::string p,bool dir):fs(f),filename(p),directory(dir),valid(true){if(dir)for(auto& item:f->files)entries.push_back(item.first);}
inline size_t File::size()const{auto it=fs->files.find(filename);return it==fs->files.end()?0:it->second.size()-(fs->bufferedSize?pending:0);}
inline size_t File::read(uint8_t* out,size_t count){auto& s=fs->files[filename];size_t n=std::min(count,s.size()-position);memcpy(out,s.data()+position,n);position+=n;fs->readBytes+=n;return n;}
inline size_t File::write(const uint8_t* data,size_t count){size_t n=fs->shortWrite&&count?count-1:count;fs->files[filename].append((const char*)data,n);pending+=n;fs->writeBytes+=n;if(filename.find(".report.tmp")!=std::string::npos)fs->reportWriteBytes+=n;return n;}
inline String File::readStringUntil(char delimiter){auto& s=fs->files[filename];auto end=s.find(delimiter,position);if(end==s.npos)end=s.size();String result=s.substr(position,end-position);position=std::min(end+1,s.size());return result;}
inline File File::openNextFile(){return entry<entries.size()?File(fs,entries[entry++]):File();}
