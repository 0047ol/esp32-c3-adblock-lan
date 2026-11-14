#include <assert.h>
#include <stdlib.h>
#include <array>
#include <iostream>
#include <vector>
#include "dns_forwarder.h"

using Packet = std::vector<uint8_t>;
struct Sent { size_t resolver; Packet bytes; };
struct Reply { uint32_t ip; uint16_t port; Packet bytes; };
struct Transport {
  std::vector<Sent> sent;
  std::vector<Reply> replies;
  uint16_t serial = 400;
  uint16_t failMask = 0;
  size_t allocated = 0, peak = 0;
  bool allocationFailure = false;
  bool repeatIdOnce = false;
  bool send(size_t index, const uint8_t* data, size_t bytes) {
    sent.push_back({index, Packet(data, data+bytes)});
    return !(failMask & (1u << index));
  }
  void reply(uint32_t ip, uint16_t port, const uint8_t* data, size_t bytes) {
    replies.push_back({ip, port, Packet(data, data+bytes)});
  }
  uint16_t randomId() {
    if (repeatIdOnce) { repeatIdOnce = false; return serial; }
    return ++serial;
  }
  uint8_t* allocate(size_t bytes) {
    if (allocationFailure) return nullptr;
    auto* data = (uint8_t*)malloc(bytes+sizeof(size_t)); assert(data);
    *(size_t*)data = bytes; allocated += bytes; if (allocated > peak) peak = allocated;
    return data+sizeof(size_t);
  }
  void deallocate(uint8_t* data) {
    data -= sizeof(size_t); allocated -= *(size_t*)data; free(data);
  }
};
using Pool = DnsForwarder::Pool<10, Transport>;
struct Fixture {
  Transport io;
  std::array<uint8_t, 1537> scratch = {};
  Pool pool;
  Fixture(): pool(io, scratch.data()) {}
};

static Packet query(unsigned id = 0x1234, unsigned type = 1, size_t size = 0) {
  Packet p = {uint8_t(id >> 8), uint8_t(id), 1, 0, 0, 1, 0, 0, 0, 0, 0, 0,
              3,'n','t','p',6,'a','l','i','y','u','n',3,'c','o','m',0,
              uint8_t(type >> 8), uint8_t(type), 0, 1};
  if (size) {
    assert(size >= p.size()+11); p[11] = 1;
    size_t extra = size-p.size()-11;
    p.insert(p.end(), {0,0,41,4,208,0,0,128,0,uint8_t(extra >> 8),uint8_t(extra)});
    for (size_t i=0; i<extra; ++i) p.push_back(uint8_t(i));
  }
  return p;
}
static size_t questionEnd(const Packet& p) {
  char name[256]; uint16_t type; size_t end;
  assert(DnsProtocol::parse(p.data(), p.size(), name, type, end)); return end;
}
static Packet response(const Sent& sent, unsigned rcode = 0) {
  Packet p = sent.bytes; p[2] |= 0x80; p[3] = 0x80 | rcode; return p;
}
static void submit(Fixture& f, const Packet& q, uint32_t now=0, uint16_t port=32000) {
  // Firmware input and retry scratch really alias; test that important path.
  std::copy(q.begin(), q.end(), f.scratch.begin());
  f.pool.submit(f.scratch.data(),q.size(),questionEnd(q),123,port,now);
}
static void group(const char* text) { std::cout << "PASS " << text << '\n'; }

int main() {
  {
    Fixture f; auto q = query(); submit(f,q);
    assert(f.io.sent.size()==1 && f.io.sent[0].resolver==0 && f.io.allocated==0);
    assert(!f.pool.tick(249)); assert(f.pool.tick(250));
    assert(f.io.sent.size()==2 && f.io.sent.back().resolver==1);
    auto reply=response(f.io.sent.back());
    assert(f.pool.receive(1,reply.data(),reply.size(),260));
    assert(f.io.replies.size()==1 && f.io.replies[0].bytes[0]==0x12 && f.io.replies[0].bytes[1]==0x34);
    assert(f.io.replies[0].ip==123 && f.io.replies[0].port==32000);
    assert(f.pool.activeCount()==0 && f.pool.preferredResolver()==1);
    submit(f,q,270); assert(f.io.sent.back().resolver==1);
    group("timeout switches upstream at 250 ms; next query remembers successful provider");
  }
  {
    Fixture f; submit(f,query());
    for (unsigned code : {2u,5u,1u,4u}) {
      auto reply=response(f.io.sent.back(),code); size_t count=f.io.sent.size();
      assert(f.pool.receive(f.io.sent.back().resolver,reply.data(),reply.size(),10));
      assert(f.io.sent.size()==count+1 && f.io.replies.empty());
    }
    auto nxdomain=response(f.io.sent.back(),3); size_t count=f.io.sent.size();
    assert(f.pool.receive(f.io.sent.back().resolver,nxdomain.data(),nxdomain.size(),11));
    assert(f.io.sent.size()==count && (f.io.replies.back().bytes[3]&15)==3);
    group("SERVFAIL/REFUSED/FORMERR/NOTIMP retry; legitimate NXDOMAIN is terminal");
  }
  {
    Fixture f; submit(f,query());
    for (uint32_t now=250;now<3000;now+=250) f.pool.tick(now);
    assert(f.io.sent.size()==10 && f.io.replies.empty());
    assert(f.pool.tick(3000)); assert(f.pool.activeCount()==0);
    assert(f.io.replies.size()==1 && (f.io.replies[0].bytes[3]&15)==2);
    assert(!f.pool.tick(90000) && f.io.sent.size()==10);
    // After every provider failed, a new request must still probe providers.
    submit(f,query(),3001); assert(f.pool.activeCount()==1 && f.io.sent.size()==11);
    group("all-offline deadline, bounded 10 sends, no background probes, outage recovery");
  }
  {
    Fixture f; f.io.failMask=3; submit(f,query());
    assert(f.io.sent.size()==3 && f.io.sent.back().resolver==2);
    auto reply=response(f.io.sent.back()); assert(f.pool.receive(2,reply.data(),reply.size(),1));
    // Fail the preferred provider; 0/1 are cooling down and 3 is tried first.
    submit(f,query(),2); auto refused=response(f.io.sent.back(),5);
    assert(f.pool.receive(2,refused.data(),refused.size(),3));
    assert(f.io.sent.back().resolver==3);
    Fixture dead; dead.io.failMask=0xffff; submit(dead,query());
    assert(dead.pool.activeCount()==0 && dead.io.sent.size()==10 && dead.io.replies.size()==1);
    group("send errors fail over immediately; unhealthy providers cool down without blocking all");
  }
  {
    Fixture f; auto q=query(); submit(f,q); auto reply=response(f.io.sent[0]);
    assert(!f.pool.receive(1,reply.data(),reply.size(),1)); // never queried
    auto bad=reply; bad[1]^=1; assert(!f.pool.receive(0,bad.data(),bad.size(),1));
    bad=reply; bad[13]='x'; assert(!f.pool.receive(0,bad.data(),bad.size(),1));
    bad=reply; bad[5]=2; assert(!f.pool.receive(0,bad.data(),bad.size(),1));
    bad=reply; bad[2]&=0x7f; assert(!f.pool.receive(0,bad.data(),bad.size(),1));
    assert(!f.pool.receive(0,reply.data(),11,1));
    f.pool.tick(250);
    assert(f.pool.receive(0,reply.data(),reply.size(),260)); // slow original still valid
    assert(!f.pool.receive(0,reply.data(),reply.size(),261));
    auto late=response(f.io.sent.back()); assert(!f.pool.receive(1,late.data(),late.size(),262));
    assert(f.io.replies.size()==1 && f.pool.preferredResolver()==0);
    group("source/ID/question/header checks; accept valid late answer once, discard duplicates");
  }
  {
    Fixture f;
    for (unsigned i=0;i<8;++i) {
      if (i) f.io.repeatIdOnce=true;
      submit(f,query(0xabcd,i%2?28:1),0,uint16_t(32000+i));
    }
    assert(f.pool.activeCount()==8 && f.io.sent.size()==8);
    for (size_t i=0;i<8;++i) for(size_t j=0;j<i;++j)
      assert(DnsProtocol::u16(f.io.sent[i].bytes.data())!=DnsProtocol::u16(f.io.sent[j].bytes.data()));
    submit(f,query()); assert(f.pool.activeCount()==8 && f.io.sent.size()==8 && f.io.replies.size()==1);
    assert((f.io.replies[0].bytes[3]&15)==2);
    for(int i=7;i>=0;--i) {
      auto reply=response(f.io.sent[i]); assert(f.pool.receive(0,reply.data(),reply.size(),1));
      assert(f.io.replies.back().port==32000+i && DnsProtocol::u16(f.io.replies.back().bytes.data())==0xabcd);
    }
    assert(f.pool.activeCount()==0);
    group("8 simultaneous A/AAAA queries retain client ID/port; ninth bounded rejection");
  }
  {
    Fixture f; auto q=query(0x9876,28,1536); submit(f,q);
    assert(f.io.allocated==1536-Pool::InlineBytes && f.pool.extraBytes()==f.io.allocated);
    f.pool.tick(250);
    auto retried=f.io.sent.back().bytes; retried[0]=q[0];retried[1]=q[1];
    assert(retried==q); // EDNS, DO flag and arbitrary option bytes kept exactly
    auto reply=response(f.io.sent.back()); assert(f.pool.receive(1,reply.data(),reply.size(),260));
    assert(f.io.allocated==0 && f.pool.extraBytes()==0);
    // A normal EDNS query never allocates memory.
    submit(f,query(1,1,questionEnd(query())+11),270); assert(f.io.allocated==0);
    group("full 1536-byte EDNS/DO/options survive retry byte-for-byte; ordinary EDNS allocates nothing");
  }
  {
    Fixture f; auto q=query(1,1,1536); submit(f,q);
    submit(f,q); // two oversized suffixes exceed global 2048-byte heap budget
    assert(f.pool.activeCount()==1 && f.io.replies.size()==1 && f.pool.extraBytes()<=2048);
    f.pool.tick(3000); assert(f.io.allocated==0 && f.pool.extraBytes()==0);
    f.io.allocationFailure=true; submit(f,q,3001);
    assert(f.pool.activeCount()==0 && f.pool.extraBytes()==0);
    submit(f,query(),3002); assert(f.pool.activeCount()==1);
    group("shared 2 KiB overflow/allocation failures preserve existing queries and release memory");
  }
  {
    Transport io; std::array<uint8_t,1537> scratch={};
    { Pool pool(io,scratch.data()); auto q=query(1,1,1536);
      pool.submit(q.data(),q.size(),questionEnd(q),1,2,0); assert(io.allocated>0); }
    assert(io.allocated==0);
    Fixture f; submit(f,query(),0xffffff80u);
    assert(!f.pool.tick(0x79)); assert(f.pool.tick(0x7a)); // elapsed 250 across millis wrap
    assert(f.io.sent.size()==2); f.pool.tick(uint32_t(0xffffff80u+3000u));
    assert(f.pool.activeCount()==0);
    group("destruction frees scratch extensions; retry/deadline survive millis wraparound");
  }
  {
    // Failed source cooldown expires, and a single configured resolver works.
    Fixture f; submit(f,query());f.pool.tick(250);
    auto reply=response(f.io.sent.back());assert(f.pool.receive(1,reply.data(),reply.size(),251));
    submit(f,query(),31000);auto refused=response(f.io.sent.back(),5);
    assert(f.pool.receive(1,refused.data(),refused.size(),31001));
    assert(f.io.sent.back().resolver==2);
    for(size_t index=2;index<10;++index) {
      refused=response(f.io.sent.back(),5);
      assert(f.pool.receive(index,refused.data(),refused.size(),31002+index));
    }
    assert(f.io.sent.back().resolver==0); // provider 0 cooldown has expired
    Fixture cooling; submit(cooling,query());cooling.pool.tick(250);
    reply=response(cooling.io.sent.back());assert(cooling.pool.receive(1,reply.data(),reply.size(),251));
    submit(cooling,query(),260);
    for(size_t index=1;index<10;++index) {
      refused=response(cooling.io.sent.back(),5);
      assert(cooling.pool.receive(index,refused.data(),refused.size(),261+index));
    }
    // All remaining choices are unhealthy; re-probe 0 rather than lock out DNS.
    assert(cooling.io.sent.back().resolver==0 && cooling.pool.activeCount()==1);
    Transport io; std::array<uint8_t,1537> scratch={}; DnsForwarder::Pool<1,Transport> pool(io,scratch.data());
    auto q=query();pool.submit(q.data(),q.size(),questionEnd(q),1,2,0);
    pool.tick(250);assert(io.sent.size()==1);pool.tick(3000);assert(io.replies.size()==1);
    group("cooldown state is temporary; one-resolver build keeps deadline and bounded sends");
  }
  {
    Fixture f;submit(f,query());
    // Original provider is slow but may still answer; every later provider
    // explicitly refuses. Exhausting choices must not discard that live query.
    const auto slow=f.io.sent.front();f.pool.tick(250);
    for(size_t index=1;index<10;++index) {
      auto refused=response(f.io.sent.back(),5);
      assert(f.pool.receive(index,refused.data(),refused.size(),260+index));
    }
    assert(f.pool.activeCount()==1 && f.io.replies.empty());
    auto good=response(slow);assert(f.pool.receive(0,good.data(),good.size(),290));
    assert(f.io.replies.size()==1 && (f.io.replies[0].bytes[3]&15)==0);
    Fixture dead;submit(dead,query());dead.pool.tick(250);
    for(size_t index=1;index<10;++index) {
      auto refused=response(dead.io.sent.back(),5);
      assert(dead.pool.receive(index,refused.data(),refused.size(),260+index));
    }
    auto refused=response(dead.io.sent.front(),5);
    assert(dead.pool.receive(0,refused.data(),refused.size(),300));
    assert(dead.pool.activeCount()==0 && (dead.io.replies.back().bytes[3]&15)==2);
    group("exhausted fallback errors keep a live earlier request; all rejected replies fail promptly");
  }
  std::cout << "host_pool_bytes=" << sizeof(Pool) << "\n";
}
