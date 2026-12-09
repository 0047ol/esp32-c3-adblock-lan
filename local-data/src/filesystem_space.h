#pragma once
#include <stddef.h>
#include <esp_littlefs.h>

// LittleFS.totalBytes() also counts allocated blocks in the pinned SDK.
// Query both figures together instead of traversing the filesystem twice.
// No cache: every check still observes current allocations and keeps reserve.
namespace FilesystemSpace {
inline bool info(size_t& total,size_t& used){
  total=used=0;
  // Same label as LittleFS.begin() and the project's partition table. The
  // pinned component does not resolve nullptr to this labelled mount.
  if(esp_littlefs_info("spiffs",&total,&used)!=ESP_OK||used>total){total=used=0;return false;}
  return true;
}
// These editions share storage with DNS lists and retain their original budget.
inline bool canReplace(const String&,size_t){return true;}
inline bool available(size_t bytes){
  size_t total,used;
  return info(total,used)&&total-used>=8192&&bytes<=total-used-8192;
}
}
