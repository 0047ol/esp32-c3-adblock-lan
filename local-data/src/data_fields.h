#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "json_syntax.h"

// Small flat metadata objects only; no JSON tree or additional dependency.
namespace DataFields {
struct Values { char name[97]={}, slug[33]={}; bool enabled=false; unsigned fields=0; };
struct Source { char url[1025]={},key[129]={}; uint32_t seconds=86400; uint8_t mode=0; bool keyProvided=false,clearKey=false; };
static bool url(const char* value){
  size_t n=strlen(value);if(!n)return true;
  size_t start=!strncmp(value,"http://",7)?7:!strncmp(value,"https://",8)?8:0;
  if(!start||n>1024||n<=start||value[start]=='/'||value[start]=='?'||value[start]=='#')return false;
  for(size_t i=0;i<n;++i)if((uint8_t)value[i]<=32||(uint8_t)value[i]==127)return false;
  return true;
}
static bool slug(const char* s) {
  size_t n=strlen(s); if (!n || n>32 || (!(s[0]>='a'&&s[0]<='z') && !(s[0]>='0'&&s[0]<='9'))) return false;
  for (size_t i=0;i<n;++i) if (!(s[i]>='a'&&s[i]<='z') && !(s[i]>='0'&&s[i]<='9') && s[i]!='-' && s[i]!='_') return false;
  return true;
}
static bool label(const char* s,bool empty=false) {
  size_t n=strlen(s),chars=0;if(n>96 || (!n&&!empty)||(n&&(s[0]==' '||s[n-1]==' ')))return false;
  for(size_t i=0;i<n;++i){unsigned char c=s[i];if(c<32||c==127)return false;++chars;
    if(c<128)continue;
    int extra=c>=0xc2&&c<=0xdf?1:c>=0xe0&&c<=0xef?2:c>=0xf0&&c<=0xf4?3:-1;
    if(extra<0||i+(size_t)extra>=n)return false;unsigned char next=s[i+1];
    if((c==0xe0&&next<0xa0)||(c==0xed&&next>=0xa0)||(c==0xf0&&next<0x90)||(c==0xf4&&next>=0x90))return false;
    while(extra--)if(((unsigned char)s[++i]&192)!=128)return false;
  }
  return chars<=24;
}
class Parser {
  const char* s;size_t n,p=0;
  void ws(){while(p<n&&(s[p]==' '||s[p]=='\n'||s[p]=='\r'||s[p]=='\t'))++p;}
  bool eat(char c){ws();if(p>=n||s[p]!=c)return false;++p;return true;}
  int hex(){if(p>=n)return -1;char c=s[p++];return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
  bool unicode(uint32_t& v){v=0;for(int i=0;i<4;++i){int h=hex();if(h<0)return false;v=v*16+h;}return true;}
  bool string(char* out,size_t cap){
    if(!eat('"'))return false;size_t used=0;
    while(p<n){uint32_t c=(uint8_t)s[p++];if(c=='"'){out[used]=0;return true;}
      if(c=='\\'){if(p>=n)return false;c=(uint8_t)s[p++];
        if(c=='u'){if(!unicode(c))return false;if(c>=0xd800&&c<=0xdbff){if(p+2>n||s[p++]!='\\'||s[p++]!='u')return false;uint32_t lo;if(!unicode(lo)||lo<0xdc00||lo>0xdfff)return false;c=0x10000+((c-0xd800)<<10)+(lo-0xdc00);}else if(c>=0xdc00&&c<=0xdfff)return false;}
        else if(c!='"'&&c!='\\'&&c!='/')return false;
      }else{if(c<32)return false;if(used+1>=cap)return false;out[used++]=(char)c;continue;}
      if(c<32||c==127)return false;
      char bytes[4];size_t count=0;
      if(c<128)bytes[count++]=(char)c;
      else if(c<0x800){bytes[count++]=0xc0|(c>>6);bytes[count++]=0x80|(c&63);}
      else if(c<0x10000){bytes[count++]=0xe0|(c>>12);bytes[count++]=0x80|((c>>6)&63);bytes[count++]=0x80|(c&63);}
      else{bytes[count++]=0xf0|(c>>18);bytes[count++]=0x80|((c>>12)&63);bytes[count++]=0x80|((c>>6)&63);bytes[count++]=0x80|(c&63);}
      if(used+count>=cap)return false;memcpy(out+used,bytes,count);used+=count;
    }return false;
  }
 public:
  Parser(const char* data,size_t len):s(data),n(len){}
  bool readSource(Source& out){
    if(!LanJson::JsonSyntax::valid(s,n)||!eat('{'))return false;
    unsigned fields=0;bool explicitMode=false;
    do{
      char key[16];if(!string(key,sizeof(key))||!eat(':'))return false;unsigned flag=0;
      if(!strcmp(key,"url")){flag=1;if(!string(out.url,sizeof(out.url))||!url(out.url))return false;}
      else if(!strcmp(key,"seconds")){
        flag=2;ws();size_t start=p;uint32_t value=0;
        while(p<n&&s[p]>='0'&&s[p]<='9'){if(value>259200)return false;value=value*10+s[p++]-'0';}
        if(p==start||!value||value>2592000)return false;out.seconds=value;
      }else if(!strcmp(key,"mode")){flag=4;char mode[12];if(!string(mode,sizeof(mode)))return false;explicitMode=true;if(!strcmp(mode,"manual"))out.mode=0;else if(!strcmp(mode,"remote"))out.mode=1;else if(!strcmp(mode,"post"))out.mode=2;else return false;}
      else if(!strcmp(key,"key")){flag=8;out.keyProvided=true;if(!string(out.key,sizeof(out.key)))return false;for(const uint8_t* c=(const uint8_t*)out.key;*c;++c)if(*c<33||*c>126)return false;}
      else if(!strcmp(key,"clearKey")){flag=16;ws();if(p+4<=n&&!memcmp(s+p,"true",4)){out.clearKey=true;p+=4;}else if(p+5<=n&&!memcmp(s+p,"false",5)){out.clearKey=false;p+=5;}else return false;}else return false;
      if(fields&flag)return false;fields|=flag;
      ws();if(p<n&&s[p]=='}'){++p;ws();if(p!=n||(fields&3)!=3)return false;if(!explicitMode)out.mode=out.url[0]?1:0;return out.mode!=1||out.url[0];}
      if(!eat(','))return false;
    }while(p<n);return false;
  }
  bool read(Values& out){
    if(!LanJson::JsonSyntax::valid(s,n)||!eat('{'))return false;
    do{char key[16];if(!string(key,sizeof(key))||!eat(':'))return false;unsigned flag=0;
      if(!strcmp(key,"name")){flag=1;if(!string(out.name,sizeof(out.name)))return false;}
      else if(!strcmp(key,"slug")){flag=2;if(!string(out.slug,sizeof(out.slug)))return false;}
      else if(!strcmp(key,"enabled")){flag=4;ws();if(p+4<=n&&!memcmp(s+p,"true",4)){out.enabled=true;p+=4;}else if(p+5<=n&&!memcmp(s+p,"false",5)){out.enabled=false;p+=5;}else return false;}
      else return false;
      if(out.fields&flag)return false;out.fields|=flag;
      ws();if(p<n&&s[p]=='}'){++p;ws();return p==n;}if(!eat(','))return false;
    }while(p<n);return false;
  }
};
}
