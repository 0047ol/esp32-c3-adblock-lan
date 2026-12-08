#pragma once
#include <Arduino.h>
#include <LittleFS.h>
#include <MD5Builder.h>

namespace LanJson {
struct DoctorReport { uint32_t id=0;char pathTag[35]={},doctorsTag[35]={}; };
template<class Input>
class ReportReader {
  Input& file;size_t left,total,used=0,pos=0,base,consumed=0;uint8_t buffer[256];bool good=true;void(*progress)()=nullptr;
 public:
  ReportReader(Input& input,size_t length,size_t offset=0,void(*idle)()=nullptr):file(input),left(length),total(length),base(offset),progress(idle){}
  bool available(){if(pos<used)return true;if(!good||!left)return false;size_t n=left<sizeof(buffer)?left:sizeof(buffer);used=file.read(buffer,n);pos=0;if(!used||used>n){good=false;return false;}left-=used;if(progress)progress();return true;}
  char peek(){return available()?(char)buffer[pos]:0;}
  char take(){if(!available())return 0;++consumed;return (char)buffer[pos++];}
  size_t position()const{return base+consumed;}
  bool ended(){return good&&consumed==total;}
  bool space(){while(available()&&(peek()==' '||peek()=='\t'||peek()=='\r'||peek()=='\n'))take();return good;}
  bool eat(char c){space();if(!available()||take()!=c)return false;return true;}
  bool string(char* out,size_t cap){
    if(!eat('"'))return false;size_t n=0;
    while(available()){uint32_t c=(uint8_t)take();if(c=='"'){out[n]=0;return true;}bool escaped=false;
      if(c=='\\'){if(!available())return false;c=(uint8_t)take();if(c=='u'){escaped=true;c=0;for(unsigned i=0;i<4;++i){if(!available())return false;char h=take();unsigned v=h>='0'&&h<='9'?h-'0':h>='a'&&h<='f'?h-'a'+10:h>='A'&&h<='F'?h-'A'+10:16;if(v>15)return false;c=(c<<4)|v;}if(c>=0xd800&&c<=0xdbff){if(take()!='\\'||take()!='u')return false;uint32_t lo=0;for(unsigned i=0;i<4;++i){if(!available())return false;char h=take();unsigned v=h>='0'&&h<='9'?h-'0':h>='a'&&h<='f'?h-'a'+10:h>='A'&&h<='F'?h-'A'+10:16;if(v>15)return false;lo=(lo<<4)|v;}if(lo<0xdc00||lo>0xdfff)return false;c=0x10000+((c-0xd800)<<10)+(lo-0xdc00);}else if(c>=0xdc00&&c<=0xdfff)return false;}else if(c=='"'||c=='\\'||c=='/'){}else if(c=='b')c='\b';else if(c=='f')c='\f';else if(c=='n')c='\n';else if(c=='r')c='\r';else if(c=='t')c='\t';else return false;}
      if(c<0x20||c==0x7f)return false;uint8_t bytes[4];size_t count=0;
      if(c>=0x80&&!escaped){bytes[count++]=c;int extra=c>=0xc2&&c<=0xdf?1:c>=0xe0&&c<=0xef?2:c>=0xf0&&c<=0xf4?3:-1;if(extra<0)return false;for(int i=0;i<extra;++i){if(!available())return false;uint8_t b=(uint8_t)take();if((b&0xc0)!=0x80||(i==0&&((c==0xe0&&b<0xa0)||(c==0xed&&b>=0xa0)||(c==0xf0&&b<0x90)||(c==0xf4&&b>=0x90))))return false;bytes[count++]=b;}}
      else if(c<0x80)bytes[count++]=c;else if(c<0x800){bytes[count++]=0xc0|(c>>6);bytes[count++]=0x80|(c&63);}else if(c<0x10000){bytes[count++]=0xe0|(c>>12);bytes[count++]=0x80|((c>>6)&63);bytes[count++]=0x80|(c&63);}else{bytes[count++]=0xf0|(c>>18);bytes[count++]=0x80|((c>>12)&63);bytes[count++]=0x80|((c>>6)&63);bytes[count++]=0x80|(c&63);}if(n+count>=cap)return false;memcpy(out+n,bytes,count);n+=count;
    }return false;
  }
  bool parseObject(DoctorReport& out){
    if(!eat('{'))return false;unsigned fields=0,doctorCount=0;MD5Builder doctors;doctors.begin();space();if(peek()=='}')return false;
    while(true){char key[16],value[1025];if(!string(key,sizeof(key))||!eat(':'))return false;unsigned flag=0;
      if(!strcmp(key,"id")){flag=1;space();if(!available()||peek()<'1'||peek()>'9')return false;uint32_t id=0;while(available()&&peek()>='0'&&peek()<='9'){uint8_t digit=take()-'0';if(id>(UINT32_MAX-digit)/10)return false;id=id*10+digit;}if(!id)return false;out.id=id;}
      else if(!strcmp(key,"path")){flag=2;if(!string(value,sizeof(value)))return false;size_t n=strlen(value);if(n<3||!((value[0]>='A'&&value[0]<='Z')||(value[0]>='a'&&value[0]<='z'))||value[1]!=':'||(value[2]!='\\'&&value[2]!='/'))return false;MD5Builder pathHash;pathHash.begin();pathHash.add((uint8_t*)value,n);pathHash.calculate();strlcpy(out.pathTag,("\""+pathHash.toString()+"\"").c_str(),sizeof(out.pathTag));}
      else if(!strcmp(key,"doctors")){flag=4;if(!eat('['))return false;space();if(peek()!=']')while(true){if(!string(value,sizeof(value))||!value[0]||++doctorCount>1024)return false;doctors.add((uint8_t*)value,strlen(value));uint8_t separator=0;doctors.add(&separator,1);space();if(peek()==']')break;if(!eat(','))return false;}if(!eat(']'))return false;doctors.calculate();strlcpy(out.doctorsTag,("\""+doctors.toString()+"\"").c_str(),sizeof(out.doctorsTag));}
      else return false;if(fields&flag)return false;fields|=flag;space();if(peek()=='}'){take();return fields==7;}if(!eat(','))return false;
    }
  }
};
template<class Input>
inline bool parseDoctorReport(Input& file,size_t start,size_t length,DoctorReport& out,void(*progress)()=nullptr){
  if(!file||start>file.size()||length>file.size()-start||!file.seek(start))return false;ReportReader<Input> reader(file,length,start,progress);if(!reader.parseObject(out))return false;reader.space();return reader.ended();
}
struct DoctorSpan { uint32_t id;uint32_t start,end; };
inline bool scanDoctorCatalog(File& file,DoctorSpan* spans,size_t capacity,size_t& count,void(*progress)()=nullptr){
  count=0;if(!file||!file.size()||!file.seek(0))return false;ReportReader<File> reader(file,file.size(),0,progress);if(!reader.eat('['))return false;reader.space();if(reader.peek()==']'){reader.take();reader.space();return reader.ended();}
  while(true){if(count>=capacity)return false;reader.space();size_t start=reader.position();DoctorReport value;if(!reader.parseObject(value))return false;size_t end=reader.position();for(size_t i=0;i<count;++i)if(spans[i].id==value.id)return false;spans[count].id=value.id;spans[count].start=start;spans[count].end=end;++count;reader.space();if(reader.peek()==']'){reader.take();reader.space();return reader.ended();}if(!reader.eat(','))return false;}
}
}
