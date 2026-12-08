#include <assert.h>
#include <string.h>
#include <vector>
#include "../src/cooperative_file.h"
static unsigned yields=0;
static void progress(){++yields;}
struct Source {
  size_t left;bool truncate=false;
  size_t read(uint8_t* data,size_t wanted){
    if(truncate&&left<1024)return 0;
    size_t n=left<wanted?left:wanted;
    if(n>137)n=137; // Legal short file reads must not truncate the response.
    memset(data,0x5a,n);left-=n;return n;
  }
};
int main(){
  Source file{2*1024*1024};size_t sent=0;
  auto output=[&](const uint8_t* data,size_t n){assert(n<=512);for(size_t i=0;i<n;++i)assert(data[i]==0x5a);sent+=n;return n;};
  assert(CooperativeFile::send(file,2*1024*1024,output,progress));
  assert(sent==2*1024*1024&&yields>4096);
  Source shortFile{2048,true};assert(!CooperativeFile::send(shortFile,2048,output,progress));
  Source disconnected{2048};auto shortWrite=[](const uint8_t*,size_t n){return n-1;};
  assert(!CooperativeFile::send(disconnected,2048,shortWrite,progress));
  Source empty{0};assert(CooperativeFile::send(empty,0,output,progress));
}
