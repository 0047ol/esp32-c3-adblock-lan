#pragma once
#include <stddef.h>
#include <stdint.h>

// Bound accepted-but-not-dispatched sockets without allocating request bodies.
// A silent connection must not hold a ready connection behind its idle timeout.
template<class Client,size_t Capacity>
class PendingClients {
  struct Slot { Client client;uint32_t since=0;bool used=false; } slots[Capacity];
  size_t cursor=0;
  void clear(Slot& slot){slot.client.stop();slot.client=Client();slot.used=false;}
 public:
  static_assert(Capacity>0,"Pending connection capacity must be positive");
  void expire(uint32_t now){
    for(auto& slot:slots)if(slot.used){
      if(!slot.client.connected()||(!slot.client.available()&&uint32_t(now-slot.since)>=5000))clear(slot);
    }
  }
  template<class Accept>
  void poll(Accept accept,uint32_t now){
    expire(now);
    // Fixed work per call; never spin accepting an unlimited request stream.
    for(size_t n=0;n<Capacity;++n){
      size_t empty=Capacity;
      for(size_t i=0;i<Capacity;++i)if(!slots[i].used){empty=i;break;}
      if(empty==Capacity)return;
      Client client=accept();if(!client)return;
      slots[empty].client=client;slots[empty].since=now;slots[empty].used=true;
    }
  }
  bool takeReady(Client& client){
    for(size_t n=0;n<Capacity;++n){
      size_t i=(cursor+n)%Capacity;auto& slot=slots[i];
      if(slot.used&&slot.client.available()>0){
        client=slot.client;slot.client=Client();slot.used=false;
        cursor=(i+1)%Capacity;return true;
      }
    }
    return false;
  }
  void stop(){for(auto& slot:slots)if(slot.used)clear(slot);}
};
