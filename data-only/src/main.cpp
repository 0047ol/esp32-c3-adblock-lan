// C3 Data: standalone LAN JSON service. No DNS listener or filtering.
#include <Arduino.h>
#include <rom/rtc.h>
#include <math.h>
#include <WiFi.h>
#include <LittleFS.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <Update.h>            // firmware OTA
#include <HTTPClient.h>        // remote JSON fetch
#include <WiFiClientSecure.h>  // https fetch
#include <ArduinoOTA.h>        // network firmware flashing (pio run over wifi)
#include <Preferences.h>       // NVS store for provisioned WiFi creds
#include <esp_partition.h>
#include <esp_timer.h>
#include <esp_system.h>
#include "lan_json.h"
#include "json_file.h"
#include "hardware_load.h"
#include "text_storage.h"
#include "json_response.h"
#include "cooperative_web.h"
#include "cooperative_file.h"
#include "portal_i18n.h"
#include "secrets.h"   // WIFI_SSID / WIFI_PASS — used only as a FALLBACK if no creds
                       // have been provisioned via the captive portal (copy secrets.example.h)

static void jsonProgress();
static bool networkChangePending();
static const char* networkHostname();
CooperativeWebServer web(80,jsonProgress);
Preferences prefs;
String portalOpts;

static bool number(const String& s, uint32_t max, uint32_t& out) {
  if (!s.length()) return false;
  uint32_t n = 0;
  for (char c : s) {
    if (c < '0' || c > '9' || n > max/10 || (n == max/10 && uint32_t(c-'0') > max%10)) return false;
    n = n*10 + c-'0';
  }
  out = n; return true;
}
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
  if(!requireReadAuth())return;
  HardwareLoad::update();
  uint32_t heap=ESP.getFreeHeap(),total=ESP.getHeapSize();
  size_t fsTotal,fsUsed;FilesystemSpace::info(fsTotal,fsUsed);
  JsonResponse j(web);j.object();
  j.text("version","2026.12.09-data.5");j.text("edition","data-only");
  j.text("hostname",networkHostname());j.text("ip",WiFi.localIP().toString());j.text("mac",WiFi.macAddress());
  j.number("uptimeSeconds",uint64_t(esp_timer_get_time())/1000000);
  j.number("resetReason",(int)esp_reset_reason());j.number("cpuResetReason",(int)rtc_get_reset_reason(0));
  j.number("heap",heap);j.number("heapTotal",total);j.number("heapMin",ESP.getMinFreeHeap());j.number("heapLargest",ESP.getMaxAllocHeap());
  j.decimal("heapFreePct",total?LoadMath::percent(heap,total):NAN);
  j.decimal("cpuUsage",HardwareLoad::usage);j.number("cpuMHz",ESP.getCpuFreqMHz());j.number("cpuCores",portNUM_PROCESSORS);j.number("sampleMs",HardwareLoad::sampleMs);
  j.number("fsUsed",fsUsed);j.number("fsTotal",fsTotal);j.number("rssi",WiFi.RSSI());j.decimal("temp",temperatureRead());
  j.boolean("defcreds",!strcmp(WEB_PASS,"CHANGE_ME_WEB_PASSWORD")||!strcmp(OTA_PASS,"CHANGE_ME_OTA_PASSWORD"));
  j.endObject();j.finish();
}
// Management writes require a session or compatible Basic Auth plus a same-origin header.
static const char* CSRF_HEADER = "X-Requested-With";
static const char* CSRF_VALUE  = "c3-adblock";
static bool requireAuth() {
  if (web.header(CSRF_HEADER) != CSRF_VALUE) { web.send(403, "text/plain; charset=utf-8", "请求缺少必要的校验信息，请从管理页面操作。"); return false; }
  if (hasReadAccess()) return true;
  web.send(401,"application/json; charset=utf-8","{\"error\":\"需要登录\"}");return false;
}

static void yieldIdle(){
  // A zero-tick yield cannot run FreeRTOS's lower-priority idle task. Give it
  // a real scheduling slot during long uploads/validation, without sleeping
  // for every 256-byte parser read. Let other system tasks run between these slots.
  static uint32_t lastIdle=0;
  if((uint32_t)(millis()-lastIdle)>=8){delay(1);lastIdle=millis();}
}
static void jsonProgress(){web.pollPending();LanJson::pollReads();yieldIdle();}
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
    // image. Let IDLE run without disabling the watchdog.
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

// ---------- WiFi provisioning (direct AP page) ----------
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
    "<title>C3 Data Wi-Fi 配网</title>"
    "<body style='font:16px system-ui,sans-serif;max-width:420px;margin:36px auto;padding:0 16px;background:#0d1117;color:#c9d1d9'>"
    "<h2>&#128737; C3 Data &mdash; Wi-Fi 配网</h2>"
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
                             "请将手机切回同一个路由器的 Wi-Fi，然后访问 <b>c3data.local</b>。<br>如果无法打开，可在路由器中查看设备 IP，再用 IP 访问。" + String(FPSTR(PORTAL_I18N_SCRIPT)) + "</body></html>");
  delay(900); ESP.restart();
}
// Never returns — blocks in the portal loop until creds are saved (then reboots).
static void startConfigPortal() {
  int n = WiFi.scanNetworks();                 // scan while still in STA mode (no APSTA)
  portalOpts = "";
  for (int i = 0; i < n && i < 15; i++) portalOpts += "<option value='" + htmlEscape(WiFi.SSID(i)) + "'>";
  uint8_t mac[6]; WiFi.macAddress(mac);
  char ap[24]; snprintf(ap, sizeof(ap), "C3-Data-%02X%02X", mac[4], mac[5]);
  WiFi.mode(WIFI_AP); WiFi.softAP(ap);
  IPAddress apIP = WiFi.softAPIP();
  web.on("/", handlePortalRoot);
  web.on("/wifisave", HTTP_POST, handleWifiSave);
  web.onNotFound(handlePortalRoot);            // any setup request -> the form
  web.begin();
  Serial.printf("\n[setup] No WiFi. Join open network \"%s\" then open http://%s\n",
                ap, apIP.toString().c_str());
  // A configured device that merely failed to join (router rebooting, weak signal) must not
  // get stuck here: if nobody is using the portal, reboot and retry WiFi every 3 minutes.
  const bool configured = hasCreds();
  uint32_t t0 = millis();
  while (true) {
    web.handleClient(); delay(2);
    if (WiFi.softAPgetStationNum() > 0) t0 = millis();          // someone is setting it up
    if (configured && millis() - t0 > 180000UL) { Serial.println("[setup] retrying WiFi"); ESP.restart(); }
  }
}

void setup() {
  Serial.begin(115200); delay(300);
  Serial.println("\n[c3-data] booting");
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

  {
    const char* hdrs[] = { CSRF_HEADER, "Content-Type", "Content-Length", "If-None-Match", "If-Match", "X-C3-Session", "X-API-Key", "X-C3-Firmware-Size" };
    web.collectHeaders(hdrs, sizeof(hdrs) / sizeof(hdrs[0]));
  }
  LanJson::begin(web,requireAuth,hasReadAccess,fetchJson,jsonProgress);
  web.on("/login",HTTP_POST,handleLogin);
  web.on("/logout",HTTP_POST,handleLogout);
  web.on("/", HTTP_GET, []() { serveDashboard(); });
  web.on("/stats.json", handleStats);
  web.on("/api/network",HTTP_GET,handleNetworkRead);
  web.addHandler(new BoundedHttp(web,"/api/network",192,requireAuth,routeNetworkWrite,jsonProgress));
  web.on("/forgetwifi", []() {
    if (!requireAuth()) return;
    if (!prefs.begin("wifi", false)) { web.send(507, "text/plain; charset=utf-8", "无法打开 Wi-Fi 配置存储。"); return; }
    bool cleared = prefs.clear();
    if (cleared) { prefs.putBool("portal", true); cleared = prefs.getBool("portal", false); }
    prefs.end();
    if (!cleared) { web.send(507, "text/plain; charset=utf-8", "Wi-Fi 配置清除失败，请重试。"); return; }
    web.send(200, "text/plain; charset=utf-8", "Wi-Fi 信息已清除，设备正在重启。请连接 C3-Data 热点重新配网。");
    delay(500); ESP.restart();
  });
  web.on("/update",HTTP_POST,handleFwUpdateDone,handleFwUpload);
  web.onNotFound([](){web.send(404,"text/plain","not_found");});
  web.begin();
  ArduinoOTA.setHostname(networkHostname());ArduinoOTA.setPassword(OTA_PASS);ArduinoOTA.begin();
  if(!HardwareLoad::begin())Serial.println("[metrics] CPU sampling unavailable");
  Serial.println("LAN JSON + dashboard :80 + OTA up");
}

void loop(){
  LanJson::pollReads();networkTick();ArduinoOTA.handle();web.handleClient();
  static uint32_t lastReconnect=0;
  if(WiFi.status()!=WL_CONNECTED&&millis()-lastReconnect>=30000){lastReconnect=millis();WiFi.reconnect();}
  if(!networkConfig.pending()&&!fwStarted&&WiFi.status()==WL_CONNECTED)LanJson::tick();
  HardwareLoad::update();yieldIdle();delay(1);
}
