// C3 AdBlock — DNS sinkhole + web dashboard for the ESP32-C3 (no PSRAM).
// Blocklist = sorted 40-bit FNV-1a hashes in flash, binary-searched.
// Dashboard at http://c3adblock.local : per-client stats, system info,
// ban clients, add custom block domains. All control state persisted to flash.

#include <Arduino.h>
#include <rom/rtc.h>
#include <math.h>
#include <WiFi.h>
#include <LittleFS.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <Update.h>            // firmware OTA
#include <HTTPClient.h>        // remote blocklist fetch
#include <WiFiClientSecure.h>  // https fetch
#include <ArduinoOTA.h>        // network firmware flashing (pio run over wifi)
#include <DNSServer.h>         // captive-portal catch-all DNS
#include <Preferences.h>       // NVS store for provisioned WiFi creds
#include <esp_partition.h>
#include <esp_timer.h>
#include <esp_system.h>
#include "lan_json.h"
#include "json_file.h"
#include "domain_rules.h"
#include "dns_protocol.h"
#include "dns_forwarder.h"
#include "blocklist_parser.h"
#include "blocklist_sort.h"
#include "hardware_load.h"
#include "text_storage.h"
#include "json_response.h"
#include "cooperative_web.h"
#include "cooperative_file.h"
#include "lwip/etharp.h"
#include "lwip/netif.h"
#include "lwip/sockets.h"
#include "portal_i18n.h"
#include "secrets.h"   // WIFI_SSID / WIFI_PASS — used only as a FALLBACK if no creds
                       // have been provisioned via the captive portal (copy secrets.example.h)

// ---- config ----
#ifndef UPSTREAM_PORT
#define UPSTREAM_PORT 53
#endif
// Public recursive DNS, not authoritative nameservers. Never add the LAN router
// automatically: its upstream may point back to this device and create a loop.
static const uint32_t upstreamIPs[] = {
#ifdef UPSTREAM_IP
  (uint32_t)IPAddress(UPSTREAM_IP), // optional build-time first choice
#endif
  (uint32_t)IPAddress(223,5,5,5),        // Alibaba
  (uint32_t)IPAddress(119,29,29,29),     // Tencent DNSPod
  (uint32_t)IPAddress(114,114,114,114),  // 114DNS
  (uint32_t)IPAddress(1,1,1,1),          // Cloudflare
  (uint32_t)IPAddress(8,8,8,8),          // Google
  (uint32_t)IPAddress(9,9,9,9),          // Quad9
  (uint32_t)IPAddress(223,6,6,6),        // Alibaba alternate
  (uint32_t)IPAddress(1,0,0,1),          // Cloudflare alternate
  (uint32_t)IPAddress(8,8,4,4),          // Google alternate
  (uint32_t)IPAddress(114,114,115,115),  // 114DNS alternate
};
static constexpr size_t UPSTREAM_COUNT = sizeof(upstreamIPs)/sizeof(upstreamIPs[0]);
static const uint16_t DNS_PORT = 53;
static const char* BLOCKLIST_PATH = "/blocklist.bin";
static const int HASH_BYTES = 5;
static const int INDEX_ENTRIES = 4096;   // 20 KB first-level flash index
static const int CACHE_SIZE = 256;       // must be power of 2
static const int MAX_RANGE = 256;        // max hashes per index bucket (fine up to ~1M hashes; flash holds far fewer)

// ---- globals ----
static int dnsSocket = -1, upstreamSocket = -1;
static void jsonProgress();
static bool networkChangePending();
static const char* networkHostname();
CooperativeWebServer web(80,jsonProgress);
File blocklist;
uint32_t numHashes = 0, totalBlocked = 0, totalAllowed = 0;
static constexpr size_t DNS_MAX_BYTES = 1536;
uint8_t buf[DNS_MAX_BYTES+1]; // Extra byte detects truncated/oversized UDP datagrams.

// first-level flash index (sorted sample hashes) + small direct-mapped cache
static uint8_t blIndex[INDEX_ENTRIES][HASH_BYTES];
static uint8_t cacheKey[CACHE_SIZE][HASH_BYTES];
static uint8_t cacheRes[CACHE_SIZE];
static uint8_t cacheValid[CACHE_SIZE];
static uint8_t rangeBuf[MAX_RANGE * HASH_BYTES];

struct Dev { uint32_t ip; uint8_t mac[6]; uint32_t blocked, allowed, lastSeen; bool banned, labelLoaded; String label; };
static const int MAX_CLIENTS = 96;
Dev clients[MAX_CLIENTS]; int numClients = 0;
static void refreshLabels();
static uint32_t publicVersion=1;

static const int MAX_CUSTOM = 200;
String customDom[MAX_CUSTOM]; int numCustom = 0;

static const int MAX_BAN = 32;
uint32_t bannedIP[MAX_BAN]; int numBanned = 0;
uint32_t allowedIP[MAX_BAN]; int numAllowed = 0;

// remote blocklist auto-update
String updateUrl = "";              // BIN, TXT/hosts or JSON HTTP/HTTPS source
String updateFormat = "auto", updateField = "";
uint32_t updateIntervalS = 86400;      // seconds; legacy integer hours migrate on load
uint32_t lastCheckMs = 0;
String updateStatus = "尚未更新";

// WiFi provisioning (captive portal)
Preferences prefs;
DNSServer   dnsPortal;
String      portalOpts;             // <option> list of scanned networks, built once at portal start

// blocking pause (Pi-hole-style "disable for a while")
bool     blockingOn = true;
uint32_t resumeAt   = 0;            // millis() to auto-resume; 0 = paused indefinitely / not paused

// ---------- hashing / matching ----------
static void buildFlashIndex() {
  memset(cacheValid, 0, sizeof(cacheValid));
  if (!blocklist || numHashes == 0) return;
  for (int i = 0; i < INDEX_ENTRIES; i++) {
    uint32_t pos = (uint32_t)((uint64_t)i * (numHashes - 1) / (INDEX_ENTRIES - 1));
    blocklist.seek((uint32_t)pos * HASH_BYTES);
    blocklist.read(blIndex[i], HASH_BYTES);
  }
}

static bool inFlash(uint64_t h) {
  if (numHashes == 0) return false;
  uint64_t first = BlocklistSort::unpack(blIndex[0]);
  uint64_t last  = BlocklistSort::unpack(blIndex[INDEX_ENTRIES - 1]);
  if (h < first || h > last) return false;

  int lo = 0, hi = INDEX_ENTRIES - 2, seg = 0;
  while (lo <= hi) {
    int mid = (lo + hi) >> 1;
    uint64_t midv = BlocklistSort::unpack(blIndex[mid]);
    if (midv < h) {
      seg = mid;
      lo = mid + 1;
    } else if (midv > h) {
      hi = mid - 1;
    } else {
      return true;
    }
  }

  uint32_t startPos = (uint32_t)((uint64_t)seg * (numHashes - 1) / (INDEX_ENTRIES - 1));
  uint32_t endPos   = (uint32_t)((uint64_t)(seg + 1) * (numHashes - 1) / (INDEX_ENTRIES - 1));
  if (endPos >= numHashes) endPos = numHashes - 1;
  uint32_t rangeCount = endPos - startPos + 1;
  if (rangeCount > (uint32_t)MAX_RANGE) rangeCount = MAX_RANGE;

  blocklist.seek((uint32_t)startPos * HASH_BYTES);
  blocklist.read(rangeBuf, (uint32_t)rangeCount * HASH_BYTES);

  for (uint32_t i = 0; i < rangeCount; i++) {
    uint64_t v = BlocklistSort::unpack(rangeBuf + i * HASH_BYTES);
    if (v == h) return true;
    if (v > h) break;
  }
  return false;
}

// Only flash results are cached: the flash list only changes via reopenBlocklist(), which
// rebuilds the index and clears the cache. Custom domains change at runtime, so they're
// checked uncached (a short linear scan) to avoid serving stale answers.
static bool isBlockedHash(uint64_t h) {
  uint32_t slot = h & (CACHE_SIZE - 1);
  if (cacheValid[slot]) {
    uint8_t want[HASH_BYTES]; BlocklistSort::pack(h, want);
    bool same = true;
    for (int k = 0; k < HASH_BYTES; k++) if (cacheKey[slot][k] != want[k]) { same = false; break; }
    if (same) return cacheRes[slot] != 0;
  }
  bool res = inFlash(h);
  cacheValid[slot] = 1;
  cacheRes[slot] = res ? 1 : 0;
  BlocklistSort::pack(h, cacheKey[slot]);
  return res;
}

static bool isBlocked(const char* domain) {
  for (int i = 0; i < numCustom; ++i)
    if (DomainRules::matches(domain, customDom[i].c_str())) return true;
  const char* p = domain;
  while (p && *p) {
    uint64_t h = BlocklistInput::hash(p, strlen(p));
    if (isBlockedHash(h) || (p != domain && isBlockedHash(BlocklistInput::hash(p,strlen(p),true)))) return true;
    const char* dot = strchr(p, '.'); if (!dot) break;
    const char* next = dot + 1; if (!strchr(next, '.')) break; p = next;
  }
  return false;
}

// ---------- persistence ----------
static bool number(const String& s, uint32_t max, uint32_t& out) {
  if (!s.length()) return false;
  uint32_t n = 0;
  for (char c : s) {
    if (c < '0' || c > '9' || n > max/10 || (n == max/10 && uint32_t(c-'0') > max%10)) return false;
    n = n*10 + c-'0';
  }
  out = n; return true;
}
static void loadCustom() {
  const int previousCount = numCustom;
  numCustom = 0;
  File f;
  if (LittleFS.exists("/custom.txt")) f = LittleFS.open("/custom.txt", "r");
  while (f && f.available() && numCustom < MAX_CUSTOM) {
    String l = f.readStringUntil('\n'); char normalized[256];
    if (!DomainRules::normalize(l.c_str(), l.length(), normalized)) continue;
    bool duplicate = false;
    for (int i = 0; i < numCustom; ++i) if (customDom[i] == normalized) duplicate = true;
    if (!duplicate) customDom[numCustom++] = normalized;
  }
  f.close();
  // Arduino String retains capacity for ""; nullptr releases removed slots.
  for (int i = numCustom; i < previousCount; ++i) customDom[i] = static_cast<const char*>(nullptr);
}
static bool isBannedIP(uint32_t ip) { for (int i = 0; i < numBanned; i++) if (bannedIP[i] == ip) return true; return false; }
static bool isAllowedIP(uint32_t ip) { for (int i = 0; i < numAllowed; i++) if (allowedIP[i] == ip) return true; return false; }
static bool shouldBlockClient(uint32_t ip,const char* domain) { return blockingOn && (isBannedIP(ip) || (!isAllowedIP(ip) && isBlocked(domain))); }
static void loadClientAccess() {
  if (!LittleFS.exists("/client-access.cfg")) return;
  File f=LittleFS.open("/client-access.cfg","r");if(!f||f.size()>MAX_BAN*2*18)return;
  uint32_t nextBanned[MAX_BAN],nextAllowed[MAX_BAN];unsigned bans=0,allows=0;bool valid=true;
  while(f.available()){
    String line=f.readStringUntil('\n');line.trim();if(!line.length())continue;
    int tab=line.indexOf('\t');if(tab!=1){valid=false;break;}
    char kind=line[0];IPAddress ip;if((kind!='b'&&kind!='w')||!ip.fromString(line.substring(2))||ip==IPAddress(0,0,0,0)||ip[0]>=224){valid=false;break;}
    uint32_t* values=kind=='b'?nextBanned:nextAllowed;unsigned& count=kind=='b'?bans:allows;
    bool duplicate=false;for(unsigned i=0;i<count;++i)if(values[i]==(uint32_t)ip)duplicate=true;
    const uint32_t* other=kind=='b'?nextAllowed:nextBanned;unsigned otherCount=kind=='b'?allows:bans;
    for(unsigned i=0;i<otherCount;++i)if(other[i]==(uint32_t)ip){valid=false;break;}if(!valid)break;
    if(duplicate)continue;if(count>=MAX_BAN){valid=false;break;}values[count++]=(uint32_t)ip;
  }
  f.close();if(!valid)return;
  memcpy(bannedIP,nextBanned,bans*sizeof(uint32_t));numBanned=bans;
  memcpy(allowedIP,nextAllowed,allows*sizeof(uint32_t));numAllowed=allows;
}
static void loadBanned() {
  numBanned = 0; if (!LittleFS.exists("/banned.txt")) return;
  File f = LittleFS.open("/banned.txt", "r"); if (!f) return;
  while (f.available() && numBanned < MAX_BAN) { String l = f.readStringUntil('\n'); l.trim(); IPAddress ip; if (l.length() && ip.fromString(l)) bannedIP[numBanned++] = (uint32_t)ip; }
  f.close();
}

// ---------- client table ----------
static void getMac(uint32_t ip, uint8_t* mac) {
  memset(mac, 0, 6); ip4_addr_t ipa; ipa.addr = ip;
  struct eth_addr* eth = nullptr; const ip4_addr_t* ipret = nullptr;
  for (struct netif* nif = netif_list; nif; nif = nif->next)
    if (etharp_find_addr(nif, &ipa, &eth, &ipret) >= 0 && eth) { memcpy(mac, eth->addr, 6); return; }
}
static Dev* getClient(uint32_t ip) {
  for (int i = 0; i < numClients; i++) if (clients[i].ip == ip) { clients[i].lastSeen = millis(); return &clients[i]; }
  if (numClients < MAX_CLIENTS) {
    Dev* c = &clients[numClients++];
    c->ip = ip; c->blocked = c->allowed = 0; c->lastSeen = millis(); c->banned = isBannedIP(ip); c->label = ""; c->labelLoaded=false;
    getMac(ip, c->mac); return c;
  }
  return nullptr;
}

// ---------- DNS ----------
// Eight pending questions; ordinary EDNS needs no heap. Oversized options share
// a 2 KiB temporary heap budget, preserving original packets across failover.
static int openDnsSocket(uint16_t port) {
  int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (fd < 0) return -1;
  sockaddr_in address = {}; address.sin_family = AF_INET;
  address.sin_port = htons(port); address.sin_addr.s_addr = INADDR_ANY;
  if (bind(fd, (sockaddr*)&address, sizeof(address)) < 0) { close(fd); return -1; }
  return fd;
}
static int readDnsSocket(int fd, uint32_t& ip, uint16_t& port) {
  sockaddr_in source = {}; socklen_t length = sizeof(source);
  int n = recvfrom(fd, buf, sizeof(buf), MSG_DONTWAIT, (sockaddr*)&source, &length);
  if (n >= 0) { ip = source.sin_addr.s_addr; port = ntohs(source.sin_port); }
  return n;
}
static bool sendDnsSocket(int fd, uint32_t ip, uint16_t port, const uint8_t* data, size_t bytes) {
  sockaddr_in destination = {}; destination.sin_family = AF_INET;
  destination.sin_addr.s_addr = ip; destination.sin_port = htons(port);
  // lwIP backpressure must not hold the single DNS/HTTP service loop.
  return sendto(fd, data, bytes, MSG_DONTWAIT, (sockaddr*)&destination, sizeof(destination)) == (int)bytes;
}
static void sendDns(uint32_t ip, uint16_t port, size_t bytes) {
  sendDnsSocket(dnsSocket, ip, port, buf, bytes);
}
struct DnsTransport {
  bool send(size_t index, const uint8_t* data, size_t bytes) {
    return sendDnsSocket(upstreamSocket, upstreamIPs[index], UPSTREAM_PORT, data, bytes);
  }
  void reply(uint32_t ip, uint16_t port, const uint8_t* data, size_t bytes) {
    sendDnsSocket(dnsSocket, ip, port, data, bytes);
  }
  uint16_t randomId() { return uint16_t(esp_random()); }
  uint8_t* allocate(size_t bytes) { return (uint8_t*)malloc(bytes); }
  void deallocate(uint8_t* data) { free(data); }
};
static DnsTransport dnsTransport;
static DnsForwarder::Pool<UPSTREAM_COUNT, DnsTransport> dnsForwarder(dnsTransport, buf);
static bool serviceUpstream() {
  bool did = false;
  for (int budget = 0; budget < 16; ++budget) {
    uint32_t ip = 0; uint16_t port = 0;
    int n = readDnsSocket(upstreamSocket, ip, port); if (n < 0) break;
    did = true;
    if (port != UPSTREAM_PORT) continue;
    for (size_t index = 0; index < UPSTREAM_COUNT; ++index)
      if (ip == upstreamIPs[index] && dnsForwarder.receive(index, buf, n, millis())) break;
  }
  return dnsForwarder.tick(millis()) || did;
}
static bool handleDns() {
  bool did = serviceUpstream();
  for (int budget = 0; budget < 8; ++budget) {
    uint32_t ip = 0; uint16_t port = 0;
    int n = readDnsSocket(dnsSocket, ip, port); if (n < 0) break;
    did = true;
    if (n < 12 || (buf[2] & 0x80)) continue;
    char domain[256]; uint16_t type = 0; size_t end = 0;
    if (n > (int)DNS_MAX_BYTES || !DnsProtocol::parse(buf, n, domain, type, end)) {
      sendDns(ip, port, DnsProtocol::error(buf, 12, 1, false)); continue;
    }
    Dev* c = getClient(ip);
    bool blocked = shouldBlockClient(ip,domain);
    if (blocked) {
      sendDns(ip, port, DnsProtocol::blocked(buf, sizeof(buf), end, type));
      ++totalBlocked; if (c) ++c->blocked;
    } else {
      ++totalAllowed; if (c) ++c->allowed;
      dnsForwarder.submit(buf, n, end, ip, port, millis());
    }
  }
  return did;
}

// ---------- web ----------
static String macStr(const uint8_t* m) { char s[18]; snprintf(s, sizeof(s), "%02x:%02x:%02x:%02x:%02x:%02x", m[0],m[1],m[2],m[3],m[4],m[5]); return String(s); }
// Scanned/submitted SSIDs are untrusted HTML text and attribute values.
static String htmlEscape(const String& s) {
  String o; o.reserve(s.length());
  for (char ch : s) {
    switch (ch) {
      case '&':  o += "&amp;";  break;
      case '<':  o += "&lt;";   break;
      case '>':  o += "&gt;";   break;
      case '"':  o += "&quot;"; break;
      case '\'': o += "&#39;";  break;
      default:   o += ch;
    }
  }
  return o;
}

#include "page.h"   // dashboard HTML (PROGMEM) — see issue #6
#include "login_page.h"

static constexpr unsigned WEB_SESSION_COUNT=8;
// Tab storage owns browser persistence; expire abandoned server slots after idle.
static constexpr uint64_t WEB_SESSION_MS=12ULL*60*60*1000;
struct WebSession {char token[33]={};uint64_t expires=0;};
static WebSession webSessions[WEB_SESSION_COUNT];
static unsigned nextWebSession=0;
static uint64_t sessionNow(){return uint64_t(esp_timer_get_time())/1000;}
static WebSession* currentWebSession(){
  String token=web.header("X-C3-Session");if(token.length()!=32)return nullptr;
  uint64_t now=sessionNow();
  for(auto& session:webSessions){
    if(session.expires<=now)continue;
    uint8_t difference=0;for(unsigned i=0;i<32;++i)difference|=uint8_t(session.token[i]^token[i]);
    if(!difference)return &session;
  }return nullptr;
}
static bool hasReadAccess(){
  if(auto* session=currentWebSession()){session->expires=sessionNow()+WEB_SESSION_MS;return true;}
  return web.authenticate(WEB_USER,WEB_PASS);
}
static bool sessionPasswordMatches(const String& supplied){
  size_t expected=strlen(WEB_PASS);if(supplied.length()!=expected||!expected)return false;
  uint8_t difference=0;for(size_t i=0;i<expected;++i)difference|=uint8_t(supplied[i]^WEB_PASS[i]);return difference==0;
}
static void handleLogin(){
  web.sendHeader("Cache-Control","no-store");
  web.sendHeader("Set-Cookie","c3sid=; Path=/; Max-Age=0; HttpOnly; SameSite=Strict");
  if(web.method()!=HTTP_POST||!web.hasArg("password")){web.send(405,"text/plain; charset=utf-8","仅支持密码登录。");return;}
  String supplied=web.arg("password");bool valid=sessionPasswordMatches(supplied);supplied="";
  if(!valid){web.send(401,"application/json; charset=utf-8","{\"error\":\"密码不正确，请重试。\"}");return;}
  WebSession& session=webSessions[nextWebSession++%WEB_SESSION_COUNT];
  for(unsigned i=0;i<4;++i)snprintf(session.token+i*8,9,"%08lx",(unsigned long)esp_random());
  session.expires=sessionNow()+WEB_SESSION_MS;
  web.send(200,"application/json; charset=utf-8",String("{\"token\":\"")+session.token+"\"}");
}
static void handleLogout(){
  web.sendHeader("Cache-Control","no-store");
  if(web.header("X-Requested-With")!="c3-adblock"){web.send(403,"text/plain; charset=utf-8","请从管理页面退出登录。");return;}
  if(auto* session=currentWebSession()){session->expires=0;memset(session->token,0,sizeof(session->token));}
  web.sendHeader("Set-Cookie","c3sid=; Path=/; Max-Age=0; HttpOnly; SameSite=Strict");
  web.send(200,"application/json; charset=utf-8","{\"ok\":true}");
}
static bool serveDashboard(){
  web.sendHeader("Set-Cookie","c3sid=; Path=/; Max-Age=0; HttpOnly; SameSite=Strict");
  if(!hasReadAccess()){
    web.sendHeader("Cache-Control","no-store");web.send_P(200,"text/html; charset=utf-8",LOGIN_PAGE,sizeof(LOGIN_PAGE)-1);return false;
  }
  web.sendHeader("Cache-Control","no-store");web.sendHeader("Content-Encoding","gzip");web.sendHeader("X-C3-Dashboard","1");
  web.send_P(200,"text/html; charset=utf-8",(const char*)PAGE_GZ,sizeof(PAGE_GZ));return true;
}
static bool requireReadAuth() {
  web.sendHeader("Cache-Control", "no-store");
  if (hasReadAccess()) return true;
  web.send(401,"application/json; charset=utf-8","{\"error\":\"需要登录\"}");return false;
}
static void handleStats() {
  if (!requireReadAuth()) return;
  refreshLabels();
  int32_t remaining = resumeAt ? (int32_t)(resumeAt - millis()) : 0;
  float temperature = temperatureRead();
  HardwareLoad::update(totalBlocked+totalAllowed);
  uint32_t heap=ESP.getFreeHeap(), heapTotal=ESP.getHeapSize();
  size_t fsTotal,fsUsed;FilesystemSpace::info(fsTotal,fsUsed);
  unsigned dnsPending=dnsForwarder.activeCount();
  uint64_t up=uint64_t(esp_timer_get_time())/1000000;
  char ut[64];snprintf(ut,sizeof(ut),"%llu 天 %u 小时 %u 分钟 %u 秒",(unsigned long long)(up/86400),unsigned(up%86400/3600),unsigned(up%3600/60),unsigned(up%60));
  JsonResponse j(web);j.object();
  j.text("mac",WiFi.macAddress());j.text("version","2026.12.09.3");j.number("uptimeSeconds",up);j.number("publicVersion",publicVersion);
  j.number("resetReason",(int)esp_reset_reason());j.number("cpuResetReason",(int)rtc_get_reset_reason(0));
  j.text("hostname",networkHostname());j.text("ip",WiFi.localIP().toString());j.number("blocked",totalBlocked);j.number("allowed",totalAllowed);j.number("domains",numHashes);
  j.number("rssi",WiFi.RSSI());j.decimal("temp",temperature);j.number("heap",heap);j.number("heapTotal",heapTotal);
  j.decimal("heapFreePct",heapTotal?LoadMath::percent(heap,heapTotal):NAN);j.number("heapMin",ESP.getMinFreeHeap());j.number("heapLargest",ESP.getMaxAllocHeap());
  j.decimal("cpuUsage",HardwareLoad::usage);j.number("cpuMHz",ESP.getCpuFreqMHz());j.number("cpuCores",portNUM_PROCESSORS);
  j.number("fsUsed",fsUsed);j.number("fsTotal",fsTotal);j.decimal("dnsQps",HardwareLoad::qps);j.number("dnsPending",dnsPending);
  j.number("dnsCapacity",DnsForwarder::Pool<UPSTREAM_COUNT,DnsTransport>::Slots);j.number("sampleMs",HardwareLoad::sampleMs);j.text("uptime",ut);
  j.text("upurl",updateUrl);j.decimal("upiv",updateIntervalS/3600.0,6);j.number("upivSeconds",updateIntervalS);j.text("upstat",updateStatus);
  j.text("upformat",updateFormat);j.text("upfield",updateField);j.boolean("blocking",blockingOn);
  j.number("resumeIn",uint32_t(!blockingOn&&remaining>0?(remaining+999)/1000:0));
  j.boolean("defcreds",!strcmp(WEB_PASS,"CHANGE_ME_WEB_PASSWORD")||!strcmp(OTA_PASS,"CHANGE_ME_OTA_PASSWORD"));
  j.array("clients");
  for(int i=0;i<numClients;++i){const Dev& c=clients[i];if(i)j.write(',');j.object();
    j.text("ip",IPAddress(c.ip).toString());j.text("mac",macStr(c.mac));j.text("label",c.label);
    j.number("blocked",c.blocked);j.number("allowed",c.allowed);j.boolean("banned",c.banned);j.boolean("whitelisted",isAllowedIP(c.ip));j.endObject();
  }
  j.endArray();j.array("custom");
  for(int i=0;i<numCustom;++i){if(i)j.write(',');j.quote(customDom[i]);}
  j.endArray();j.endObject();j.finish();
}
// Management writes require a session or compatible Basic Auth plus a same-origin header.
static const char* CSRF_HEADER = "X-Requested-With";
static const char* CSRF_VALUE  = "c3-adblock";
static bool requireAuth() {
  if (web.header(CSRF_HEADER) != CSRF_VALUE) { web.send(403, "text/plain; charset=utf-8", "请求缺少必要的校验信息，请从管理页面操作。"); return false; }
  if (hasReadAccess()) return true;
  web.send(401,"application/json; charset=utf-8","{\"error\":\"需要登录\"}");return false;
}

// ---------- validated, atomic blocklist replacement ----------
static bool validBlocklist(const char* path) {
  if (!LittleFS.exists(path)) return false;
  File f = LittleFS.open(path, "r");
  if (!f || !f.size() || f.size()%HASH_BYTES) return false;
  uint64_t previous = 0; bool first = true;
  uint8_t chunk[640];
  while (f.available()) {
    size_t n = f.read(chunk, sizeof(chunk));
    if (!n || n%HASH_BYTES) return false;
    for (size_t i = 0; i < n; i += HASH_BYTES) {
      uint64_t h = BlocklistSort::unpack(chunk+i);
      if (!first && h <= previous) return false;
      previous = h; first = false;
    }
    delay(0);
  }
  return true;
}
static void reopenBlocklist() {
  ++publicVersion;
  if (blocklist) blocklist.close();
  if (validBlocklist(BLOCKLIST_PATH)) blocklist = LittleFS.open(BLOCKLIST_PATH, "r");
  numHashes = blocklist ? blocklist.size()/HASH_BYTES : 0;
  buildFlashIndex();
}
static void discardBlocklist() {
  if (LittleFS.exists("/blocklist.new")) LittleFS.remove("/blocklist.new");
  if (LittleFS.exists("/blocklist.sort")) LittleFS.remove("/blocklist.sort");
}
static bool commitNewBlocklist() {
  if (!validBlocklist("/blocklist.new")) { discardBlocklist(); return false; }
  if (blocklist) blocklist.close();
  bool ok = LittleFS.rename("/blocklist.new", BLOCKLIST_PATH);
  if (!ok) discardBlocklist();
  reopenBlocklist(); return ok;
}
#include "blocklist_import.h"
using ListFormat = BlocklistInput::Format;
static bool parseFormat(const String& name, ListFormat& format) {
  if (name == "auto") format=ListFormat::Auto;
  else if (name == "bin") format=ListFormat::Bin;
  else if (name == "txt") format=ListFormat::Txt;
  else if (name == "json") format=ListFormat::Json;
  else return false;
  return true;
}
static ListFormat fileFormat(String name) {
  int query=name.indexOf('?'); if (query>=0) name=name.substring(0,query);
  int fragment=name.indexOf('#'); if (fragment>=0) name=name.substring(0,fragment);
  name.toLowerCase();
  if (name.endsWith(".bin")) return ListFormat::Bin;
  if (name.endsWith(".json")) return ListFormat::Json;
  if (name.endsWith(".txt") || name.endsWith(".hosts")) return ListFormat::Txt;
  return ListFormat::Auto;
}
static bool validJsonField(const String& field) {
  struct NullSink : BlocklistInput::Sink { bool rule(const char*,size_t) override { return true; } } sink;
  BlocklistInput::Parser parser(ListFormat::Json,sink,field.c_str());
  return !*parser.error();
}
static String importResult(const BlocklistImport& importer) {
  return "导入成功：" + String(numHashes) + " 条规则；跳过无效项 " + String(importer.skipped) +
         "，合并重复项 " + String(importer.duplicates) + "。";
}
// ---------- blocklist upload ----------
static BlocklistImport uploadList;
static bool upStarted = false, upComplete = false;
static void handleUploadDone() {
  if (!requireAuth()) return;
  bool ok = upStarted && upComplete && uploadList.good && uploadList.bytes && commitNewBlocklist();
  String message = ok ? importResult(uploadList) :
      "上传失败，原名单已保留。错误：" + uploadList.error() + "；BIN 须为严格升序的 5 字节哈希，TXT/JSON 须包含有效域名，并需要足够的临时存储空间。";
  uploadList.close(); if (!ok) discardBlocklist();
  upStarted = upComplete = false; uploadList.good = false;
  web.send(ok ? 200 : 400, "text/plain; charset=utf-8", message);
}
static void handleUpload() {
  String contentType = web.header("Content-Type");
  if (!contentType.startsWith("multipart/")) return;
  HTTPUpload& u = web.upload();
  if (u.status == UPLOAD_FILE_START) {
    if (web.header(CSRF_HEADER) != CSRF_VALUE || !hasReadAccess() || networkChangePending()) return;
    if (upStarted) { uploadList.good = false; upComplete = false; uploadList.close(); return; }
    upStarted = true; upComplete = false; uploadList.begin(fileFormat(u.filename));
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (upStarted) uploadList.write(u.buf, u.currentSize);
  } else if (u.status == UPLOAD_FILE_END) {
    if (!upStarted) return;
    upComplete = uploadList.good && uploadList.bytes == u.totalSize && uploadList.finish();
    uploadList.close();
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    uploadList.close(); discardBlocklist(); upStarted = upComplete = false;
  }
}

// ---------- remote blocklist auto-update ----------
// HTTPClient decodes chunk framing; write only bounded chunks to Flash.
static void yieldIdle(){
  // A zero-tick yield cannot run FreeRTOS's lower-priority idle task. Give it
  // a real scheduling slot during long uploads/validation, without sleeping
  // for every 256-byte parser read. Keep DNS serviced between these slots.
  static uint32_t lastIdle=0;
  if((uint32_t)(millis()-lastIdle)>=8){delay(1);lastIdle=millis();}
}
static void jsonProgress(){handleDns();web.pollPending();LanJson::pollReads();yieldIdle();}
// Called by the project-local adaptation of the SDK request-header parser.
void cooperativeHeaderProgress(){jsonProgress();}
class JsonDownloadSink:public Stream {
  LanJson::JsonStage& output;uint32_t started;
 public:
  bool good=true;
  explicit JsonDownloadSink(LanJson::JsonStage& destination):output(destination),started(millis()){}
  size_t write(uint8_t byte)override{return write(&byte,1);}
  size_t write(const uint8_t* data,size_t n)override{
    if(!good||output.size()>LanJson::MAX_BYTES||n>LanJson::MAX_BYTES-output.size()||(uint32_t)(millis()-started)>30000||output.write(data,n)!=n){good=false;return 0;}
    return n;
  }
  int available()override{return 0;}int read()override{return -1;}int peek()override{return -1;}void flush()override{}
};
static bool fetchJson(const String& url,LanJson::JsonStage& output,String& detail){
  WiFiClient plain;WiFiClientSecure secure;secure.setInsecure();secure.setHandshakeTimeout(5);
  HTTPClient client;client.setConnectTimeout(3000);client.setTimeout(3000);
  client.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);client.setRedirectLimit(3);
  const char* headers[]={"Transfer-Encoding","Content-Encoding"};client.collectHeaders(headers,2);
  if(!(url.startsWith("https://")?client.begin(secure,url):client.begin(plain,url))){detail="connection_init_failed";return false;}
  client.addHeader("Accept","application/json");client.addHeader("Accept-Encoding","identity");
  int code=client.GET();if(code!=HTTP_CODE_OK){client.end();detail="HTTP "+String(code);return false;}
  int expected=client.getSize();String transfer=client.header("Transfer-Encoding"),encoding=client.header("Content-Encoding");transfer.toLowerCase();encoding.toLowerCase();
  if(expected>(int)LanJson::MAX_BYTES||expected==0||(expected<0&&transfer!="chunked")||(encoding.length()&&encoding!="identity")){
    client.end();detail="invalid_length_or_encoding";return false;
  }
  if(!output.open(expected>0?expected:0)){client.end();detail="insufficient_storage";return false;}
  JsonDownloadSink sink(output);int received=client.writeToStream(&sink);client.end();
  bool complete=sink.good&&received>0&&(size_t)received==output.size()&&(expected<0||received==expected);
  if(!complete)detail="incomplete_or_oversized_response";
  return complete;
}
static bool validUpdateUrl(const String& url) {
  if (!url.length()) return true; // Empty disables scheduled updates.
  if (url.length() > 1024 || !(url.startsWith("http://") || url.startsWith("https://"))) return false;
  int host = url.indexOf("://")+3;
  if (host >= (int)url.length() || url[host] == '/' || url[host] == '?' || url[host] == '#') return false;
  for (uint8_t c : url) if (c <= 32 || c == 127) return false;
  return true;
}
static void loadUpdateCfg() {
  if (!LittleFS.exists("/update.cfg")) return;
  File f = LittleFS.open("/update.cfg", "r"); if (!f) return;
  String url = f.readStringUntil('\n'); url.trim();
  String iv = f.readStringUntil('\n'); iv.trim(); uint32_t hours;
  if (validUpdateUrl(url)) updateUrl = url;
  if (iv.startsWith("s:")) { uint32_t seconds; if(number(iv.substring(2),2592000,seconds)&&seconds)updateIntervalS=seconds; }
  else if (number(iv, 720, hours) && hours >= 1) updateIntervalS = hours*3600UL;
  String format=f.readStringUntil('\n'); format.trim(); ListFormat parsed;
  String field=f.readStringUntil('\n'); field.trim();
  if (parseFormat(format,parsed)) updateFormat=format;
  if (validJsonField(field)) updateField=field;
}
static bool fetchBlocklist(String url) {
  url.trim();
  if (!url.length() || !validUpdateUrl(url)) { updateStatus = "请设置有效的 HTTP/HTTPS 下载地址"; return false; }
  WiFiClientSecure secure; secure.setInsecure();
  WiFiClient plain;
  HTTPClient http; http.setConnectTimeout(5000); http.setTimeout(5000);
  const char* headers[] = {"Transfer-Encoding", "Content-Encoding", "Content-Type"};
  http.collectHeaders(headers, 3);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!(url.startsWith("https://") ? http.begin(secure, url) : http.begin(plain, url))) {
    updateStatus = "无法初始化下载连接"; return false;
  }
  int code = http.GET();
  if (code != HTTP_CODE_OK) { http.end(); updateStatus = "下载失败，HTTP " + String(code); return false; }
  String transfer = http.header("Transfer-Encoding"); transfer.toLowerCase();
  String encoding = http.header("Content-Encoding"); encoding.toLowerCase();
  if ((http.getSize() < 0 && transfer != "chunked") || (encoding.length() && encoding != "identity")) {
    http.end(); updateStatus = "下载源须提供 Content-Length 或 chunked 完成标志，且不使用压缩。原名单已保留"; return false;
  }
  ListFormat format=ListFormat::Auto; parseFormat(updateFormat,format);
  if (format == ListFormat::Auto) {
    format=fileFormat(url);
    if (format == ListFormat::Auto && http.header("Content-Type").indexOf("json")>=0) format=ListFormat::Json;
  }
  BlocklistImport writer;
  int expected = http.getSize();
  if (!writer.begin(format,updateField)) {
    writer.close(); discardBlocklist(); http.end(); updateStatus = "存储空间不足，原名单已保留"; return false;
  }
  // HTTPClient decodes chunked framing and reports incomplete transfers.
  int received = http.writeToStream(&writer);
  http.end();
  bool complete = received > 0 && writer.good && (size_t)received == writer.bytes &&
                  (expected < 0 || received == expected);
  bool ok = complete && writer.finish() && commitNewBlocklist();
  writer.close();
  if (!ok) discardBlocklist();
  updateStatus = ok ? importResult(writer) : "下载不完整、名单无效或空间不足，原名单已保留。错误：" + writer.error();
  return ok;
}

// ---------- firmware OTA ----------
#include "firmware_image.h"
static bool fwStarted = false, fwComplete = false, fwGood = false;
static size_t fwBytes = 0, fwExpectedBytes = 0;
static FirmwareImage fwImage;
static void handleFwUpdateDone() {
  if (!requireAuth()) return;
  bool ok = fwStarted && fwComplete && fwGood && fwBytes && fwImage.complete() &&
            fwImage.size()==fwBytes && (!fwExpectedBytes||fwBytes==fwExpectedBytes) &&
            Update.end(!fwExpectedBytes);
  if (!ok && Update.isRunning()) Update.abort();
  fwStarted = fwComplete = fwGood = false; fwBytes = fwExpectedBytes = 0;
  web.send(ok ? 200 : 400, "text/plain; charset=utf-8", ok ? "固件更新成功，正在重启" : "固件更新失败：未收到完整有效的固件文件。");
  if (ok) { delay(300); ESP.restart(); }
}
static void handleFwUpload() {
  String contentType = web.header("Content-Type");
  if (!contentType.startsWith("multipart/")) return;
  HTTPUpload& u = web.upload();
  if (u.status == UPLOAD_FILE_START) {
    if (web.header(CSRF_HEADER) != CSRF_VALUE || !hasReadAccess() || networkChangePending()) return;
    if (fwStarted) { fwGood = fwComplete = false; Update.abort(); return; }
    uint32_t expected=0;
    String declared=web.header("X-C3-Firmware-Size");
    if(declared.length()&&(!number(declared,0x150000,expected)||!expected)){fwGood=false;return;}
    fwImage.reset();
    fwExpectedBytes=expected;fwStarted = true; fwComplete = false; fwBytes = 0;
    fwGood = Update.begin(fwExpectedBytes?fwExpectedBytes:UPDATE_SIZE_UNKNOWN);
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (!fwStarted || !fwGood) return;
    if(!fwImage.write(u.buf,u.currentSize)){fwGood=false;Update.abort();return;}
    size_t n = Update.write(u.buf, u.currentSize); fwBytes += n;
    if (n != u.currentSize) fwGood = false;
    // Buffered multipart uploads can keep loopTask runnable for the whole
    // image. Service DNS and let IDLE run without disabling the watchdog.
    jsonProgress();
  } else if (u.status == UPLOAD_FILE_END) {
    fwComplete = fwStarted && fwGood && fwImage.complete() && fwBytes > 0 &&
                 fwBytes == u.totalSize && (!fwExpectedBytes||fwBytes==fwExpectedBytes);
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    if (Update.isRunning()) Update.abort();
    fwStarted = fwComplete = fwGood = false; fwBytes = fwExpectedBytes = 0;
  }
}

#include "network_web.h"

// ---------- WiFi provisioning (captive portal) ----------
// Try provisioned NVS creds first, then the compile-time secrets.h creds as a
// fallback (so the maintainer's own device + source builders keep working). If
// neither connects, fall through to the config portal.
static bool hasCreds() {
  bool nvs = false;
  if (prefs.begin("wifi", true)) {
    bool portal = prefs.getBool("portal", false);
    nvs = prefs.getString("ssid", "").length() > 0; prefs.end();
    if (portal) return false;
  }
  return nvs || (WIFI_SSID && *WIFI_SSID && strcmp(WIFI_SSID, "YOUR_WIFI_SSID") != 0);
}
static bool connectWiFi() {
  String ss, pw;
  if (prefs.begin("wifi", true)) {
    bool portal = prefs.getBool("portal", false);
    ss = prefs.getString("ssid", ""); pw = prefs.getString("pass", ""); prefs.end();
    if (portal) return false;
  }
  const char* ssid = ss.length() ? ss.c_str() : WIFI_SSID;
  const char* pass = ss.length() ? pw.c_str() : WIFI_PASS;
  if (!ssid || !*ssid || strcmp(ssid, "YOUR_WIFI_SSID") == 0) return false;  // unconfigured
  Serial.printf("WiFi: connecting to \"%s\"%s\n", ssid, ss.length() ? " (provisioned)" : " (secrets.h)");
  // Numeric driver reasons help separate association loss from application resets.
  // Never log Wi-Fi credentials or request contents.
  WiFi.onEvent([](WiFiEvent_t,WiFiEventInfo_t info){
    Serial.printf("[wifi] disconnected reason: %u\n",unsigned(info.wifi_sta_disconnected.reason));
  },ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.mode(WIFI_STA); WiFi.setSleep(false); WiFi.setAutoReconnect(true);
  bool settingsReady=networkConfig.load()&&networkConfig.start();
  if(!settingsReady)Serial.println("[network] invalid/unavailable settings; using DHCP");
  if(settingsReady&&networkConfig.trial())networkTrialStarted=millis();
  if(settingsReady){if(!applyNetworkSettings()){if(networkConfig.pending()&&networkConfig.rollback())ESP.restart();return false;}}
  else WiFi.config(IPAddress(uint32_t(0)),IPAddress(uint32_t(0)),IPAddress(uint32_t(0)));
  WiFi.setHostname(networkConfig.settings().hostname);
  WiFi.begin(ssid, pass);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 30000) { delay(250); Serial.print("."); }
  Serial.println();
  if(WiFi.status()!=WL_CONNECTED&&networkConfig.pending()&&networkConfig.rollback())ESP.restart();
  return WiFi.status() == WL_CONNECTED;
}

static void handlePortalRoot() {
  String html =
    "<!doctype html><html lang=zh-CN><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
    "<title>C3 AdBlock Wi-Fi 配网</title>"
    "<body style='font:16px system-ui,sans-serif;max-width:420px;margin:36px auto;padding:0 16px;background:#0d1117;color:#c9d1d9'>"
    "<h2>&#128737; C3 AdBlock &mdash; Wi-Fi 配网</h2>"
    "<p style='color:#8b949e'>选择或输入路由器的 Wi-Fi 名称，再填写密码。保存后设备将重启并连接该网络。</p>"
    "<form method=POST action=/wifisave>"
    "<input list=nets name=s placeholder='选择或输入 Wi-Fi 名称' aria-label='Wi-Fi 名称' required style='width:100%;box-sizing:border-box;padding:11px;margin:6px 0;border-radius:6px;border:1px solid #30363d;background:#161b22;color:#c9d1d9'>"
    "<datalist id=nets>" + portalOpts + "</datalist>"
    "<input name=p type=password placeholder='Wi-Fi 密码（开放网络可留空）' aria-label='Wi-Fi 密码' style='width:100%;box-sizing:border-box;padding:11px;margin:6px 0;border-radius:6px;border:1px solid #30363d;background:#161b22;color:#c9d1d9'>"
    "<button style='width:100%;padding:12px;margin-top:8px;border-radius:6px;border:0;background:#3fb950;color:#000;font-weight:600;cursor:pointer'>保存并连接</button>"
    "</form>" + String(FPSTR(PORTAL_I18N_SCRIPT)) + "</body></html>";
  web.send(200, "text/html; charset=utf-8", html);
}
static void handleWifiSave() {
  String ss = web.arg("s"), pw = web.arg("p");
  if (!ss.length() || ss.length() > 32 || pw.length() > 64 ||
      strlen(ss.c_str()) != ss.length() || strlen(pw.c_str()) != pw.length()) {
    web.send(400, "text/plain; charset=utf-8", "Wi-Fi 名称须为 1–32 字节，密码不能超过 64 字节。 / Wi-Fi name: 1–32 bytes; password: up to 64 bytes."); return;
  }
  if (!prefs.begin("wifi", false)) { web.send(507, "text/plain; charset=utf-8", "无法保存配网信息。 / Unable to save Wi-Fi settings."); return; }
  // Re-provisioning uses DHCP, including recovery from an invalid static address.
  NetworkSettings::Record resetNetwork;
  if(prefs.putBytes("ipcfg",&resetNetwork,sizeof(resetNetwork))!=sizeof(resetNetwork)){
    prefs.end();web.send(507,"text/plain","network_save_failed");return;
  }
  String oldSsid = prefs.getString("ssid", ""), oldPass = prefs.getString("pass", "");
  prefs.putString("pass", pw); prefs.putString("ssid", ss);
  bool saved = prefs.getString("ssid", "") == ss && prefs.getString("pass", "") == pw;
  if (saved) { prefs.putBool("portal", false); saved = !prefs.getBool("portal", true); }
  if (!saved) { prefs.putString("ssid", oldSsid); prefs.putString("pass", oldPass); }
  prefs.end();
  if (!saved) { web.send(507, "text/plain; charset=utf-8", "配网信息保存失败，请重试。 / Unable to save Wi-Fi settings. Try again."); return; }
  web.send(200, "text/html; charset=utf-8", "<!doctype html><html lang=zh-CN><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>配网信息已保存</title><body style='font:16px system-ui;text-align:center;margin-top:60px;padding:0 16px'>"
                             "&#9989; 配网信息已保存，设备正在重启并连接 <b data-i18n-ignore>" + htmlEscape(ss) + "</b>&hellip;<br><br>"
                             "请将手机切回同一个路由器的 Wi-Fi，然后访问 <b>c3adblock.local</b>。<br>如果无法打开，可在路由器中查看设备 IP，再用 IP 访问。" + String(FPSTR(PORTAL_I18N_SCRIPT)) + "</body></html>");
  delay(900); ESP.restart();
}
// Never returns — blocks in the portal loop until creds are saved (then reboots).
static void startConfigPortal() {
  int n = WiFi.scanNetworks();                 // scan while still in STA mode (no APSTA)
  portalOpts = "";
  for (int i = 0; i < n && i < 15; i++) portalOpts += "<option value='" + htmlEscape(WiFi.SSID(i)) + "'>";
  uint8_t mac[6]; WiFi.macAddress(mac);
  char ap[24]; snprintf(ap, sizeof(ap), "C3-AdBlock-%02X%02X", mac[4], mac[5]);
  WiFi.mode(WIFI_AP); WiFi.softAP(ap);
  IPAddress apIP = WiFi.softAPIP();
  dnsPortal.start(53, "*", apIP);              // catch-all -> phones pop the captive portal
  web.on("/", handlePortalRoot);
  web.on("/wifisave", HTTP_POST, handleWifiSave);
  web.onNotFound(handlePortalRoot);            // any captive-portal probe -> the form
  web.begin();
  Serial.printf("\n[setup] No WiFi. Join open network \"%s\" and a setup page pops up (or http://%s)\n",
                ap, apIP.toString().c_str());
  // A configured device that merely failed to join (router rebooting, weak signal) must not
  // get stuck here: if nobody is using the portal, reboot and retry WiFi every 3 minutes.
  const bool configured = hasCreds();
  uint32_t t0 = millis();
  while (true) {
    dnsPortal.processNextRequest(); web.handleClient(); delay(2);
    if (WiFi.softAPgetStationNum() > 0) t0 = millis();          // someone is setting it up
    if (configured && millis() - t0 > 180000UL) { Serial.println("[setup] retrying WiFi"); ESP.restart(); }
  }
}

#include "web_controls.h"

void setup() {
  Serial.begin(115200); delay(300);
  Serial.println("\n[c3-adblock] booting");
  Serial.printf("[boot] reset reason: %d, CPU: %d\n",(int)esp_reset_reason(),(int)rtc_get_reset_reason(0));
  // Format only a completely erased partition on first use. A mount error
  // on a populated filesystem must not silently destroy JSON and rules.
  if (!LittleFS.begin(false)) {
    const esp_partition_t* part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
    bool erased = part != nullptr;
    uint8_t check[256];
    for (size_t offset = 0; erased && offset < part->size; offset += sizeof(check)) {
      if (esp_partition_read(part, offset, check, sizeof(check)) != ESP_OK) { erased = false; break; }
      for (uint8_t b : check) if (b != 0xff) { erased = false; break; }
    }
    if (!erased || !LittleFS.format() || !LittleFS.begin(false)) Serial.println("LittleFS unavailable; existing contents preserved");
  }
  discardBlocklist(); reopenBlocklist();
  loadCustom(); loadBanned(); loadClientAccess(); loadUpdateCfg();
  File state=LittleFS.open("/blocking.cfg","r");
  if (state) { String value=state.readStringUntil('\n'); value.trim(); if (value=="0" || value=="1") blockingOn=value=="1"; state.close(); }
  for (int i = 0; i < numBanned; ++i) getClient(bannedIP[i]);
  for (int i = 0; i < numAllowed; ++i) getClient(allowedIP[i]);
  Serial.printf("custom: %d, banned: %d\n", numCustom, numBanned);

  // Hold BOOT at power-on to wipe saved WiFi and force the setup portal.
#if CONFIG_IDF_TARGET_ESP32C3
  const int BOOT_PIN = 9;     // C3 BOOT button
#else
  const int BOOT_PIN = 0;     // classic ESP32 BOOT button (GPIO9 is a flash pin there)
#endif
  pinMode(BOOT_PIN, INPUT_PULLUP);
  if (digitalRead(BOOT_PIN) == LOW) { delay(60);
    if (digitalRead(BOOT_PIN) == LOW) { prefs.begin("wifi", false); prefs.clear(); prefs.putBool("portal", true); prefs.end();
      Serial.println("[setup] BOOT held -> cleared saved WiFi"); } }

  if (!connectWiFi()) startConfigPortal();   // portal blocks + reboots on save; returns only when connected
  Serial.printf("WiFi up: %s\n", WiFi.localIP().toString().c_str());
  if (MDNS.begin(networkHostname())) { MDNS.addService("http", "tcp", 80); Serial.printf("dashboard: http://%s.local\n",networkHostname()); }

  if (strcmp(WEB_PASS, "CHANGE_ME_WEB_PASSWORD") == 0 || strcmp(OTA_PASS, "CHANGE_ME_OTA_PASSWORD") == 0)
    Serial.println("[WARN] secrets.h still has placeholder WEB_PASS/OTA_PASS — those are public "
                    "(they're in the repo's example file). Set real values before trusting this "
                    "device on a network you don't fully control.");

  dnsSocket = openDnsSocket(DNS_PORT); upstreamSocket = openDnsSocket(0);
  if (dnsSocket < 0 || upstreamSocket < 0) Serial.println("[dns] failed to bind UDP sockets");
  {
    const char* hdrs[] = { CSRF_HEADER, "Content-Type", "Content-Length", "If-None-Match", "If-Match", "X-Client-IP", "X-Batch-Action", "X-C3-Session", "X-API-Key", "X-C3-Firmware-Size" };
    web.collectHeaders(hdrs, sizeof(hdrs) / sizeof(hdrs[0]));
  }
  LanJson::begin(web,requireAuth,hasReadAccess,fetchJson,jsonProgress);
  web.on("/login",HTTP_POST,handleLogin);
  web.on("/logout",HTTP_POST,handleLogout);
  web.on("/", HTTP_GET, []() { serveDashboard(); });
  web.on("/stats.json", handleStats);
  web.on("/api/network",HTTP_GET,handleNetworkRead);
  web.addHandler(new BoundedHttp(web,"/api/network",192,requireAuth,routeNetworkWrite,jsonProgress));
  web.addHandler(new BoundedHttp(web,"/api/clients",16384,requireAuth,routeClientControls,jsonProgress));
  web.addHandler(new BoundedHttp(web,"/api/rules",16384,requireAuth,routeRuleControls,jsonProgress));
  web.on("/api/blocklist/check",HTTP_GET,handlePublicCheck);
  web.on("/ban", handleBan);
  web.on("/whitelist", handleBan);
  web.on("/blocking", HTTP_POST, []() {
    if (!requireAuth()) return;
    String enabled=web.arg("enabled");
    if (enabled!="0" && enabled!="1") { web.send(400,"text/plain; charset=utf-8","enabled 必须为 0 或 1。"); return; }
    if (!TextStorage::replace("/blocking.cfg",enabled+"\n")) { web.send(507,"text/plain; charset=utf-8","保存失败，原状态已保留。"); return; }
    blockingOn=enabled=="1"; resumeAt=0;
    web.send(200,"text/plain","ok");
  });
  web.on("/addblock", HTTP_GET, []() { if (requireAuth()) handleCustom(false); });
  web.on("/unblock", HTTP_GET, []() { if (requireAuth()) handleCustom(true); });
  web.on("/pause", []() {                    // /pause?s=300  (0 or absent = indefinite)
    if (!requireAuth()) return;
    uint32_t s = 0;
    if (web.hasArg("s") && !number(web.arg("s"), 604800, s)) {
      web.send(400, "text/plain; charset=utf-8", "暂停秒数必须为 0–604800。"); return;
    }
    blockingOn = false; resumeAt = s ? millis() + s * 1000UL : 0;
    if (s && !resumeAt) resumeAt = 1;
    web.send(200, "text/plain", "paused");
  });
  web.on("/resume", []() { if (!requireAuth()) return; blockingOn = true; resumeAt = 0; web.send(200, "text/plain", "resumed"); });
  web.on("/forgetwifi", []() {
    if (!requireAuth()) return;
    if (!prefs.begin("wifi", false)) { web.send(507, "text/plain; charset=utf-8", "无法打开 Wi-Fi 配置存储。"); return; }
    bool cleared = prefs.clear();
    if (cleared) { prefs.putBool("portal", true); cleared = prefs.getBool("portal", false); }
    prefs.end();
    if (!cleared) { web.send(507, "text/plain; charset=utf-8", "Wi-Fi 配置清除失败，请重试。"); return; }
    web.send(200, "text/plain; charset=utf-8", "Wi-Fi 信息已清除，设备正在重启。请连接 C3-AdBlock 热点重新配网。");
    delay(500); ESP.restart();
  });
  web.on("/upload", HTTP_POST, handleUploadDone, handleUpload);      // blocklist OTA (auth inside handleUpload)
  web.on("/blocklist", HTTP_GET, []() {
    if (!requireReadAuth()) return;
    File file=LittleFS.open(BLOCKLIST_PATH,"r");
    if (!file || !numHashes) { web.send(404,"text/plain","no_blocklist"); return; }
    web.sendHeader("Content-Disposition","attachment; filename=blocklist.bin");
    // streamFile bypasses WebServer write hooks in this SDK. Use the same
    // bounded socket writer as the dashboard so BIN exports also service DNS.
    const size_t bytes=file.size();web.setContentLength(bytes);
    web.send(200,"application/octet-stream","");
    auto client=web.client();
    auto output=[&](const uint8_t* data,size_t n){return CooperativeWrite::socketWrite(client,data,n,jsonProgress);};
    if(!CooperativeFile::send(file,bytes,output,jsonProgress))client.stop();
  });
  web.on("/blocklist", HTTP_DELETE, []() {
    if (!requireAuth()) return;
    if (blocklist) blocklist.close();
    bool ok=!LittleFS.exists(BLOCKLIST_PATH) || LittleFS.remove(BLOCKLIST_PATH);
    reopenBlocklist();
    web.send(ok ? 200 : 507,"text/plain; charset=utf-8",ok ? "公共名单已清空，自定义规则保留。" : "清空失败，请重试。");
  });
  web.on("/update", HTTP_POST, handleFwUpdateDone, handleFwUpload);  // firmware OTA (auth inside handleFwUpload)
  web.on("/fetchnow", []() { if (!requireAuth()) return; bool ok = fetchBlocklist(updateUrl); lastCheckMs = millis(); web.send(ok ? 200 : 502, "text/plain; charset=utf-8", updateStatus); });
  web.on("/setupdate", []() {
    if (!requireAuth()) return;
    String url = web.hasArg("u") ? web.arg("u") : updateUrl; url.trim();
    uint32_t seconds = updateIntervalS, hours=seconds/3600;
    if (!validUpdateUrl(url) || (web.hasArg("interval_s") ? (!number(web.arg("interval_s"),2592000,seconds)||!seconds) : (web.hasArg("h") && (!number(web.arg("h"),720,hours)||!hours)))) {
      web.send(400, "text/plain; charset=utf-8", "地址必须为 HTTP/HTTPS 或留空；更新间隔为 1 秒至 720 小时。"); return;
    }
    if(!web.hasArg("interval_s")&&web.hasArg("h"))seconds=hours*3600UL;
    String format=web.hasArg("f") ? web.arg("f") : updateFormat;
    String field=web.hasArg("p") ? web.arg("p") : updateField; field.trim(); ListFormat parsed;
    if (!parseFormat(format,parsed) || !validJsonField(field)) {
      web.send(400,"text/plain; charset=utf-8","格式须为 auto/bin/txt/json；JSON 路径示例 data.domains，最多 127 字节。"); return;
    }
    String config;size_t configBytes=url.length()+String(seconds).length()+format.length()+field.length()+6;
    if (!config.reserve(configBytes)||!config.concat(url)||!config.concat("\ns:")||!config.concat(String(seconds))||!config.concat("\n")||!config.concat(format)||!config.concat("\n")||!config.concat(field)||!config.concat("\n")||config.length()!=configBytes||!TextStorage::replace("/update.cfg",config)) {
      web.send(507, "text/plain; charset=utf-8", "保存失败，原设置已保留。"); return;
    }
    updateUrl = url; updateIntervalS = seconds; updateFormat=format; updateField=field; lastCheckMs = millis(); web.send(200, "text/plain", "ok");
  });
  web.begin();
  ArduinoOTA.setHostname(networkHostname());   // pio run -t upload --upload-port c3adblock.local
  ArduinoOTA.setPassword(OTA_PASS);      // network OTA was unauthenticated upstream
  ArduinoOTA.begin();
  if (!HardwareLoad::begin(totalBlocked+totalAllowed)) Serial.println("[metrics] CPU sampling unavailable");
  Serial.println("DNS :53 + dashboard :80 + OTA up");
}

void loop() {
  LanJson::pollReads();networkTick();
  ArduinoOTA.handle();
  web.handleClient();
  if (!blockingOn && resumeAt && (int32_t)(millis() - resumeAt) >= 0) { blockingOn = true; resumeAt = 0; }
  bool busy = handleDns();
  static uint32_t lastReconnect = 0;
  if (WiFi.status() != WL_CONNECTED && millis()-lastReconnect >= 30000) {
    lastReconnect = millis(); WiFi.reconnect();
  }
  bool listFetched=false;
  if (!networkConfig.pending() && updateUrl.length()) {               // periodic remote blocklist auto-update
    uint32_t now = millis();
    if (lastCheckMs == 0) lastCheckMs = now;   // skip an immediate fetch on boot
    else if (now - lastCheckMs >= updateIntervalS * 1000UL) { lastCheckMs = now; fetchBlocklist(updateUrl);listFetched=true; }
  }
  if(!networkConfig.pending()&&!busy&&!listFetched&&!fwStarted&&WiFi.status()==WL_CONNECTED)LanJson::tick();
  HardwareLoad::update(totalBlocked+totalAllowed);
  // A sustained stream of DNS packets must not suppress IDLE indefinitely.
  yieldIdle();
  if (!busy) delay(1);   // sleep only when idle: full speed under load, cool when quiet
}
