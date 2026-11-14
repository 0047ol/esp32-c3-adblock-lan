#pragma once
#include <WebServer.h>
#include <detail/RequestHandler.h>

// The pinned Arduino WebServer offers a raw callback before body allocation.
// Reject oversized JSON at RAW_START; keep at most the allowed body in heap.
class BoundedHttp : public RequestHandler {
  WebServer& server;const char* prefix;size_t limit;bool (*authorize)();void (*callback)(const String&);
  String body;bool accepted=false,responded=false;size_t expected=0;
 public:
  BoundedHttp(WebServer& web,const char* path,size_t max,bool (*auth)(),void (*handler)(const String&)):
    server(web),prefix(path),limit(max),authorize(auth),callback(handler){}
  bool canHandle(HTTPMethod,String uri) override{return uri==prefix||uri.startsWith(String(prefix)+"/");}
  bool canRaw(String) override{return true;}
  void raw(WebServer&,String,HTTPRaw& raw) override{
    if(raw.status==RAW_START){
      body=String();accepted=false;responded=false;expected=0;
      if(!authorize()){responded=true;server.client().stop();return;}
      String length=server.header("Content-Length");bool valid=length.length()>0||server.method()==HTTP_DELETE;
      for(char c:length){if(c<'0'||c>'9'||expected>limit/10){valid=false;break;}expected=expected*10+c-'0';if(expected>limit){valid=false;break;}}
      if(!valid){server.send(413,"text/plain; charset=utf-8","请求内容过大或长度无效。");responded=true;server.client().stop();return;}
      String type=server.header("Content-Type");
      int parameter=type.indexOf(';');if(parameter>=0)type=type.substring(0,parameter);type.trim();type.toLowerCase();
      if(expected && type!="application/json" && type!="text/plain"){server.send(415,"text/plain","unsupported_content_type");responded=true;server.client().stop();return;}
      if(expected&&!body.reserve(expected)){server.send(503,"text/plain","insufficient_heap");responded=true;server.client().stop();return;}
      accepted=true;
      // The pinned framework otherwise asks for a full raw buffer, including
      // after the last short chunk, and waits for its 5 s socket timeout.
      // Consume exactly Content-Length here and mark those bytes as consumed.
      auto client=server.client();
      while(body.length()<expected){
        size_t wanted=expected-body.length();if(wanted>sizeof(raw.buf))wanted=sizeof(raw.buf);
        size_t n=client.readBytes(raw.buf,wanted);raw.totalSize+=n;
        if(n!=wanted||!body.concat((const char*)raw.buf,n)){
          accepted=false;responded=true;raw.totalSize=expected;
          server.send(n==wanted?503:400,"text/plain",n==wanted?"insufficient_heap":"incomplete_body");client.stop();return;
        }
      }
    }else if(raw.status==RAW_WRITE&&accepted){
      if(body.length()+raw.currentSize>expected||!body.concat((const char*)raw.buf,raw.currentSize)){accepted=false;server.client().stop();}
    }else if(raw.status==RAW_ABORTED){body=String();accepted=false;}
  }
  bool handle(WebServer&,HTTPMethod method,String) override{
    if(method==HTTP_GET||method==HTTP_OPTIONS){callback(String());return true;}
    if(responded){responded=false;body=String();return true;}
    if(!accepted||body.length()!=expected){server.send(400,"text/plain","invalid_body");body=String();return true;}
    if(!authorize()){body=String();return true;}callback(body);body=String();accepted=false;return true;
  }
};
