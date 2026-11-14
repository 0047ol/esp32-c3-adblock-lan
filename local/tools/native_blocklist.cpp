#include "blocklist_parser.h"
#include "blocklist_sort.h"
#include <vector>
#include <string>
#include <cassert>
#include <random>
#include <iostream>
using namespace BlocklistInput;
struct Collect : Sink {
  std::vector<std::string> values;
  bool rule(const char* text,size_t n) override { values.emplace_back(text,n); return true; }
};
static void good(const std::string& input, Format format, const std::vector<std::string>& expected,
                 const char* path="", unsigned skipped=0) {
  for (unsigned chunk : {1U,2U,3U,7U,256U,4096U}) {
    Collect sink; Parser parser(format,sink,path);
    for (size_t i=0; i<input.size(); i+=chunk)
      if (!parser.feed((const uint8_t*)input.data()+i,std::min(size_t(chunk),input.size()-i))) {
        std::cerr<<parser.error()<<" for "<<input<<'\n'; assert(false);
      }
    if (!parser.finish()) { std::cerr<<parser.error()<<" for "<<input<<'\n'; assert(false); }
    assert(sink.values==expected); assert(parser.skipped==skipped);
  }
}
static void bad(const std::string& input, Format format=Format::Json, const char* path="") {
  for (unsigned chunk : {1U,7U,4096U}) {
    Collect sink; Parser parser(format,sink,path); bool ok=true;
    for (size_t i=0; ok && i<input.size(); i+=chunk)
      ok=parser.feed((const uint8_t*)input.data()+i,std::min(size_t(chunk),input.size()-i));
    if (ok) ok=parser.finish();
    if (ok) std::cerr<<"unexpected success: "<<input<<'\n';
    assert(!ok);
  }
}
struct MemoryFile {
  std::vector<uint8_t>& bytes; size_t pos=0; bool reject=false;
  MemoryFile(std::vector<uint8_t>& data) : bytes(data) {}
  bool seek(size_t at) { pos=at; return at<=bytes.size(); }
  size_t read(uint8_t* out,size_t n) { n=std::min(n,bytes.size()-pos); memcpy(out,bytes.data()+pos,n); pos+=n; return n; }
  size_t write(const uint8_t* in,size_t n) {
    if (reject) return 0;
    bytes.insert(bytes.end(),in,in+n); return n;
  }
};
int main() {
  good("# comment\r\nExample.COM.\n*.Ads.Example.com\n0.0.0.0 one.com two.com # hosts\n127.0.0.1 three.com\n::1 four.com\n||five.com^\n! comment\n[Adblock]\n",Format::Txt,
       {"example.com","*.ads.example.com","one.com","two.com","three.com","four.com","five.com"});
  good("\xef\xbb\xbf[\"example.com\",\"*.ADS.com.\"]",Format::Auto,{"example.com","*.ads.com"});
  good("  \n[\"example.com\"]",Format::Auto,{"example.com"});
  good("\xef\xbb\xbf" "example.com\nhttps://bad.com\n-a.com\na..com\n",Format::Auto,{"example.com"},"",3);
  good(std::string(2000,'a')+"\nexample.com",Format::Txt,{"example.com"},"",1);
  good(R"({"meta":{"count":1.2e+3,"enabled":true,"nested":[null,false,{},[]],"text":"\uD83D\uDE00"},"domains":["Example.com","*.ads.com","https://bad.com"]})",
       Format::Json,{"example.com","*.ads.com"},"",1);
  for (const char* key : {"domains","rules","list","data"})
    good(std::string("{\"data\":{\"")+key+"\":[\"example.com\"]}}",Format::Json,{"example.com"});
  good(R"({"result":{"items":["example.com"]},"domains":["ignored.com"]})",Format::Json,{"example.com"},"result.items");
  good(R"({"domains":["ex\u0061mple.com","\u4e2d\u6587.com","a\u0000.com"]})",Format::Json,{"example.com"},"",2);
  good(R"({"domainsx":["ignored.com"],"domains\u0000":["ignored.com"],"domains":["example.com"]})",Format::Json,{"example.com"});
  for (const char* s : {"", "[]", "{}", "null", "[\"example.com\",]", "{\"domains\":[\"example.com\"],}",
       "[\"example.com\"]x", "[\"example.com\"][]", "[\"example.com\",false]", "[\"example.com\",[]]",
       "{\"domains\":\"example.com\"}", "{\"domains\":[12]}", "{\"domains\":[{}]}",
       "{\"domains\":[\"example.com\"],\"a\":01}", "{\"domains\":[\"example.com\"],\"a\":1.}",
       "{\"domains\":[\"example.com\"],\"a\":1e}", "{\"domains\":[\"example.com\"],\"a\":tru}",
       "{\"domains\":[\"example.com\"],\"a\":\"\\uD800\"}", "{\"domains\":[\"example.com\"],\"a\":\"\\uDC00\"}",
       "{\"domains\":[\"example.com\"],\"a\":\"\\uD800\\u0041\"}", "[\"example.com\"", "[\"example.com\"  ] garbage"}) bad(s);
  bad("example.com\n@@||allowed.com^",Format::Txt);
  bad("[]",Format::Json,"data..items"); bad("[]",Format::Json,"data/items");
  bad(std::string(13,'[')+std::string(13,']'));
  bad(std::string("[\"example.com\",\"")+char(0xc0)+char(0x80)+"\"]");
  assert(hash("*.example.com",13)==hash("example.com",11,true));
  std::mt19937 random(777);
  for (unsigned count : {1U,2U,1023U,1024U,1025U,2048U,8193U,32001U}) {
    std::vector<uint64_t> input,expected;
    for (unsigned i=0; i<count; ++i) input.push_back(uint64_t(random()%15000)<<17);
    expected=input; std::sort(expected.begin(),expected.end());
    expected.erase(std::unique(expected.begin(),expected.end()),expected.end());
    std::vector<uint8_t> bytes;
    MemoryFile initial(bytes);
    for (size_t i=0; i<input.size(); i+=1024) {
      std::sort(input.begin()+i,input.begin()+std::min(i+1024,input.size()));
      for (size_t j=i; j<std::min(i+1024,input.size()); ++j) assert(BlocklistSort::write(initial,input[j]));
    }
    for (unsigned width=1024; width<count; width*=2) {
      std::vector<uint8_t> output; MemoryFile a(bytes),b(bytes),out(output);
      assert(BlocklistSort::merge(a,b,out,count,width)); bytes.swap(output);
    }
    std::vector<uint8_t> output; MemoryFile in(bytes),out(output); uint32_t kept=0;
    assert(BlocklistSort::unique(in,out,count,kept)); assert(kept==expected.size());
    for (size_t i=0; i<expected.size(); ++i) assert(BlocklistSort::unpack(output.data()+i*5)==expected[i]);
    MemoryFile failed(output); failed.reject=true; in.seek(0);
    assert(!BlocklistSort::unique(in,failed,count,kept));
    bytes.pop_back(); MemoryFile shortInput(bytes); output.clear();
    assert(!BlocklistSort::unique(shortInput,out,count,kept));
  }
  std::cout<<"streaming parser and merge-sort checks passed\n";
  return 0;
}
