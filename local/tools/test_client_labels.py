"""Exercise the actual client label handlers with host filesystem faults."""
from pathlib import Path
import subprocess
import tempfile
import unittest


class ClientLabelTests(unittest.TestCase):
    def test_persistence_and_identity(self):
        root=Path(__file__).resolve().parents[1]
        handlers=(root/'src/web_controls.h').read_text(encoding='utf8').split('static bool normalizedMember')[0]
        preamble=r'''
#include <cassert>
#include <iostream>
#include <WebServer.h>
struct IPAddress {
 uint32_t value=0;
 bool fromString(const String& s){unsigned a,b,c,d;char extra;int n=sscanf(s.c_str(),"%u.%u.%u.%u%c",&a,&b,&c,&d,&extra);if(n!=4||a>255||b>255||c>255||d>255)return false;value=a|(b<<8)|(c<<16)|(d<<24);return true;}
 operator uint32_t()const{return value;}
};
struct Dev{uint32_t ip;uint8_t mac[6]={};bool labelLoaded=false;String label;};
static Dev clients[3];static int numClients=3;static WebServer web;
static uint8_t arp[3][6]={};
static void getMac(uint32_t ip,uint8_t* out){memset(out,0,6);for(int i=0;i<numClients;++i)if(clients[i].ip==ip)memcpy(out,arp[i],6);}
static bool requireAuth(){if(!web.authenticated){web.send(401);return false;}return true;}
'''
        checks=r'''
int main(){
 IPAddress ip;assert(ip.fromString("192.0.2.10"));clients[0].ip=ip;
 assert(ip.fromString("192.0.2.11"));clients[1].ip=ip;assert(ip.fromString("192.0.2.12"));clients[2].ip=ip;
 clients[0].mac[5]=arp[0][5]=10;
 web.headers["X-Client-IP"]="192.0.2.10";handleClientLabel("{\"name\":\"Living room\"}");assert(web.status==200&&clients[0].label=="Living room");
 clients[0].label="";clients[0].labelLoaded=false;refreshLabels();assert(clients[0].label=="Living room");
 assert(ip.fromString("192.0.2.99"));clients[0].ip=ip;clients[0].label="";clients[0].labelLoaded=false;refreshLabels();assert(clients[0].label=="Living room");
 web.headers["X-Client-IP"]="192.0.2.11";handleClientLabel("{\"name\":\"Unknown MAC\"}");assert(web.status==200&&clients[1].label=="Unknown MAC");
 arp[1][5]=11;refreshLabels();assert(clients[1].label=="Unknown MAC");
 handleClientLabel("{\"name\":\"Known MAC\"}");assert(web.status==200&&clients[1].label=="Known MAC");
 assert(LittleFS.files["/client-names.cfg"].find(clientIpKey(clients[1]).value)==std::string::npos);
 auto original=LittleFS.files;LittleFS.failRename=true;handleClientLabel("{\"name\":\"Failed\"}");assert(web.status==507&&LittleFS.files==original&&clients[1].label=="Known MAC");LittleFS.failRename=false;
 handleClientLabel("{\"name\":\"\"}");assert(web.status==200&&clients[1].label=="");
 web.headers["X-Client-IP"]="192.0.2.99";web.authenticated=false;handleClientLabel("{\"name\":\"Unauthorized\"}");assert(web.status==401);web.authenticated=true;
 original=LittleFS.files;handleClientLabel("{\"name\":\"abcdefghijklmnopqrstuvwxyz\"}");assert(web.status==400&&LittleFS.files==original);
 LittleFS.files["/client-names.cfg"]+="corrupt\n";original=LittleFS.files;clients[0].labelLoaded=false;refreshLabels();assert(clients[0].label=="Living room");handleClientLabel("{\"name\":\"Overwrite\"}");assert(web.status==503&&LittleFS.files==original);
 std::cout<<"PASS actual client labels: save/clear/reload, MAC identity after IP change, unknown-to-known MAC, auth, limits, failed/corrupt storage preserves original\n";
}
'''
        with tempfile.TemporaryDirectory() as folder:
            source=Path(folder)/'labels.cpp';binary=Path(folder)/'labels.exe'
            source.write_text(preamble+'\n'+handlers+'\n'+checks,encoding='utf8')
            result=subprocess.run(['g++','-std=c++11','-O2','-I',str(root/'tools/host'),'-I',str(root/'src'),str(source),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            result=subprocess.run([str(binary)],capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stdout+result.stderr)
            print(result.stdout,end='')


if __name__=='__main__':unittest.main()
