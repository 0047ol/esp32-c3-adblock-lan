#pragma once
#include <stddef.h>
#include <esp_littlefs.h>
#include <LittleFS.h>
#include "lan_json.h"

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
// One incoming POST and one merged JSON may coexist until validation completes.
static constexpr size_t UPDATE_RESERVE = 2 * LanJson::MAX_BYTES + 32 * 1024;

// Called with the staged file flushed and closed, before atomic replacement.
// Credit only complete blocks of the old body. Small inline files share metadata.
inline bool canReplace(const String& target, size_t newBytes){
  size_t total, used;
  if(!info(total,used))return false;
  size_t oldBytes=0;
  if(LittleFS.exists(target)){
    File old=LittleFS.open(target,"r");
    if(!old)return false;
    oldBytes=old.size();
  }
  // Allow over-budget legacy installations to recover by shrinking files.
  if(newBytes<oldBytes)return true;
  // Enforce the post-replacement reserve for equal-size updates and growth. Credit
  // only whole 4 KiB blocks, matching LittleFS allocation granularity.
  const size_t free=total-used;
  const size_t reclaimed=(oldBytes/4096)*4096;
  return free>=UPDATE_RESERVE || reclaimed>=UPDATE_RESERVE-free;
}
inline bool available(size_t bytes){
  size_t total,used;
  return info(total,used)&&total-used>=8192&&bytes<=total-used-8192;
}
}
