#include <cassert>
#include <iostream>
#include <limits>
#include "../src/json_file.h"
#include "../src/text_storage.h"

int main(){
  using namespace LanJson;
  LittleFS.files["/ds-12345678.json"]="{\"old\":true}";
  const auto original=LittleFS.files;
  size_t total=1,used=1;
  LittleFS.failInfo=true;
  assert(!FilesystemSpace::info(total,used)&&total==0&&used==0);
  assert(!FilesystemSpace::available(1));
  {JsonStage stage("/ds-12345678.json");assert(!stage.open(2));}
  assert(!TextStorage::replace("/config.txt","new")&&LittleFS.files==original);
  LittleFS.failInfo=false;
  LittleFS.capacity=LittleFS.usedBytes()+8192;
  assert(FilesystemSpace::available(0)&&!FilesystemSpace::available(1));
  assert(!FilesystemSpace::available(std::numeric_limits<size_t>::max()));
  LittleFS.capacity=0x150000;
  {
    JsonStage stage("/ds-12345678.json");assert(stage.open(6));
    const uint8_t part[]={'[','0',','};
    assert(stage.write(part,sizeof(part))==sizeof(part));
    // A later info error still aborts instead of trusting an old reservation.
    LittleFS.failInfo=true;
    assert(stage.write(part,sizeof(part))==0);
    LittleFS.failInfo=false;
  }
  assert(LittleFS.files==original);
  {
    JsonStage stage("/ds-12345678.json");assert(stage.open(6));
    const uint8_t part[]={'[','0',','};assert(stage.write(part,3)==3);
    // Space consumed by another writer is checked again before each chunk.
    LittleFS.capacity=LittleFS.usedBytes()+8192;
    assert(stage.write(part,3)==0);
  }
  assert(LittleFS.files==original);LittleFS.capacity=0x150000;
  {
    const size_t before=LittleFS.infoCalls;
    JsonStage stage("/ds-12345678.json");
    const size_t size=256*1024;assert(stage.open(size));
    uint8_t chunk[512];memset(chunk,' ',sizeof(chunk));
    for(size_t i=0;i<size/sizeof(chunk);++i)assert(stage.write(chunk,sizeof(chunk))==sizeof(chunk));
    // One info traversal per safety check, rather than the old two.
    assert(LittleFS.infoCalls-before==1+size/sizeof(chunk));
  }
  assert(LittleFS.files==original);
  using FilesystemSpace::UPDATE_RESERVE;
  // A full new 256 KiB file and existing body may be replaced only if the
  // resulting allocation leaves room for two max-size documents plus slack.
  LittleFS.files["/ds-12345678.json"]=std::string(256*1024,'x');
  const size_t oldUsed=LittleFS.usedBytes();
  LittleFS.capacity=oldUsed+UPDATE_RESERVE-256*1024;
  assert(FilesystemSpace::canReplace("/ds-12345678.json",256*1024));
  LittleFS.capacity--;
  assert(!FilesystemSpace::canReplace("/ds-12345678.json",256*1024));
  assert(FilesystemSpace::canReplace("/ds-12345678.json",128*1024));
  LittleFS.capacity=oldUsed+UPDATE_RESERVE-256*1024-1;
  assert(!FilesystemSpace::canReplace("/ds-12345678.json",256*1024));
  std::cout<<"PASS info failures, overflow, exact reserve, mid-write space loss, 256 KiB query count, old document preserved\n";
}
