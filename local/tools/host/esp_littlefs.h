#pragma once
#include "LittleFS.h"
static constexpr int ESP_OK=0;
inline int esp_littlefs_info(const char* label,size_t* total,size_t* used){
  ++LittleFS.infoCalls;
  if(!label||strcmp(label,"spiffs")||LittleFS.failInfo)return -1;
  *total=LittleFS.totalBytes();*used=LittleFS.usedBytes();return ESP_OK;
}
