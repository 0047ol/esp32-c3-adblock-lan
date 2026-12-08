#pragma once
#include <stddef.h>
#include <stdint.h>

// Separate cursors and bounded partial-send buffers. No worker task, shared
// request context or document-sized allocation. send() must not wait.
template<class Client,class FileType,size_t Slots,size_t Block>
class ReplyStreams {
  struct Slot {
    Client client;FileType file;uint32_t key=0,started=0,advanced=0;
    size_t left=0,used=0,offset=0;bool live=false;
    uint8_t buf[Block];
    void finish(){file.close();client.stop();live=false;}
  } slots[Slots];
 public:
  bool full()const{for(const auto& s:slots)if(!s.live)return false;return true;}
  bool reading(uint32_t key)const{for(const auto& s:slots)if(s.live&&s.key==key)return true;return false;}
  bool add(const Client& c,const FileType& f,size_t bytes,uint32_t key,uint32_t now){
    for(auto& s:slots)if(!s.live){s.client=c;s.file=f;s.left=bytes;s.used=s.offset=0;s.key=key;s.started=s.advanced=now;s.live=true;return true;}return false;
  }
  template<class Send> void step(uint32_t now,Send send){
    for(auto& s:slots)if(s.live){
      if(uint32_t(now-s.advanced)>=3000||uint32_t(now-s.started)>=30000){s.finish();continue;}
      // One peer cannot monopolize the loop; never re-read a partial write.
      for(int budget=0;budget<2;++budget){
        if(s.offset==s.used){s.used=s.left<Block?s.left:Block;s.offset=0;
          if(!s.used||s.file.read(s.buf,s.used)!=s.used){s.finish();break;}}
        int n=send(s.client,s.buf+s.offset,s.used-s.offset);
        if(n<0||size_t(n)>s.used-s.offset){s.finish();break;}
        if(!n)break;
        s.advanced=now;s.offset+=n;s.left-=n;
        if(!s.left){s.finish();break;}
        if(s.offset<s.used)break;
      }
    }
  }
};
