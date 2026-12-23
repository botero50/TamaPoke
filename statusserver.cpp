#include "statusserver.h"
#include "pet.h"
#include "dex.h"
#include "wifisync.h"
#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <string.h>

extern Pet pet;  // defined in TamaPoke.ino

static WiFiServer server(80);
static bool running = false;     // server up, Wi-Fi joined
static bool joining = false;     // Wi-Fi join in progress
static uint32_t joinStartMs = 0;
static uint32_t lastTryMs = 0;
static int enabledCache = -1;    // -1 = not read yet

bool statusServerEnabled() {
  if (enabledCache >= 0) return enabledCache == 1;
  Preferences p;
  if (!p.begin("status", true)) return false;
  bool on = p.getBool("enabled", false);  // off by default
  p.end();
  enabledCache = on ? 1 : 0;
  return on;
}

void statusServerSetEnabled(bool on) {
  Preferences p;
  if (!p.begin("status", false)) return;
  p.putBool("enabled", on);
  p.end();
  enabledCache = on ? 1 : 0;
  Serial.printf("status.json %s\n", on ? "enabled" : "disabled");
}

bool statusServerRunning() { return running || joining; }

static void stopServer() {
  if (!running && !joining) return;
  server.stop();
  WiFi.disconnect(true, true);
  WiFi.mode(WIFI_OFF);
  running = joining = false;
  Serial.println("status.json server stopped");
}

static void startJoin(uint32_t nowMs) {
  Preferences p;  // reuse the Wi-Fi credentials wifisync already stores
  if (!p.begin("wifi", true)) return;
  char ssid[33] = "", pass[65] = "";
  p.getString("ssid", ssid, sizeof(ssid));
  p.getString("pass", pass, sizeof(pass));
  p.end();
  if (!ssid[0]) return;  // Wi-Fi not set up: stay off, retry later
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  if (pass[0]) WiFi.begin(ssid, pass);
  else WiFi.begin(ssid);
  joining = true;
  joinStartMs = nowMs;
}

static void serve(WiFiClient &c) {
  String req = c.readStringUntil('\n');
  while (c.available()) c.read();  // drain headers
  if (!req.startsWith("GET /status.json")) {
    c.print("HTTP/1.1 404 Not Found\r\nConnection: close\r\n\r\n");
    return;
  }
  const char *species = "egg";
  if (!pet.isEgg() && pet.speciesId >= 1 && pet.speciesId <= DEX_COUNT)
    species = DEX_TBL[pet.speciesId].name;
  char body[160];
  snprintf(body, sizeof(body),
           "{\"species\":\"%s\",\"level\":%u,"
           "\"hunger\":%u,\"happiness\":%u,\"coins\":%lu}",
           species, pet.level(), 100 - pet.fullness, pet.joy,
           (unsigned long)pet.coins);
  c.printf("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n"
           "Access-Control-Allow-Origin: *\r\nContent-Length: %u\r\n"
           "Connection: close\r\n\r\n%s",
           (unsigned)strlen(body), body);
}

void statusServerPoll(uint32_t nowMs, bool radioBusy) {
  if (!statusServerEnabled() || wifiBusy() || radioBusy) {
    stopServer();
    return;
  }
  if (joining) {
    if (WiFi.status() == WL_CONNECTED) {
      joining = false;
      running = true;
      server.begin();
      Serial.printf("status.json at http://%s/status.json\n",
                    WiFi.localIP().toString().c_str());
    } else if (nowMs - joinStartMs > 15000) {
      stopServer();  // join timed out; retry after the pause below
      lastTryMs = nowMs;
    }
    return;
  }
  if (!running) {
    if (lastTryMs && nowMs - lastTryMs < 30000) return;
    lastTryMs = nowMs;
    startJoin(nowMs);
    return;
  }
  if (WiFi.status() != WL_CONNECTED) { stopServer(); lastTryMs = nowMs; return; }
  WiFiClient c = server.available();
  if (c) { serve(c); c.stop(); }
}

bool statusSerialCommand(const char *line) {
  if (!strcmp(line, "STATUSON")) { statusServerSetEnabled(true); return true; }
  if (!strcmp(line, "STATUSOFF")) { statusServerSetEnabled(false); stopServer(); return true; }
  if (!strcmp(line, "STATUS?")) {
    Serial.printf("status.json enabled=%d running=%d ip=%s\n",
                  statusServerEnabled(), running,
                  running ? WiFi.localIP().toString().c_str() : "-");
    return true;
  }
  return false;
}
