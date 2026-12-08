#include <cassert>
#include <algorithm>
#include <memory>
#include <string>
#include "../src/reply_streams.h"
struct File {std::string data;size_t pos=0;size_t read(uint8_t* out,size_t size){size=std::min(size,data.size()-pos);for(size_t i=0;i<size;++i)out[i]=data[pos++];return size;}void close(){} };
struct State{std::string out;int limit=0;bool closed=false;};struct Client{std::shared_ptr<State> s=std::make_shared<State>();void stop(){s->closed=true;}};
int main(){ReplyStreams<Client,File,2,4> q;Client slow,fast,bad;fast.s->limit=3;File f{"hello.world"};auto send=[](Client& c,const uint8_t* buf,size_t n){int m=std::min<int>(n,c.s->limit);if(m>0)c.s->out.append((const char*)buf,m);return m;};assert(q.add(slow,f,11,1,0xfffffff0));assert(q.add(fast,f,11,2,0xfffffff0));assert(q.full()&&!q.add(bad,f,11,3,0));for(unsigned t=0;t<10;t++)q.step(0xfffffff0+t,send);assert(q.reading(1)&&!q.reading(2)&&fast.s->out==f.data&&fast.s->closed);assert(slow.s->out.empty());q.step(uint32_t(0xfffffff0u+3000u),send);assert(!q.reading(1)&&slow.s->closed);assert(q.add(bad,File{"short"},8,5,8000));bad.s->limit=4;q.step(8001,send);assert(bad.s->closed&&bad.s->out=="shor"&&!q.reading(5));Client failed;failed.s->limit=-1;assert(q.add(failed,f,11,7,9000));q.step(9001,send);assert(failed.s->closed&&failed.s->out.empty());}
