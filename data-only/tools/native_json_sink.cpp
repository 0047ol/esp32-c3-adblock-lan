#include <cassert>
#include <iostream>
#include "Arduino.h"
#include "lan_json.h"
#include "json_file.h"
class Stream {
 public:
  virtual ~Stream()=default;
  virtual size_t write(uint8_t)=0;
  virtual size_t write(const uint8_t*,size_t)=0;
  virtual int available()=0;
  virtual int read()=0;
  virtual int peek()=0;
  virtual void flush()=0;
};
#include "json-sink-under-test.h"
int main(){
  using LanJson::MAX_BYTES;
  {LanJson::JsonStage body("/ds-00000001.json");assert(body.open());JsonDownloadSink sink(body);std::string chunk(512,'a');
  for(unsigned i=0;i<MAX_BYTES/chunk.size();++i)assert(sink.write((const uint8_t*)chunk.data(),chunk.size())==chunk.size());
  assert(sink.good&&body.size()==MAX_BYTES);
  assert(sink.write('b')==0&&!sink.good&&body.size()==MAX_BYTES);
  assert(sink.write('c')==0&&body.size()==MAX_BYTES);}
  assert(LittleFS.files.empty());
  {LanJson::JsonStage timed("/ds-00000001.json");assert(timed.open());
  HostClock::now=0;JsonDownloadSink timeout(timed);HostClock::now=30001;
  assert(timeout.write('x')==0&&!timeout.good&&timed.size()==0);}
  {LanJson::JsonStage rollover("/ds-00000001.json");assert(rollover.open());
  HostClock::now=0xfffffff0;JsonDownloadSink rolled(rollover);HostClock::now=16;
  assert(rolled.write('x')==1&&rolled.good&&rollover.size()==1);}
  assert(LittleFS.files.empty());
  std::cout<<"PASS actual JSON download sink: 256 KiB Flash staging, overflow latch, timeout, clock rollover and temporary file cleanup\n";
}
