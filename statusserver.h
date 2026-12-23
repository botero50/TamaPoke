#pragma once
#include <stdint.h>

// Optional read-only status endpoint for a home dashboard.
// OFF by default. When enabled (serial: STATUSON / STATUSOFF, stored in
// NVS namespace "status"), the board joins the already-configured Wi-Fi
// (same credentials as wifisync) and serves GET /status.json on port 80:
//   {"species":"CHARIZARD","level":100,"hunger":40,"happiness":80,"coins":26}
// Nothing is sent anywhere unless something on the LAN asks for it, and
// the server steps aside whenever a Wi-Fi sync or the battle link wants
// the radio.

bool statusServerEnabled();
void statusServerSetEnabled(bool on);
bool statusServerRunning();
// Call from loop() with the same radioBusy flag wifiTick() gets.
void statusServerPoll(uint32_t nowMs, bool radioBusy);
// Serial provisioning: STATUSON, STATUSOFF, STATUS?
bool statusSerialCommand(const char *line);
