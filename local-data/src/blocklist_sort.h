#pragma once
#include <stdint.h>
#include <stddef.h>
#include <algorithm>

namespace BlocklistSort {
inline uint64_t unpack(const uint8_t* p) {
  uint64_t h = 0; for (unsigned i=0; i<5; ++i) h |= uint64_t(p[i]) << (8*i); return h;
}
inline void pack(uint64_t h, uint8_t* p) {
  for (unsigned i=0; i<5; ++i) { p[i] = uint8_t(h); h >>= 8; }
}
// Files implement seek/read/write. Separate readers make each merge sequential.
template<class File> bool read(File& f, uint64_t& h) {
  uint8_t b[5]; if (f.read(b,5) != 5) return false; h = unpack(b); return true;
}
template<class File> bool write(File& f, uint64_t h) {
  uint8_t b[5]; pack(h,b); return f.write(b,5) == 5;
}
struct NoTick { void operator()() const {} };
template<class File, class Out, class Tick = NoTick> bool merge(File& a, File& b, Out& out, uint32_t count, uint32_t width, Tick tick = Tick()) {
  unsigned budget=0;
  for (uint32_t start=0; start<count; start += 2*width) {
    uint32_t left = std::min(width,count-start), right = std::min(width,count-start-left);
    if (!a.seek(start*5) || !b.seek((start+left)*5)) return false;
    uint64_t x=0,y=0;
    if ((left && !read(a,x)) || (right && !read(b,y))) return false;
    while (left || right) {
      bool takeLeft = !right || (left && x<=y);
      if (!write(out,takeLeft ? x : y)) return false;
      if (takeLeft) { if (--left && !read(a,x)) return false; }
      else { if (--right && !read(b,y)) return false; }
      if (++budget==1024) { tick(); budget=0; }
    }
    tick();
  }
  return true;
}
template<class File, class Out, class Tick = NoTick> bool unique(File& in, Out& out, uint32_t count, uint32_t& kept, Tick tick = Tick()) {
  uint64_t previous=0,h=0; kept=0;
  for (uint32_t i=0; i<count; ++i) {
    if (!read(in,h) || (i && h<previous)) return false;
    if (!i || h!=previous) { if (!write(out,h)) return false; ++kept; }
    previous=h;
    if (!(i%1024)) tick();
  }
  return kept != 0;
}
}
