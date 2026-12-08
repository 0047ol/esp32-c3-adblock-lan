#pragma once
#include "LittleFS.h"
#include <functional>
enum HTTPMethod{HTTP_GET,HTTP_POST,HTTP_PUT,HTTP_PATCH,HTTP_DELETE,HTTP_OPTIONS};
static const size_t CONTENT_LENGTH_UNKNOWN=size_t(-1);
static const size_t CONTENT_LENGTH_NOT_SET=size_t(-2);
enum HTTPRawStatus{RAW_START,RAW_WRITE,RAW_END,RAW_ABORTED};
struct HTTPRaw{HTTPRawStatus status;uint8_t buf[1024]={};size_t currentSize=0,totalSize=0;};
class WebServer;
class RequestHandler {
 public:
  virtual ~RequestHandler(){}virtual bool canHandle(HTTPMethod,String){return false;}
  virtual bool canRaw(String){return false;}virtual void raw(WebServer&,String,HTTPRaw&){}
  virtual bool handle(WebServer&,HTTPMethod,String){return false;}
};
class WebServer {
 public:
  HTTPMethod verb=HTTP_GET;String route;int status=0;String response;
  bool authenticated=true,csrf=true,stopped=false;std::map<std::string,std::string> headers,output,args;
  std::string incoming;size_t readPosition=0;std::vector<size_t> readSizes;
  size_t contentLength=0,maxChunk=0,chunks=0,maxClientWrite=size_t(-1);
  std::vector<std::unique_ptr<RequestHandler>> handlers;
  bool authenticate(const char*,const char*){return authenticated;}
  void requestAuthentication(){send(401);}HTTPMethod method(){return verb;}String uri(){return route;}
  bool hasHeader(const char* key){return headers.count(key);}String header(const char* key){return headers[key];}
  String arg(const char* key){return args[key];}
  void sendHeader(const char* key,const String& value){output[key]=value.value;}
  void send(int code,const char* ="",const String& value=""){status=code;response=value;}
  void setContentLength(size_t n){contentLength=n;}
  void sendContent(const char* data,size_t n){response.value.append(data,n);maxChunk=std::max(maxChunk,n);++chunks;}
  void sendContent(const char* data){sendContent(data,strlen(data));}
  void streamFile(File& f,const char*){send(200,"",f.fs->files[f.filename]);}
  void addHandler(RequestHandler* handler){handlers.emplace_back(handler);}
  void on(const char*,HTTPMethod,std::function<void()>){ }
  struct Client{
    WebServer& server;void stop(){server.stopped=true;}
    int available(){return (int)(server.incoming.size()-server.readPosition);}
    bool connected(){return !server.stopped&&available()>0;}
    int read(uint8_t* buf,size_t size){return (int)readBytes(buf,size);}
    size_t write(const uint8_t* data,size_t size){size_t n=std::min(size,server.maxClientWrite);server.sendContent((const char*)data,n);return n;}
    size_t readBytes(uint8_t* buf,size_t size){server.readSizes.push_back(size);size_t n=std::min(size,server.incoming.size()-server.readPosition);memcpy(buf,server.incoming.data()+server.readPosition,n);server.readPosition+=n;return n;}
  };
  Client client(){return Client{*this};}
};
