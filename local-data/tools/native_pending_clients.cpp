#include <cassert>
#include <cstdio>
#include <deque>
#include <memory>
#include "../src/pending_clients.h"

struct State {unsigned id;int bytes=0;bool live=true;};
struct Client {
  std::shared_ptr<State> state;
  Client()=default;
  Client(unsigned id,int bytes):state(std::make_shared<State>(State{id,bytes,true})){}
  explicit operator bool()const{return state&&state->live;}
  bool connected(){return bool(*this);}
  int available(){return connected()?state->bytes:0;}
  void stop(){if(state)state->live=false;state.reset();}
};
int main(){
  PendingClients<Client,3> pending;std::deque<Client> input;
  auto accept=[&](){if(input.empty())return Client();auto next=input.front();input.pop_front();return next;};
  Client silent(1,0),ready(2,100),third(3,50),excess(4,1),next;
  input={silent,ready,third,excess};pending.poll(accept,100);
  assert(input.size()==1); // Bound accepts, no excess connection consumed or closed.
  assert(pending.takeReady(next)&&next.state->id==2&&next.state->bytes==100);
  assert(pending.takeReady(next)&&next.state->id==3&&next.state->bytes==50);
  assert(!pending.takeReady(next)&&silent.connected());
  pending.poll(accept,200);assert(input.empty());
  assert(pending.takeReady(next)&&next.state->id==4);
  pending.expire(5099);assert(silent.connected());
  pending.expire(5100);assert(!silent.connected());
  Client delayed(5,0);input.push_back(delayed);pending.poll(accept,6000);
  delayed.state->bytes=99;
  pending.expire(12000); // An already buffered request is not dropped for idle time.
  assert(pending.takeReady(next)&&next.state->id==5&&next.state->bytes==99);
  Client dropped(6,0);input.push_back(dropped);pending.poll(accept,13000);
  dropped.state->live=false;pending.expire(13001);assert(!pending.takeReady(next));
  Client wrap(7,0);input.push_back(wrap);pending.poll(accept,0xffffff00);
  pending.expire(uint32_t(0xffffff00u+4999));assert(wrap.connected());
  pending.expire(uint32_t(0xffffff00u+5000));assert(!wrap.connected());
  Client stopped(8,20);input.push_back(stopped);pending.poll(accept,10000);
  pending.stop();assert(!stopped.connected()&&!pending.takeReady(next));
  puts("PASS pending sockets: ready bypasses silent, bounded accepts, byte preservation, idle expiry, disconnect, rollover, explicit stop");
}
