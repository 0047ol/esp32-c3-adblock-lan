#pragma once
#include <memory>
#include <new>
#include "blocklist_parser.h"
#include "blocklist_sort.h"

class BufferedHashOutput {
  File& file;
  uint8_t buffer[640]; size_t size=0;
public:
  explicit BufferedHashOutput(File& output) : file(output) {}
  bool flush() {
    if (size && file.write(buffer,size)!=size) return false;
    size=0; return true;
  }
  size_t write(const uint8_t* bytes,size_t count) {
    if (count>sizeof(buffer)) return 0;
    if (size+count>sizeof(buffer) && !flush()) return 0;
    memcpy(buffer+size,bytes,count); size+=count; return count;
  }
};
// Two alternating staging files bound RAM use and keep the active list intact.
class BlocklistImport : public Stream, private BlocklistInput::Sink {
  static constexpr unsigned RUN = 1024;
  File file;
  std::unique_ptr<uint64_t[]> run;
  std::unique_ptr<BlocklistInput::Parser> parser;
  BlocklistInput::Format format = BlocklistInput::Format::Auto;
  String field;
  unsigned buffered = 0;
  uint32_t count = 0;
  size_t limit = 0;
  String problem;
  bool fail(const char* error) { problem = error; good = false; return false; }
  static bool hasSize(const char* path,size_t size) {
    File check=LittleFS.open(path,"r");
    bool ok=check && check.size()==size; check.close(); return ok;
  }
  bool flushRun() {
    std::sort(run.get(),run.get()+buffered);
    uint8_t packed[320];
    for (unsigned i=0; i<buffered;) {
      unsigned n=std::min(64U,buffered-i);
      for (unsigned j=0; j<n; ++j) BlocklistSort::pack(run[i+j],packed+j*5);
      if (file.write(packed,n*5)!=n*5) return fail("write_failed");
      i+=n;
    }
    buffered = 0; return true;
  }
  bool rule(const char* value, size_t length) override {
    if ((count+1)*5 > limit) return fail("storage_full");
    run[buffered++] = BlocklistInput::hash(value,length); ++count;
    return buffered != RUN || flushRun();
  }
  bool start(BlocklistInput::Format chosen) {
    format = chosen;
    if (format != BlocklistInput::Format::Bin) {
      limit /= 2;
      run.reset(new(std::nothrow) uint64_t[RUN]);
      parser.reset(new(std::nothrow) BlocklistInput::Parser(format,*this,field.c_str()));
      if (!run || !parser) return fail("out_of_memory");
      if (*parser->error()) return fail(parser->error());
    }
    file = LittleFS.open("/blocklist.new","w");
    return bool(file) || fail("write_failed");
  }
  bool sortAndDeduplicate() {
    const char* source = "/blocklist.new";
    const char* target = "/blocklist.sort";
    for (uint32_t width=RUN; width<count; width*=2) {
      File a=LittleFS.open(source,"r"), b=LittleFS.open(source,"r"), out=LittleFS.open(target,"w");
      BufferedHashOutput output(out);
      bool ok = a && b && out && BlocklistSort::merge(a,b,output,count,width,[](){delay(0);}) && output.flush();
      out.flush(); a.close(); b.close(); out.close();
      if (!ok) return fail("sort_write_failed");
      std::swap(source,target); delay(0);
    }
    File in=LittleFS.open(source,"r"), out=LittleFS.open(target,"w");
    BufferedHashOutput output(out);
    uint32_t kept=0;
    bool ok = in && out && BlocklistSort::unique(in,output,count,kept,[](){delay(0);}) && output.flush();
    out.flush(); in.close(); out.close();
    if (!ok || !hasSize(target,kept*5)) return fail("sort_write_failed");
    duplicates=count-kept;
    if (!LittleFS.remove(source)) return fail("write_failed");
    if (strcmp(target,"/blocklist.new") && !LittleFS.rename(target,"/blocklist.new")) return fail("write_failed");
    return true;
  }
public:
  bool good = false;
  size_t bytes = 0;
  uint32_t accepted = 0, skipped = 0, duplicates = 0;
  ~BlocklistImport() { close(); }
  bool begin(BlocklistInput::Format chosen, const String& jsonField = "") {
    close();
    if (LittleFS.exists("/blocklist.new")) LittleFS.remove("/blocklist.new");
    if (LittleFS.exists("/blocklist.sort")) LittleFS.remove("/blocklist.sort");
    field=jsonField; format=chosen; bytes=count=buffered=accepted=skipped=duplicates=0;
    problem="";
    size_t total=LittleFS.totalBytes(), used=LittleFS.usedBytes();
    limit = total>used+24576 ? total-used-24576 : 0;
    good = true;
    if (!limit) return fail("storage_full");
    return start(chosen);
  }
  size_t write(uint8_t c) override { return write(&c,1); }
  size_t write(const uint8_t* input, size_t n) override {
    if (!good) return 0;
    if (n>8388608UL-bytes) { fail("source_too_large"); return 0; }
    if (format == BlocklistInput::Format::Bin) {
      if (n>limit-bytes) { fail("storage_full"); return 0; }
      size_t written=file.write(input,n); bytes+=written;
      if (written!=n) fail("write_failed");
      return written;
    }
    if (!parser->feed(input,n)) { if (!problem.length()) problem=parser->error(); good=false; return 0; }
    bytes+=n; return n;
  }
  bool finish() {
    if (!good) return fail("empty_or_failed_list");
    if (parser) {
      if (!parser->finish()) return fail(parser->error());
      accepted=parser->accepted; skipped=parser->skipped;
      if (!flushRun()) return false;
    }
    if (file) { file.flush(); file.close(); }
    if (!hasSize("/blocklist.new",parser ? count*5 : bytes)) return fail("write_failed");
    if (parser && !sortAndDeduplicate()) return false;
    run.reset(); parser.reset(); return good;
  }
  void close() { if (file) { file.flush(); file.close(); } parser.reset(); run.reset(); }
  const String& error() const { return problem; }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override { if (file) file.flush(); }
};
