#include "../src/firmware_image.h"
#include <cassert>
#include <iostream>
#include <vector>
static std::vector<uint8_t> image(bool hash){
  std::vector<uint8_t> b(24,0);b[0]=0xe9;b[1]=2;b[23]=hash?1:0;
  uint8_t checksum=0xef;
  for(size_t n:{size_t(7),size_t(19)}){
    for(unsigned i=0;i<4;++i)b.push_back(0);
    for(unsigned i=0;i<4;++i)b.push_back((n>>(8*i))&255);
    for(size_t i=0;i<n;++i){uint8_t value=i+17;b.push_back(value);checksum^=value;}
  }
  while((b.size()&15)!=15)b.push_back(0);
  b.push_back(checksum);
  if(hash)b.insert(b.end(),32,0xab);
  return b;
}
int main(){
  for(bool hashed:{false,true}){
    auto b=image(hashed);
    for(size_t chunk:{size_t(1),size_t(7),size_t(24),size_t(513)}){
      FirmwareImage f;
      for(size_t pos=0;pos<b.size();){size_t n=b.size()-pos;if(n>chunk)n=chunk;assert(f.write(b.data()+pos,n));pos+=n;}
      assert(f.complete()&&f.size()==b.size());
      uint8_t extra=0;assert(!f.write(&extra,1)&&!f.complete());
    }
    for(size_t cut=0;cut<b.size();++cut){FirmwareImage f;f.write(b.data(),cut);assert(!f.complete());}
    for(size_t position:{size_t(0),size_t(1),size_t(23),size_t(28),size_t(hashed?b.size()-33:b.size()-1)}){
      auto bad=b;bad[position]=0xff;if(position==28)for(size_t i=28;i<32;++i)bad[i]=0xff;FirmwareImage f;assert(!f.write(bad.data(),bad.size())&&!f.complete());
    }
    FirmwareImage f;f.reset(b.size()-1);assert(!f.write(b.data(),b.size()));
    f.reset();assert(f.write(b.data(),b.size())&&f.complete());
  }
  std::cout<<"PASS received-image envelope: chunk boundaries, every truncated prefix, stale-tail isolation, checksum, header/segment bounds, extra bytes, reset and size limit\n";
}
