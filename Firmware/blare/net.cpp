// Wi-Fi, the first-time setup portal and the settings web page.
//
// Setup:  Blare opens an open Wi-Fi network "Blare-Setup". Join it with your phone and the setup page
//         pops up (or open http://192.168.4.1). Pick your Wi-Fi and time zone, then Save.
// Normal: open http://blare.local (or the IP shown on the Wi-Fi screen) to edit alarms and settings.

#include "net.h"
#include "config.h"
#include "settings.h"
#include "timekeeping.h"
#include "timezones.h"
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>

static WebServer server(80);
static DNSServer dns;

static bool portal = false;
static uint32_t portalStart = 0;
static bool haveCreds = false;
static String ssid, pass;
static bool mdnsStarted = false;
static uint32_t lastAttempt = 0;
static uint32_t stopPortalAt = 0;   // deferred so the browser gets its reply first
static uint32_t startPortalAt = 0;

static const char *const DAY_NAMES[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

// ---------------------------------------------------------------- html helpers

static String esc(const String &in) {
  String s;
  s.reserve(in.length() + 8);
  for (char c : in) {
    switch (c) {
      case '&': s += F("&amp;"); break;
      case '<': s += F("&lt;"); break;
      case '>': s += F("&gt;"); break;
      case '"': s += F("&quot;"); break;
      case '\'': s += F("&#39;"); break;
      default: s += c;
    }
  }
  return s;
}

static String pageStart(const char *title) {
  String s = F("<!doctype html><html><head><meta charset=utf-8>"
               "<meta name=viewport content='width=device-width,initial-scale=1'><title>");
  s += title;
  s += F("</title><style>"
         "body{font-family:system-ui,sans-serif;background:#111;color:#eee;max-width:560px;margin:auto;padding:14px}"
         "h1{color:#F7891F;margin:.2em 0}h2{color:#FFD23F;font-size:1.1em;margin:1.4em 0 .4em}"
         "label{display:block;margin:.55em 0}"
         "input,select,button{font-size:1em;padding:.35em;border-radius:6px;border:1px solid #555;background:#222;color:#eee}"
         "input[type=checkbox]{width:1.2em;height:1.2em;vertical-align:middle}"
         "button{background:#E01B1B;border:0;color:#fff;padding:.6em 1.3em;margin-top:1em;cursor:pointer}"
         ".al{border:1px solid #333;border-radius:8px;padding:.5em .7em;margin:.5em 0}"
         ".days label{display:inline-block;margin:.3em .5em .1em 0}"
         "small{color:#999}"
         "#pv{border-radius:8px;padding:1.2em 1em .6em;margin:.5em 0;text-align:center}"
         "#pv b{display:block;font:300 3em monospace;letter-spacing:.05em}#pv span{opacity:.42;font-size:.8em}"
         ".seg button{background:#222;border:1px solid #555;margin:.3em .3em .5em 0;padding:.4em 1em}"
         ".seg button.on{background:#eee;color:#111}"
         "#wh{display:block;width:240px;height:240px;touch-action:none;margin:.3em 0}"
         "</style></head><body><h1>Blare</h1>");
  return s;
}

static String tzOptions(uint8_t selected) {
  String s;
  for (uint8_t i = 0; i < TZ_COUNT; i++) {
    s += F("<option value=");
    s += i;
    if (i == selected) s += F(" selected");
    s += '>';
    s += TIMEZONES[i].label;
    s += F("</option>");
  }
  return s;
}

static String hourOptions(uint8_t selected) {
  String s;
  char buf[8];
  for (uint8_t h = 0; h < 24; h++) {
    snprintf(buf, sizeof(buf), "%02d:00", h);
    s += F("<option value=");
    s += h;
    if (h == selected) s += F(" selected");
    s += '>';
    s += buf;
    s += F("</option>");
  }
  return s;
}

// ---------------------------------------------------------------- pages

static void sendSetupPage() {
  String s = pageStart("Blare setup");
  s += F("<p>Connect Blare to your Wi-Fi.</p><form method=post action=/save>"
         "<input type=hidden name=portal value=1>"
         "<label>Wi-Fi network<br><input name=ssid list=nets required autocomplete=off value='");
  s += esc(ssid);
  s += F("'></label><datalist id=nets>");
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_FAILED) WiFi.scanNetworks(true);
  for (int i = 0; i < n; i++) {
    if (WiFi.SSID(i).length() == 0) continue;
    s += F("<option value='");
    s += esc(WiFi.SSID(i));
    s += F("'>");
  }
  s += F("</datalist><label>Password<br><input name=pass type=password></label>"
         "<label>Time zone<br><select name=tz>");
  s += tzOptions(settings.tzIndex);
  s += F("</select></label><button>Save and connect</button></form>"
         "<p><small>Not seeing your network? Reload this page after a few seconds.</small></p></body></html>");
  server.send(200, "text/html", s);
}

static void sendMainPage() {
  String s = pageStart("Blare");
  tm t;
  if (timeLocal(t)) {
    char buf[40];
    strftime(buf, sizeof(buf), "%a %d %b %Y, %H:%M", &t);
    s += F("<p><small>Clock time: ");
    s += buf;
    s += F("</small></p>");
  }
  s += F("<form method=post action=/save><h2>Alarms</h2>");
  for (uint8_t i = 0; i < MAX_ALARMS; i++) {
    const AlarmCfg &a = settings.alarms[i];
    char tb[8];
    snprintf(tb, sizeof(tb), "%02d:%02d", a.hour, a.minute);
    String p = String("a") + i;
    s += F("<div class=al><label><input type=checkbox name=");
    s += p + "e";
    if (a.enabled) s += F(" checked");
    s += F("> <b>Alarm ");
    s += i + 1;
    s += F("</b></label><input type=time name=");
    s += p + "t";
    s += F(" value=");
    s += tb;
    s += F(" required><div class=days>");
    for (uint8_t k = 0; k < 7; k++) {
      uint8_t wd = (k + 1) % 7;  // Monday first
      s += F("<label><input type=checkbox name=");
      s += p + "d" + wd;
      if (a.days & (1 << wd)) s += F(" checked");
      s += '>';
      s += DAY_NAMES[wd];
      s += F("</label>");
    }
    s += F("</div><small>No days ticked = rings once.</small></div>");
  }

  s += F("<h2>Clock</h2><label>Time format <select name=fmt><option value=24");
  if (settings.use24h) s += F(" selected");
  s += F(">24-hour</option><option value=12");
  if (!settings.use24h) s += F(" selected");
  s += F(">12-hour</option></select></label><label>Time zone <select name=tz>");
  s += tzOptions(settings.tzIndex);
  s += F("</select></label>");

  s += F("<h2>Screen</h2><label>Dim from <select name=ds>");
  s += hourOptions(settings.dimStart);
  s += F("</select> until <select name=de>");
  s += hourOptions(settings.dimEnd);
  s += F("</select></label><label>Day brightness <input type=number name=db min=10 max=100 step=10 value=");
  s += settings.dayBrightness;
  s += F(">%</label><label>Night brightness <input type=number name=nb min=0 max=100 step=10 value=");
  s += settings.nightBrightness;
  s += F(">% <small>(0 = off)</small></label>");

  // Colour wheel: pick the text or the background colour, with a brightness slider and a live preview.
  char fc[8], bc[8];
  snprintf(fc, sizeof(fc), "#%06lX", (unsigned long)settings.textColor);
  snprintf(bc, sizeof(bc), "#%06lX", (unsigned long)settings.bgColor);
  s += F("<h2>Colours</h2><div id=pv><b>14:35</b><span>Sun 6 Dec</span></div>"
         "<div class=seg><button type=button id=tf class=on>Text</button><button type=button id=tb>Background</button></div>"
         "<canvas id=wh width=240 height=240></canvas>"
         "<label>Brightness <input type=range id=vv min=0 max=100></label>"
         "<input type=hidden name=fc id=fc value='");
  s += fc;
  s += F("'><input type=hidden name=bc id=bc value='");
  s += bc;
  s += F("'><small>The background turns black during the dim hours.</small><br>"
         "<button>Save</button></form>"
         "<script>"
         "const W=document.getElementById('wh'),X=W.getContext('2d'),V=document.getElementById('vv'),"
         "P=document.getElementById('pv'),F=document.getElementById('fc'),B=document.getElementById('bc');"
         "let tgt=F;"
         "const h2r=(h,s,v)=>{const f=n=>{const k=(n+h/60)%6;return v-v*s*Math.max(0,Math.min(k,4-k,1))};"
         "return[f(5),f(3),f(1)].map(x=>Math.round(x*255))};"
         "const hx=c=>'#'+c.map(x=>x.toString(16).padStart(2,'0')).join('');"
         "const r2h=hex=>{const n=parseInt(hex.slice(1),16),r=(n>>16)/255,g=(n>>8&255)/255,b=(n&255)/255,"
         "mx=Math.max(r,g,b),d=mx-Math.min(r,g,b);let h=0;if(d){h=mx==r?((g-b)/d)%6:mx==g?(b-r)/d+2:(r-g)/d+4;h*=60;"
         "if(h<0)h+=360}return[h,mx?d/mx:0,mx]};"
         "let hsv=[0,0,1];"
         "function wheel(){const im=X.createImageData(240,240),v=hsv[2];for(let y=0;y<240;y++)for(let x=0;x<240;x++){"
         "const dx=x-120,dy=y-120,r=Math.hypot(dx,dy)/118,i=(y*240+x)*4;if(r>1){im.data[i+3]=0;continue}"
         "const c=h2r((Math.atan2(dy,dx)*180/Math.PI+360)%360,r,v);im.data.set([...c,255],i)}X.putImageData(im,0,0);"
         "const a=hsv[0]*Math.PI/180,rr=hsv[1]*118;X.strokeStyle=v>.5?'#000':'#fff';X.lineWidth=2;X.beginPath();"
         "X.arc(120+Math.cos(a)*rr,120+Math.sin(a)*rr,7,0,7);X.stroke()}"
         "function show(){P.style.color=F.value;P.style.background=B.value}"
         "function load(t){tgt=t;hsv=r2h(t.value);V.value=Math.round(hsv[2]*100);"
         "document.getElementById('tf').className=t==F?'on':'';document.getElementById('tb').className=t==B?'on':'';wheel()}"
         "function set(){tgt.value=hx(h2r(hsv[0],hsv[1],hsv[2]));show()}"
         "function pick(e){const b=W.getBoundingClientRect(),x=(e.clientX-b.left)*240/b.width-120,"
         "y=(e.clientY-b.top)*240/b.height-120;hsv[0]=(Math.atan2(y,x)*180/Math.PI+360)%360;"
         "hsv[1]=Math.min(1,Math.hypot(x,y)/118);set();wheel()}"
         "W.addEventListener('pointerdown',e=>{W.setPointerCapture(e.pointerId);pick(e)});"
         "W.addEventListener('pointermove',e=>{if(e.buttons)pick(e)});"
         "V.addEventListener('input',()=>{hsv[2]=V.value/100;set();wheel()});"
         "document.getElementById('tf').onclick=()=>load(F);document.getElementById('tb').onclick=()=>load(B);"
         "show();load(F);"
         "</script>");

  s += F("<h2>Wi-Fi</h2><p><small>Connected to ");
  s += esc(ssid);
  s += F(" (");
  s += WiFi.localIP().toString();
  s += F(")</small></p><form method=post action=/wifi><button>Change Wi-Fi</button></form></body></html>");
  server.send(200, "text/html", s);
}

static void sendMessage(const char *title, const String &msg) {
  String s = pageStart(title);
  s += F("<p>");
  s += msg;
  s += F("</p></body></html>");
  server.send(200, "text/html", s);
}

// ---------------------------------------------------------------- handlers

static void handleRoot() {
  if (portal) sendSetupPage();
  else sendMainPage();
}

static void handleSave() {
  if (server.hasArg("portal")) {
    ssid = server.arg("ssid");
    ssid.trim();
    pass = server.arg("pass");
    if (ssid.length() == 0) {
      sendSetupPage();
      return;
    }
    wifiCredsSave(ssid, pass);
    haveCreds = true;
    int tz = server.arg("tz").toInt();
    if (tz >= 0 && tz < TZ_COUNT) settings.tzIndex = tz;
    settingsSave();
    timeStartNtp();
    sendMessage("Blare setup", "Saved! Blare is connecting to <b>" + esc(ssid) +
                                   "</b>. Switch your phone back to your normal Wi-Fi, then open "
                                   "<b>http://blare.local</b> to set your alarms.");
    stopPortalAt = millis() + 2000;
    return;
  }

  settings.use24h = server.arg("fmt") != "12";
  int tz = server.arg("tz").toInt();
  if (tz >= 0 && tz < TZ_COUNT) settings.tzIndex = tz;
  settings.dimStart = constrain(server.arg("ds").toInt(), 0, 23);
  settings.dimEnd = constrain(server.arg("de").toInt(), 0, 23);
  settings.dayBrightness = constrain(server.arg("db").toInt(), 10, 100);
  settings.nightBrightness = constrain(server.arg("nb").toInt(), 0, 100);
  if (server.arg("fc").length() == 7) settings.textColor = strtoul(server.arg("fc").c_str() + 1, nullptr, 16) & 0xFFFFFF;
  if (server.arg("bc").length() == 7) settings.bgColor = strtoul(server.arg("bc").c_str() + 1, nullptr, 16) & 0xFFFFFF;

  for (uint8_t i = 0; i < MAX_ALARMS; i++) {
    AlarmCfg &a = settings.alarms[i];
    String p = String("a") + i;
    a.enabled = server.hasArg(p + "e");
    int h, m;
    if (sscanf(server.arg(p + "t").c_str(), "%d:%d", &h, &m) == 2 && h >= 0 && h < 24 && m >= 0 && m < 60) {
      a.hour = h;
      a.minute = m;
    }
    a.days = 0;
    for (uint8_t wd = 0; wd < 7; wd++)
      if (server.hasArg(p + "d" + wd)) a.days |= 1 << wd;
  }
  settingsSave();
  timeStartNtp();  // picks up a time zone change

  server.sendHeader("Location", "/");
  server.send(303);
}

static void handleWifi() {
  sendMessage("Blare", "Blare is now in setup mode. Join the Wi-Fi network <b>Blare-Setup</b> on your phone "
                       "and the setup page will open.");
  startPortalAt = millis() + 1500;
}

static void handleNotFound() {
  if (portal) {  // captive portal: send every unknown URL (phone connectivity checks) to the setup page
    server.sendHeader("Location", "http://192.168.4.1/");
    server.send(302);
  } else {
    server.send(404, "text/plain", "Not found");
  }
}

// ---------------------------------------------------------------- public

static void connectSta() {
  lastAttempt = millis();
  WiFi.begin(ssid.c_str(), pass.c_str());
}

static void stopPortal() {
  dns.stop();
  WiFi.softAPdisconnect(true);
  portal = false;
  WiFi.mode(WIFI_STA);
  if (haveCreds) connectSta();
}

void netStartPortal() {
  if (portal) return;
  portal = true;
  portalStart = millis();
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(SETUP_AP_NAME);
  delay(100);
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", WiFi.softAPIP());
  WiFi.scanNetworks(true);
}

void netBegin() {
  WiFi.persistent(false);
  WiFi.setHostname(HOSTNAME);
  haveCreds = wifiCredsLoad(ssid, pass);

  server.on("/", HTTP_GET, handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/wifi", HTTP_POST, handleWifi);
  server.onNotFound(handleNotFound);

  if (haveCreds) {
    WiFi.mode(WIFI_STA);
    connectSta();
  } else {
    netStartPortal();
  }
  server.begin();
  timeStartNtp();
}

void netUpdate() {
  uint32_t now = millis();
  if (portal) dns.processNextRequest();
  server.handleClient();

  if (stopPortalAt && (int32_t)(now - stopPortalAt) >= 0) {
    stopPortalAt = 0;
    stopPortal();
  }
  if (startPortalAt && (int32_t)(now - startPortalAt) >= 0) {
    startPortalAt = 0;
    netStartPortal();
  }
  if (portal && haveCreds && now - portalStart > PORTAL_TIMEOUT_MS) stopPortal();

  // Keep trying to reconnect if the network drops or was unavailable at boot.
  if (!portal && haveCreds && WiFi.status() != WL_CONNECTED && now - lastAttempt > 60000) {
    WiFi.disconnect();
    connectSta();
  }

  if (!mdnsStarted && WiFi.status() == WL_CONNECTED) {
    mdnsStarted = MDNS.begin(HOSTNAME);
    if (mdnsStarted) MDNS.addService("http", "tcp", 80);
  }
}

bool netPortalActive() { return portal; }
bool netConnected() { return WiFi.status() == WL_CONNECTED; }
bool netHasCreds() { return haveCreds; }
String netSsid() { return ssid; }
String netIp() { return WiFi.localIP().toString(); }
