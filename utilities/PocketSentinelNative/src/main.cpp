#include <Arduino.h>
#include <M5Cardputer.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <SPI.h>
#include <SD.h>
#include "tiny_intent.h"
#include "lab_access.h"

// PocketSentinel native lab exercise runner. Standard Wi-Fi association and
// a fixed canary service only. No credential guessing or exploit execution.
namespace UI {
  bool stopped = false;
  void screen(const String &title, const String &body) {
    auto &d = M5Cardputer.Display;
    d.fillScreen(TFT_BLACK);
    d.setTextSize(1);
    d.setTextColor(TFT_CYAN, TFT_BLACK);
    d.setCursor(4, 5);
    d.println(title);
    d.drawFastHLine(0, 17, d.width(), TFT_CYAN);
    d.setCursor(4, 24);
    d.setTextColor(TFT_WHITE, TFT_BLACK);
    d.setTextWrap(true);
    d.println(body);
  }
  void releaseKeys() {
    do { M5Cardputer.update(); delay(15); }
    while (M5Cardputer.Keyboard.isPressed());
  }
  bool stop() {
    M5Cardputer.update();
    if (M5Cardputer.Keyboard.isPressed()) {
      auto &k=M5Cardputer.Keyboard.keysState();
      if (k.tab || k.del) stopped = true;
    }
    return stopped;
  }
  String input(const String &title, const String &help, bool secret=false) {
    String value;
    releaseKeys();
    while (true) {
      String shown=value;
      if (secret) { shown=""; for(size_t i=0;i<value.length();++i) shown+='*'; }
      screen(title, help+"\n\n"+shown+"\n\nEnter: confirm | Tab: cancel");
      while (true) {
        M5Cardputer.update();
        if (M5Cardputer.Keyboard.isChange() && M5Cardputer.Keyboard.isPressed()) break;
        delay(15);
      }
      auto k=M5Cardputer.Keyboard.keysState();
      if(k.tab) { stopped=true; return ""; }
      if(k.enter) return value;
      if(k.del && value.length()) value.remove(value.length()-1);
      for(char c:k.word) if(c>=32 && c<=126 && value.length()<80) value+=c;
    }
  }
}
namespace Audit {
  bool sdOK=false;
  String run;
  void log(const String &step, const String &result) {
    if(!sdOK) return;
    File f=SD.open("/pocketsentinel.csv", FILE_APPEND);
    if(f) {
      f.printf("%s,%lu,%s,%s\n",run.c_str(),(unsigned long)millis(),step.c_str(),result.c_str());
      f.close();
    }
  }
}
namespace Network {
  bool privateIP(const IPAddress &ip) {
    return ip[0]==10 || (ip[0]==172 && ip[1]>=16 && ip[1]<=31) ||
           (ip[0]==192 && ip[1]==168);
  }
  bool associate(const String &ssid, const String &password) {
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false);
    WiFi.begin(ssid.c_str(),password.c_str());
    uint32_t start=millis();
    while(WiFi.status()!=WL_CONNECTED && millis()-start<15000) {
      if(UI::stop()) return false;
      delay(50);
    }
    return WiFi.status()==WL_CONNECTED;
  }
  bool canary(const IPAddress &ip, const char *event) {
    if(UI::stop() || !privateIP(ip) || WiFi.status()!=WL_CONNECTED) return false;
    WiFiClient client;
    HTTPClient req;
    req.setConnectTimeout(1500);
    req.setTimeout(1500);
    req.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    String url="http://"+ip.toString()+":8765/sentinel/"+event+"?run="+Audit::run;
    if(!req.begin(client,url)) return false;
    req.addHeader("X-PocketSentinel",Audit::run);
    int code=req.GET();
    req.end();
    return code==200;
  }
}
namespace Planner {
  enum Goal { INVALID, REACH, LOGS, ALERTS, BOTH, WIFI_ONLY };
  Goal interpret(String goal) {
    switch(TinyIntent::infer(goal)) {
      case 0: return REACH;
      case 1: return LOGS;
      case 2: return ALERTS;
      case 3: return BOTH;
      case 4: return WIFI_ONLY;
      default: return INVALID;
    }
  }
  const char* describe(Goal g) {
    switch(g) {
      case REACH: return "Canary reachability";
      case LOGS: return "Logging exercise";
      case ALERTS: return "Alert exercise";
      case BOTH: return "Logging + alerts";
      case WIFI_ONLY: return "Wi-Fi association only";
      default: return "Unsupported";
    }
  }
  bool action(const IPAddress &ip,const char *name) {
    if(UI::stop()) return false;
    UI::screen("Exercise running", String(name)+"\nDel: stop between actions");
    bool ok=Network::canary(ip,name);
    Audit::log(name,ok?"http_200":"no_ack");
    return ok;
  }
  String execute(Goal goal,const IPAddress &ip) {
    if(goal==WIFI_ONLY) return "Wi-Fi association succeeded.";
    if(!action(ip,"health")) return "No canary acknowledgement. Check logs; this alone does not prove isolation.";
    if(goal==REACH) return "Canary reachable.";
    bool ok=true;
    if(goal==LOGS) ok=action(ip,"log-test");
    else if(goal==ALERTS) ok=action(ip,"alert-test");
    else if(goal==BOTH) {
      const bool logsFirst=(esp_random() & 1)!=0;
      ok=action(ip,logsFirst?"log-test":"alert-test");
      if(ok && !UI::stop()) { delay(300); ok=action(ip,logsFirst?"alert-test":"log-test"); }
    }
    return UI::stopped?"Stopped.":(ok?"Canary acknowledged. Correlate run ID with blue-team events.":"Canary did not acknowledge a test.");
  }
}
void setup() {
  auto cfg=M5.config();
  M5Cardputer.begin(cfg,true);
  M5Cardputer.Display.setRotation(1);
  SPI.begin(40,39,14,12);
  Audit::sdOK=SD.begin(12,SPI,10000000);
}
void loop() {
  UI::stopped=false;
  String goal=UI::input("PocketSentinel LAB","Goal: full, logs, alerts, reach, firewall, or wifi only");
  if(UI::stopped) return;
  auto mode=Planner::interpret(goal);
  if(mode==Planner::INVALID) { UI::screen("Unsupported goal","Choose a supported lab goal."); delay(1500); return; }
  String ssid=UI::input("Lab network","Enter your designated lab SSID");
  if(UI::stopped || ssid.length()==0 || ssid.length()>32) return;
  String password=UI::input("Lab Wi-Fi password","Known lab password; blank for open lab",true);
  if(UI::stopped) return;
  IPAddress ip;
  if(mode!=Planner::WIFI_ONLY) {
    String target=UI::input("Lab receiver","Enter private IPv4, port 8765");
    if(UI::stopped) return;
    if(!ip.fromString(target) || !Network::privateIP(ip)) {
      UI::screen("Invalid target","Private IPv4 required."); delay(1500); return;
    }
  }
  IPAddress adminIP, deviceIP;
  String adminToken, deviceToken;
  if(mode==Planner::BOTH) {
    String a=UI::input("Admin lab fixture","Private IPv4 for admin-test fixture");
    if(UI::stopped || !adminIP.fromString(a) || !LabAccess::privateIP(adminIP)) return;
    String d=UI::input("Device lab fixture","Private IPv4 for device-test fixture");
    if(UI::stopped || !deviceIP.fromString(d) || !LabAccess::privateIP(deviceIP)) return;
    adminToken=UI::input("Admin fixture token","Use disposable lab token only",true);
    if(UI::stopped || !LabAccess::validToken(adminToken)) return;
    deviceToken=UI::input("Device fixture token","Use disposable lab token only",true);
    if(UI::stopped || !LabAccess::validToken(deviceToken)) return;
  }
  String confirm=UI::input("Review inferred plan",String(Planner::describe(mode))+
    (mode==Planner::BOTH?" + two fixture access checks":"")+"\nType START to run on your lab");
  if(UI::stopped || confirm!="START") return;
  Audit::run="ps-"+String((unsigned long)(esp_random()%999999999UL));
  Audit::log("run","start");
  UI::releaseKeys();
  UI::screen("Joining lab network","Single standard Wi-Fi association. Del: stop");
  bool joined=Network::associate(ssid,password);
  password="";
  Audit::log("wifi",joined?"connected":"not_connected");
  String result=joined?Planner::execute(mode,ip):"Wi-Fi connection not established.";
  if(joined && mode==Planner::BOTH && !UI::stop()) {
    UI::screen("Admin fixture","One designated access attempt");
    auto admin=LabAccess::request(adminIP,LabAccess::ADMIN_FIXTURE,adminToken);
    Audit::log("admin_fixture",LabAccess::label(admin));
    result=String("Admin: ")+LabAccess::label(admin);
    if(!UI::stop()) {
      UI::screen("Device fixture","One designated access attempt");
      auto device=LabAccess::request(deviceIP,LabAccess::DEVICE_FIXTURE,deviceToken);
      Audit::log("device_fixture",LabAccess::label(device));
      result+="\nDevice: "; result+=LabAccess::label(device);
    }
  }
  adminToken=""; deviceToken="";
  if(UI::stopped) result="Stopped.";
  WiFi.disconnect(true,false);
  Audit::log("run",UI::stopped?"stopped":"end");
  UI::screen("Exercise result",result+"\n\nRun: "+Audit::run+"\nSD: "+(Audit::sdOK?"pocketsentinel.csv":"unavailable")+"\nEnter: new run");
  UI::releaseKeys();
  while(true) {
    M5Cardputer.update();
    if(M5Cardputer.Keyboard.isPressed() && M5Cardputer.Keyboard.keysState().enter) break;
    delay(25);
  }
}
