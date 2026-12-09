#pragma once
#include <Arduino.h>
#include <LittleFS.h>
#include "filesystem_space.h"

// Shared checked replacement for small configuration and JSON files.
namespace TextStorage {
inline bool same(const String& filename,const String& text){
  File file=LittleFS.open(filename,"r");
  if(!file||file.size()!=text.length())return false;
  uint8_t buffer[256];size_t offset=0;
  while(offset<text.length()){
    size_t n=file.read(buffer,sizeof(buffer));
    if(!n||memcmp(buffer,text.c_str()+offset,n))return false;
    offset+=n;
  }
  return true;
}
inline bool replace(const String& filename,const String& text){
  if(!filename.length()||filename[0]!='/')return false;
  if(same(filename,text))return true;
  if(!FilesystemSpace::available(text.length()))return false;
  String temp=filename+".tmp";
  if(temp.length()!=filename.length()+4||!temp.endsWith(".tmp"))return false;
  File file=LittleFS.open(temp,"w");if(!file)return false;
  size_t n=file.write((const uint8_t*)text.c_str(),text.length());file.flush();file.close();
  if(n!=text.length()||!same(temp,text)||!FilesystemSpace::canReplace(filename,n)||!LittleFS.rename(temp,filename)){
    LittleFS.remove(temp);return false;
  }
  return true;
}
}
