#include <cassert>
#include <iostream>
#include <WebServer.h>
#define PROGMEM
#include "login_page.h"
static const unsigned char PAGE_GZ[]={1};
static const char* WEB_USER="test-admin";
static const char* WEB_PASS="test-only-password";
static uint64_t clockMicros=0;
static uint64_t esp_timer_get_time(){return clockMicros;}
static uint32_t esp_random(){static uint32_t n=0;return ++n;}
struct SessionServer:WebServer{
  bool hasArg(const char* key){return args.count(key);}
  void send_P(int code,const char*,const char* value,size_t size){status=code;response=std::string(value,size);}
};
static SessionServer web;
#include "sessions-under-test.h"

int main(){
  web.authenticated=false;
  web.headers["Cookie"]="c3sid=00000001000000020000000300000004";
  assert(!hasReadAccess());assert(!serveDashboard());
  assert(web.response.value.find("sessionStorage")!=std::string::npos);
  web.verb=HTTP_POST;web.args["password"]="wrong";
  handleLogin();assert(web.status==401);assert(!hasReadAccess());
  web.args["password"]=WEB_PASS;handleLogin();assert(web.status==200);
  assert(web.output["Set-Cookie"].find("Max-Age=0")!=std::string::npos);
  std::string first=webSessions[0].token;
  assert(first.size()==32);assert(web.response.value.find(first)!=std::string::npos);
  assert(web.response.value.find(WEB_PASS)==std::string::npos);
  assert(!hasReadAccess()); // Cookie alone never authenticates.
  web.headers["X-C3-Session"]=first;
  assert(hasReadAccess());assert(serveDashboard());assert(web.output["X-C3-Dashboard"]=="1");
  clockMicros=1000000;assert(hasReadAccess());assert(webSessions[0].expires==1000+WEB_SESSION_MS);
  web.headers["X-C3-Session"]=first.substr(1);assert(!hasReadAccess());
  web.headers["X-C3-Session"]=std::string(32,'f');assert(!hasReadAccess());
  web.headers["X-C3-Session"]=first;handleLogout();assert(web.status==403);assert(hasReadAccess());
  web.headers["X-Requested-With"]="c3-adblock";
  handleLogin();std::string second=webSessions[1].token;
  handleLogout();assert(web.status==200);assert(!hasReadAccess());
  web.headers["X-C3-Session"]=second;assert(hasReadAccess()); // Other tab stays logged in.
  clockMicros=(webSessions[1].expires+1)*1000;assert(!hasReadAccess());
  web.authenticated=true;assert(hasReadAccess());web.authenticated=false;
  for(unsigned i=0;i<WEB_SESSION_COUNT+1;++i)handleLogin();
  assert(nextWebSession==WEB_SESSION_COUNT+3);
  std::cout<<"PASS actual handlers: password login, legacy-cookie rejection, protected dashboard, tab token, idle expiry, scoped logout, CSRF and Basic compatibility\n";
}
