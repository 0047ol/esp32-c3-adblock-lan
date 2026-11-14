#pragma once
#include <stddef.h>
#include <stdint.h>

namespace LanJson {
// Shared allocation-free grammar; preserve original bytes, limit nesting to 12.
class JsonSyntax {
  struct Memory {
    const char* text;size_t length,position=0;
    Memory(const char* p,size_t n):text(p),length(n){}
    bool available(){return position<length;}
    char peek(){return available()?text[position]:'\0';}
    char take(){return available()?text[position++]:'\0';}
    bool ended(){return position==length;}
  };
  template<class Reader> struct Buffered {
    Reader& reader;size_t remaining,used=0,position=0;uint8_t buffer[256];bool good=true;
    Buffered(Reader& r,size_t n):reader(r),remaining(n){}
    bool available(){
      if(position<used)return true;
      if(!good||!remaining)return false;
      size_t wanted=remaining<sizeof(buffer)?remaining:sizeof(buffer);
      used=reader.read(buffer,wanted);position=0;
      if(!used||used>wanted){good=false;return false;}
      remaining-=used;return true;
    }
    char peek(){return available()?(char)buffer[position]:'\0';}
    char take(){return available()?(char)buffer[position++]:'\0';}
    bool ended(){return good&&!available()&&!remaining;}
  };
  template<class Source> class Parser {
    Source& source;
    char peek(){return source.peek();}
    bool eat(char c){if(!source.available()||peek()!=c)return false;source.take();return true;}
    static bool digit(char c){return c>='0'&&c<='9';}
    void space(){while(source.available()){char c=peek();if(c!=' '&&c!='\t'&&c!='\n'&&c!='\r')break;source.take();}}
    bool literal(const char* word){for(;*word;++word)if(!eat(*word))return false;return true;}
    bool string(){
      if(!eat('"'))return false;
      while(source.available()){
        uint8_t c=(uint8_t)source.take();
        if(c=='"')return true;
        if(c<0x20)return false;
        if(c=='\\'){
          if(!source.available())return false;
          c=(uint8_t)source.take();
          if(c=='u'){
            for(unsigned i=0;i<4;++i){if(!source.available())return false;char h=source.take();if(!digit(h)&&!(h>='a'&&h<='f')&&!(h>='A'&&h<='F'))return false;}
          }else if(c!='"'&&c!='\\'&&c!='/'&&c!='b'&&c!='f'&&c!='n'&&c!='r'&&c!='t')return false;
        }else if(c>=0x80){
          int extra=c>=0xc2&&c<=0xdf?1:c>=0xe0&&c<=0xef?2:c>=0xf0&&c<=0xf4?3:-1;
          if(extra<0||!source.available())return false;
          uint8_t next=(uint8_t)peek();
          if((c==0xe0&&next<0xa0)||(c==0xed&&next>=0xa0)||(c==0xf0&&next<0x90)||(c==0xf4&&next>=0x90))return false;
          while(extra--){if(!source.available()||((uint8_t)source.take()&0xc0)!=0x80)return false;}
        }
      }return false;
    }
    bool number(){
      eat('-');if(!eat('0')){if(peek()<'1'||peek()>'9')return false;while(digit(peek()))source.take();}
      if(eat('.')){if(!digit(peek()))return false;while(digit(peek()))source.take();}
      if(eat('e')||eat('E')){if(!eat('+'))eat('-');if(!digit(peek()))return false;while(digit(peek()))source.take();}
      return true;
    }
    bool container(bool object,unsigned depth){
      if(depth>=12)return false;
      source.take();space();char close=object?'}':']';if(eat(close))return true;
      do{space();if(object){if(!string())return false;space();if(!eat(':'))return false;}if(!value(depth+1))return false;space();if(eat(close))return true;}while(eat(','));
      return false;
    }
    bool value(unsigned depth){
      space();switch(peek()){
        case '{':return container(true,depth);case '[':return container(false,depth);case '"':return string();
        case 't':return literal("true");case 'f':return literal("false");case 'n':return literal("null");default:return number();
      }
    }
   public:
    explicit Parser(Source& input):source(input){}
    bool valid(){space();if(peek()!='{'&&peek()!='[')return false;if(!value(0))return false;space();return source.ended();}
  };
 public:
  static bool valid(const char* data,size_t size){Memory source(data,size);return Parser<Memory>(source).valid();}
  template<class Reader> static bool validStream(Reader& reader,size_t size){Buffered<Reader> source(reader,size);return Parser<Buffered<Reader>>(source).valid();}
};
}
