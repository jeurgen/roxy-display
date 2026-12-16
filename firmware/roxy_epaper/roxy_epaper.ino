// =====================================================================
//  roxy-display
//  MIT-Lizenz. Code und Dokumentation wurden zum größten Teil mit Claude (Anthropic) erstellt.
//  Nicht verbunden mit dem Hersteller der Roxy Espresso.
//
//  Roxy Espresso → 7,5"-ePaper (800×480, schwarz/weiß)
//  Hardware: Seeed XIAO ePaper Display Board EE04 (XIAO ESP32-S3 Plus)
//            Jumper auf "24 Pin"
//  Arduino IDE: Board "XIAO_ESP32S3_PLUS", PSRAM "OPI PSRAM",
//               Partition Scheme "16M Flash (3MB APP/9.9MB FATFS)"
//  Bibliotheken: Seeed_GFX2 (ZIP von GitHub), NimBLE-Arduino ≥ 2.0
//  WLAN-Zugangsdaten: wifi_config.example.h nach wifi_config.h kopieren und ausfüllen
//
//  Nur lesend: verbindet sich mit "ROXY", abonniert SHOT/TEMP, schreibt nichts.
//
//  Webseite: http://roxy-display.local  – Motive hochladen/löschen/wählen,
//           Tasten-Funktionen, Firmware-Update. Aktionen auch direkt per URL:
//           /api/next  /api/lastshot  /api/show?id=N  /api/refresh  /api/pause
//
//  Anzeige: Kaffeetasse, solange kein Kaffee gemacht wird. Kaffeedaten erscheinen,
//           sobald die Maschine eingeschaltet wird oder ein Bezug startet, und bleiben
//           nach dem Bezug noch 5 min stehen. Maschine aus = Kaffeetasse.
//
//  Tasten:  KEY0 (GPIO2) = Bluetooth 5 min für die Roxy-App freigeben (nochmal = sofort zurück)
//           KEY1 (GPIO3) = durchschalten: alle Motive -> letzter Bezug -> erstes Motiv ...
//                          (das zuletzt gewählte Motiv bleibt das Standby-Motiv)
//           KEY2 (GPIO5) = Bildschirm komplett neu zeichnen (gegen Schlieren)
// =====================================================================

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <Preferences.h>
#include <Seeed_GFX.h>
#include "board/boards/XIAO_ePaper_Boards.h"
#include "panel/configs/Seeed_Panel_Configs.h"
#include "driver/epaper/Driver_UC8179.h"
#include "panel/Panel_EPaper.h"
#include <font/GFXFF/FreeSans9pt7b.h>
#include <font/GFXFF/FreeSans12pt7b.h>
#include <font/GFXFF/FreeSans18pt7b.h>
#include <font/GFXFF/FreeSansBold18pt7b.h>
#include <font/GFXFF/FreeSansBold24pt7b.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include "roxy_protocol.h"
#include "roxy_image.h"
#include "motifs.h"
#if __has_include("wifi_config.h")
#include "wifi_config.h"
#else
#error "wifi_config.h fehlt: wifi_config.example.h kopieren, in wifi_config.h umbenennen und WLAN-Daten eintragen."
#endif
#include "web_ui.h"

#define FW_VERSION "2.0"

// ---------------- Einstellungen ----------------
static const float    READY_DELTA = 1.5f;                // °C unter Ziel gilt als "bereit"
static const uint32_t PAUSE_MS = 5UL * 60UL * 1000UL;     // Bluetooth-Pause für die App
static const int      PARTIALS_BEFORE_FULL = 40;          // danach einmal komplett neu zeichnen
static const uint32_t FULL_REFRESH_MS = 60UL * 60UL * 1000UL;  // spätestens stündlich komplett
static const uint32_t SHOW_AFTER_SHOT_MS = 5UL * 60UL * 1000UL; // Kaffeedaten nach dem Bezug
static const int KEY_PAUSE = 2;    // KEY0 = GPIO2
static const int KEY_TOGGLE = 3;   // KEY1 = GPIO3
static const int KEY_REFRESH = 5;  // KEY2 = GPIO5

static const NimBLEUUID SVC_UUID ("3f9a5dd1-37be-4822-a1f0-0f4e5d71176d");
static const NimBLEUUID SHOT_UUID("a85d53b6-73ff-464c-bd19-7e3882fc87bd");
static const NimBLEUUID TEMP_UUID("e0da30a1-7e0d-4a1e-8a08-cd4bb5dc8d83");

// Display wie im funktionierenden HelloWorld-Beispiel initialisieren (siehe setup()).
Seeed_GFX display;
// Dieses Panel zeigt Schwarz und Weiß vertauscht an (bei kompletter und partieller
// Aktualisierung, der invertDisplay()-Schalter der Bibliothek wirkt nicht).
// Deshalb tauscht das Programm die Farben beim Zeichnen selbst. Falls Seeed das in
// einer späteren Bibliotheksversion behebt und alles verkehrt herum ist: auf false setzen.
static const bool SWAP_BLACK_WHITE = true;

static const uint16_t BLACK = SWAP_BLACK_WHITE ? TFT_WHITE : TFT_BLACK;
static const uint16_t WHITE = SWAP_BLACK_WHITE ? TFT_BLACK : TFT_WHITE;
static const int W = 800, H = 480;

// ---------------- Zustand ----------------
static roxy::Data roxyData;      // wird vom Bluetooth-Task beschrieben
static roxy::Data snap;          // Kopie zum Zeichnen (global, weil ~3 KB)
static SemaphoreHandle_t dataMutex;
static volatile bool connected = false;
static Preferences prefs;

static NimBLEClient* client = nullptr;
static const NimBLEAdvertisedDevice* found = nullptr;
static volatile bool doConnect = false;
static uint32_t pauseUntil = 0;

enum Screen { SCR_NONE, SCR_CUP, SCR_OFF, SCR_APP, SCR_HEATING, SCR_READY, SCR_BREWING };

static bool showData = false;    // false = Kaffeetasse

static int standbyMotif = 1;     // gewähltes Standby-Motiv (siehe motifs.h, wird gespeichert)
static uint8_t* frameBuf = nullptr;  // 800×480 Bit für Motive (48 KB, im PSRAM)
static bool requestFull = false;     // komplett neu zeichnen (Taste oder Webseite)
static volatile bool otaRunning = false;
static uint32_t hideDataAt = 0;  // 0 = kein Timer

// ---------------- Bluetooth ----------------
static void onNotify(NimBLERemoteCharacteristic*, uint8_t* raw, size_t len, bool) {
  char buf[200];
  if (len >= sizeof(buf)) len = sizeof(buf) - 1;
  memcpy(buf, raw, len);
  buf[len] = 0;
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  if (!roxy::parseShot(roxyData, buf)) roxy::parseTemp(roxyData, buf);
  xSemaphoreGive(dataMutex);
}

class ScanCB : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* dev) override {
    if ((dev->haveName() && dev->getName() == "ROXY") || dev->isAdvertisingService(SVC_UUID)) {
      Serial.printf("Roxy gefunden: %s\n", dev->getAddress().toString().c_str());
      found = dev;
      doConnect = true;
      NimBLEDevice::getScan()->stop();
    }
  }
} scanCB;

class ClientCB : public NimBLEClientCallbacks {
  void onDisconnect(NimBLEClient*, int reason) override {
    Serial.printf("Verbindung getrennt (%d)\n", reason);
    connected = false;
    xSemaphoreTake(dataMutex, portMAX_DELAY);
    roxyData.brewing = false;
    roxyData.haveTemp = false;
    xSemaphoreGive(dataMutex);
  }
} clientCB;

static bool connectToRoxy() {
  if (!client) {
    client = NimBLEDevice::createClient();
    client->setClientCallbacks(&clientCB, false);
    client->setConnectTimeout(5000);
  }
  if (!client->connect(found)) return false;
  NimBLERemoteService* svc = client->getService(SVC_UUID);
  if (!svc) { client->disconnect(); return false; }
  for (const NimBLEUUID& u : {SHOT_UUID, TEMP_UUID}) {
    NimBLERemoteCharacteristic* ch = svc->getCharacteristic(u);
    if (!ch || !ch->canNotify() || !ch->subscribe(true, onNotify)) {
      Serial.printf("Abo fehlgeschlagen: %s\n", u.toString().c_str());
      client->disconnect();
      return false;
    }
  }
  Serial.println("Verbunden, Daten aktiv");
  connected = true;
  return true;
}

// ---------------- Letzten Bezug speichern ----------------
static void saveShot(const roxy::Data& d) {
  prefs.putBytes("shot", &d, sizeof(d));
  Serial.println("Bezug gespeichert");
}

static void loadShot() {
  if (prefs.getBytesLength("shot") != sizeof(roxy::Data)) return;
  prefs.getBytes("shot", &roxyData, sizeof(roxyData));
  roxyData.brewing = false;
  roxyData.haveTemp = false;
}

// ---------------- Zeichnen ----------------
static void degreeC(int x, int y) {  // "°C" (die Fonts kennen kein °)
  display.drawCircle(x + 4, y + 4, 4, BLACK);
  display.drawCircle(x + 4, y + 4, 3, BLACK);
  display.setTextDatum(TL_DATUM);
  display.drawString("C", x + 11, y);
}

static void header(Screen s, const roxy::Data& d) {
  display.fillRect(0, 54, W, 3, BLACK);  // Trennlinie unter der Kopfzeile
  display.setTextColor(BLACK);
  display.setFreeFont(&FreeSansBold18pt7b);
  display.setTextDatum(ML_DATUM);
  display.drawString("Roxy", 20, 28);

  char b[40];
  switch (s) {
    case SCR_OFF:     snprintf(b, sizeof(b), "aus  -  letzter Bezug"); break;
    case SCR_APP:     snprintf(b, sizeof(b), "Pause fuer die App"); break;
    case SCR_HEATING: snprintf(b, sizeof(b), "heizt  %.0f / %.0f", d.tempHeater, d.tempTarget); break;
    case SCR_READY:   snprintf(b, sizeof(b), "bereit  %.0f", d.tempHeater); break;
    case SCR_BREWING: snprintf(b, sizeof(b), "Bezug"); break;
    default:          b[0] = 0;
  }
  display.setFreeFont(&FreeSans12pt7b);
  display.setTextDatum(MR_DATUM);
  bool withDeg = (s == SCR_HEATING || s == SCR_READY);
  int right = W - 20 - (withDeg ? 24 : 0);
  display.drawString(b, right, 28);
  if (withDeg) {  // °C
    display.drawCircle(right + 8, 20, 4, BLACK);
    display.drawCircle(right + 8, 20, 3, BLACK);
    display.setTextDatum(ML_DATUM);
    display.drawString("C", right + 14, 28);
  }
  display.setTextColor(BLACK);
}

static void tile(int col, const char* label, const char* value, const char* unit, bool degree) {
  int cx = col * 200 + 100;
  display.setFreeFont(&FreeSans12pt7b);
  display.setTextSize(1);
  display.setTextDatum(TC_DATUM);
  display.drawString(label, cx, 70);

  display.setFreeFont(&FreeSansBold24pt7b);
  display.setTextSize(2);
  display.drawString(value, cx, 100);
  display.setTextSize(1);

  display.setFreeFont(&FreeSans12pt7b);
  if (degree) degreeC(cx - 10, 178);
  else display.drawString(unit, cx, 178);
}

static void drawChart(const roxy::Data& d) {
  const int X0 = 60, X1 = 740, Y0 = 255, Y1 = 445;  // Plotfläche
  float tMax = 30;
  if (d.n > 0 && d.s[d.n - 1].t > 28) tMax = ((int)(d.s[d.n - 1].t / 5) + 1) * 5.0f;
  float wMax = d.weightTarget > 0 ? d.weightTarget * 1.25f : 40;
  if (d.weight > wMax) wMax = d.weight * 1.1f;

  auto X  = [&](float t) { return X0 + (int)(t / tMax * (X1 - X0)); };
  auto Y  = [&](float v) { float c = v < 0 ? 0 : (v > 10 ? 10 : v); return Y1 - (int)(c / 10.0f * (Y1 - Y0)); };
  auto YW = [&](float g) { return Y1 - (int)(g / wMax * (Y1 - Y0)); };

  // Raster und Achsen
  display.setFreeFont(&FreeSans9pt7b);
  display.setTextDatum(MR_DATUM);
  for (int v = 0; v <= 10; v += 2) {
    int y = Y(v);
    for (int x = X0; x <= X1; x += 4) display.drawPixel(x, y, BLACK);
    char b[4]; snprintf(b, sizeof(b), "%d", v);
    display.drawString(b, X0 - 8, y);
  }
  display.setTextDatum(ML_DATUM);
  for (int i = 0; i <= 4; i++) {  // rechte Achse: Gewicht
    float g = wMax * i / 4;
    char b[8]; snprintf(b, sizeof(b), "%.0fg", g);
    display.drawString(b, X1 + 8, YW(g));
  }
  display.setTextDatum(TC_DATUM);
  for (int t = 0; t <= (int)tMax; t += 5) {
    char b[6]; snprintf(b, sizeof(b), "%ds", t);
    display.drawString(b, X(t), Y1 + 8);
  }
  display.drawFastHLine(X0, Y1, X1 - X0, BLACK);
  display.drawFastVLine(X0, Y0, Y1 - Y0, BLACK);

  // Zielgewicht als gestrichelte Linie
  if (d.weightTarget > 0) {
    int y = YW(d.weightTarget);
    for (int x = X0; x < X1; x += 12) display.drawFastHLine(x, y, 6, BLACK);
  }

  // Kurven: Gewicht gestrichelt, Fluss dünn, Druck dick
  for (int i = 1; i < d.n; i++) {
    const roxy::Sample &a = d.s[i - 1], &b = d.s[i];
    if (i % 2) display.drawLine(X(a.t), YW(a.w), X(b.t), YW(b.w), BLACK);
    display.drawWideLine(X(a.t), Y(a.f), X(b.t), Y(b.f), 2, BLACK, WHITE);
    display.drawWideLine(X(a.t), Y(a.p), X(b.t), Y(b.p), 5, BLACK, WHITE);
  }

  // Legende
  display.setTextDatum(ML_DATUM);
  int lx = X0 + 20, ly = 246;
  display.drawWideLine(lx, ly, lx + 30, ly, 5, BLACK, WHITE);  display.drawString("Druck (bar)", lx + 38, ly);
  lx += 170;
  display.drawWideLine(lx, ly, lx + 30, ly, 2, BLACK, WHITE);  display.drawString("Fluss (ml/s)", lx + 38, ly);
  lx += 170;
  for (int x = lx; x < lx + 30; x += 8) display.drawFastHLine(x, ly, 4, BLACK);
  display.drawString("Gewicht", lx + 38, ly);
}

static void setStandby(int id) {
  standbyMotif = id;
  prefs.putInt("motif", id);
}

static void drawMotif() {
  const char* e = motifs::compose(standbyMotif, frameBuf);
  if (e) {  // kaputtes oder gelöschtes Motiv: auf Tasse 1 zurückfallen
    Serial.printf("Motiv %d: %s\n", standbyMotif, e);
    setStandby(1);
    motifs::compose(1, frameBuf);
  }
  display.drawBitmap(0, 0, frameBuf, W, H, BLACK);
}

static void render(Screen s, const roxy::Data& d) {
  display.fillScreen(WHITE);
  display.setTextColor(BLACK);
  if (s == SCR_CUP) { drawMotif(); return; }
  header(s, d);

  bool live = (s == SCR_BREWING);
  if (!live && !d.haveShot) {
    display.setFreeFont(&FreeSans18pt7b);
    display.setTextDatum(MC_DATUM);
    display.drawString("Noch kein Bezug", W / 2, 260);
    display.setFreeFont(nullptr);
    return;
  }

  char v[4][12], u[2][24];
  snprintf(v[0], 12, "%.1f", d.shotS);
  snprintf(v[1], 12, "%.1f", d.weight);
  snprintf(v[2], 12, "%.1f", live ? d.pressure : d.maxPressure);
  snprintf(v[3], 12, "%.0f", d.shotTemp);
  snprintf(u[0], 24, "von %.1f g", d.weightTarget);
  snprintf(u[1], 24, live ? "bar" : "bar (max)");

  tile(0, "Zeit", v[0], "s", false);
  tile(1, "Gewicht", v[1], u[0], false);
  tile(2, "Druck", v[2], u[1], false);
  tile(3, "Temperatur", v[3], "", true);
  for (int x = 200; x < W; x += 200) display.drawFastVLine(x, 70, 130, BLACK);

  // Fortschritt zum Zielgewicht
  display.drawRect(20, 212, W - 40, 14, BLACK);
  if (d.weightTarget > 0) {
    int w = (int)((W - 44) * d.weight / d.weightTarget);
    if (w > W - 44) w = W - 44;
    if (w > 0) display.fillRect(22, 214, w, 10, BLACK);
  }

  drawChart(d);
  display.setFreeFont(nullptr);
}

// ---------------- Steuerung ----------------
static Screen currentScreen(const roxy::Data& d) {
  if (pauseUntil) return SCR_APP;
  if (!showData) return SCR_CUP;
  if (!connected) return SCR_OFF;
  if (d.brewing) return SCR_BREWING;
  if (d.haveTemp && d.tempHeater < d.tempTarget - READY_DELTA) return SCR_HEATING;
  return SCR_READY;
}

// Ereignisse der Maschine -> Kaffeetasse oder Kaffeedaten
static void updateView(const roxy::Data& d, uint32_t now) {
  static bool lastConnected = false, lastBrewing = false;
  bool conn = connected;

  if (conn && !lastConnected) { showData = true; hideDataAt = 0; }         // Maschine an
  if (!conn && lastConnected && !pauseUntil) { showData = false; hideDataAt = 0; }  // Maschine aus
  if (d.brewing && !lastBrewing) { showData = true; hideDataAt = 0; }      // Bezug startet
  if (!d.brewing && lastBrewing) {                                         // Bezug fertig
    hideDataAt = now + SHOW_AFTER_SHOT_MS;
    if (!hideDataAt) hideDataAt = 1;
    if (d.haveShot) saveShot(d);
  }
  if (hideDataAt && (int32_t)(now - hideDataAt) >= 0) { showData = false; hideDataAt = 0; }

  lastConnected = conn;
  lastBrewing = d.brewing;
}

// ---------------- Aktionen (Tasten und Webseite) ----------------
static void bleRelease() {
  NimBLEDevice::getScan()->stop();
  if (client && client->isConnected()) client->disconnect();
}

static void actionPause() {
  if (pauseUntil) {
    pauseUntil = 0;
  } else {
    pauseUntil = millis() + PAUSE_MS;
    if (!pauseUntil) pauseUntil = 1;
    showData = true;
    bleRelease();
  }
}

static void actionNext() {  // Motive durchschalten, nach dem letzten: letzter Bezug
  if (!showData) {
    int n = motifs::next(standbyMotif);
    if (n > 0) setStandby(n);
    else showData = true;
  } else {
    showData = false;
    setStandby(1);
  }
  hideDataAt = 0;
}

static void actionShowMotif(int id) {
  setStandby(id);
  showData = false;
  hideDataAt = 0;
  requestFull = true;
}

static void actionLastShot() {
  showData = true;
  hideDataAt = 0;
}

static void handleButtons() {
  static bool lastP = true, lastT = true, lastR = true;
  static uint32_t lastPress = 0;
  bool p = digitalRead(KEY_PAUSE), t = digitalRead(KEY_TOGGLE), r = digitalRead(KEY_REFRESH);
  if (millis() - lastPress > 300) {
    if (lastP && !p) { lastPress = millis(); actionPause(); }       // KEY0
    if (lastT && !t) { lastPress = millis(); actionNext(); }        // KEY1
    if (lastR && !r) { lastPress = millis(); requestFull = true; }  // KEY2
  }
  lastP = p;
  lastT = t;
  lastR = r;
}

// ---------------- WLAN und Webserver ----------------
// Hinweis: WLAN und Bluetooth teilen sich die Funkeinheit. Dafür muss der
// WLAN-Stromsparmodus aktiv bleiben (Standard) – nie WiFi.setSleep(false) aufrufen.
static WebServer server(80);
static motifs::Upload upload;
static const char* otaErr = nullptr;
static bool wifiEnabled = false;

static void sendJson(int code, const String& body) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", body);
}
static void sendError(int code, const char* msg) {
  String m(msg);
  m.replace("\"", "'");
  sendJson(code, String("{\"ok\":false,\"error\":\"") + m + "\"}");
}
static void sendOk() { sendJson(200, "{\"ok\":true}"); }

// Liest ?id=N (oder ?motif=N) und prüft, ob es das Motiv gibt.
static bool argMotif(int& id) {
  String a = server.hasArg("id") ? server.arg("id") : server.arg("motif");
  if (a.length() == 0 || a.length() > 4) return false;
  for (size_t i = 0; i < a.length(); i++) if (!isDigit(a[i])) return false;
  id = a.toInt();
  return motifs::exists(id);
}

static void handleStatus() {
  xSemaphoreTake(dataMutex, portMAX_DELAY);
  bool brewing = roxyData.brewing, haveTemp = roxyData.haveTemp, haveShot = roxyData.haveShot;
  float temp = roxyData.tempHeater;
  xSemaphoreGive(dataMutex);

  String j;
  j.reserve(2000);
  j += "{\"ok\":true,\"version\":\"" FW_VERSION "\"";
  j += ",\"roxy\":";     j += connected ? "true" : "false";
  j += ",\"brewing\":";  j += brewing ? "true" : "false";
  j += ",\"temp\":";     j += haveTemp ? String(temp, 1) : String("null");
  j += ",\"haveShot\":"; j += haveShot ? "true" : "false";
  j += ",\"view\":\"";   j += showData ? "shot" : "motif"; j += "\"";
  j += ",\"motif\":";    j += standbyMotif;
  j += ",\"pause\":";    j += pauseUntil ? (int)((pauseUntil - millis()) / 1000) : 0;
  j += ",\"free\":";     j += (uint32_t)motifs::freeBytes();
  j += ",\"files\":";    j += motifs::countFiles();
  j += ",\"maxFiles\":"; j += motifs::MAX_FILES;
  j += ",\"storage\":";  j += motifs::fsOk ? "true" : "false";
  j += ",\"rssi\":";     j += (int)WiFi.RSSI();
  j += ",\"motifs\":[";
  int ids[motifs::MAX_TOTAL];
  int n = motifs::list(ids, motifs::MAX_TOTAL);
  for (int i = 0; i < n; i++) {
    if (i) j += ",";
    j += "{\"id\":"; j += ids[i];
    j += ",\"builtin\":"; j += motifs::isBuiltin(ids[i]) ? "true" : "false";
    j += ",\"name\":\"";
    if (motifs::isBuiltin(ids[i])) j += motifs::BUILTIN[ids[i] - 1].name;
    else { j += "Bild "; j += ids[i] - motifs::FILE_BASE; }
    j += "\"}";
  }
  j += "]}";
  sendJson(200, j);
}

static void handleMotifData() {  // Motiv als Roxy-Bilddatei (für die Vorschaubilder)
  int id;
  if (!argMotif(id)) { sendError(404, "Motiv nicht gefunden."); return; }
  const char* e = motifs::compose(id, frameBuf);
  if (e) { sendError(500, e); return; }
  uint8_t hdr[rimg::HDR_LEN];
  rimg::writeHeader(hdr, rimg::crc32(0, frameBuf, rimg::DATA_LEN));
  server.sendHeader("Cache-Control", "no-store");
  server.setContentLength(rimg::FILE_LEN);
  server.send(200, "application/octet-stream", "");
  server.sendContent((const char*)hdr, rimg::HDR_LEN);
  server.sendContent((const char*)frameBuf, rimg::DATA_LEN);
}

static void handleUploadData() {
  HTTPUpload& up = server.upload();
  switch (up.status) {
    case UPLOAD_FILE_START:   motifs::uploadStart(upload, server.clientContentLength()); break;
    case UPLOAD_FILE_WRITE:   motifs::uploadChunk(upload, up.buf, up.currentSize); break;
    case UPLOAD_FILE_END:     motifs::uploadEnd(upload); break;
    case UPLOAD_FILE_ABORTED: motifs::uploadAbort(upload); break;
    default: break;
  }
}

static void handleUploadDone() {
  if (!upload.started) sendError(400, "Keine Datei empfangen.");
  else if (upload.err) sendError(400, upload.err);
  else {
    Serial.printf("Motiv %d gespeichert\n", upload.id);
    if (server.arg("show") == "1") actionShowMotif(upload.id);
    sendJson(200, String("{\"ok\":true,\"id\":") + upload.id + "}");
  }
  upload.started = false;
}

static void handleDelete() {
  int id;
  if (!argMotif(id)) { sendError(404, "Motiv nicht gefunden."); return; }
  if (motifs::isBuiltin(id)) { sendError(400, "Eingebaute Motive koennen nicht geloescht werden."); return; }
  if (!motifs::remove(id)) { sendError(500, "Loeschen fehlgeschlagen."); return; }
  if (standbyMotif == id) setStandby(1);
  sendOk();
}

static void handleUpdateData() {  // Firmware-Update über die Webseite
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    otaErr = nullptr;
    otaRunning = true;
    bleRelease();
    Serial.printf("Firmware-Update: %s\n", up.filename.c_str());
    if (!up.filename.endsWith(".bin")) otaErr = "Bitte die .bin-Datei aus dem Arduino-Export waehlen.";
    else if (!Update.begin(UPDATE_SIZE_UNKNOWN)) otaErr = Update.errorString();
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (!otaErr && Update.write(up.buf, up.currentSize) != up.currentSize) otaErr = Update.errorString();
  } else if (up.status == UPLOAD_FILE_END) {
    if (!otaErr && !Update.end(true)) otaErr = Update.errorString();  // prüft das Image
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    otaErr = "Update abgebrochen.";
  }
}

static void handleUpdateDone() {
  if (otaErr || Update.hasError()) {
    if (Update.isRunning()) Update.abort();
    otaRunning = false;
    sendError(400, otaErr ? otaErr : Update.errorString());
    return;
  }
  sendJson(200, "{\"ok\":true,\"restart\":true}");
  delay(500);
  ESP.restart();
}

static void setupWeb() {
  server.on("/", HTTP_GET, [] { server.send(200, "text/html; charset=utf-8", INDEX_HTML); });
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/motif", HTTP_GET, handleMotifData);
  server.on("/api/image", HTTP_POST, handleUploadDone, handleUploadData);
  server.on("/api/delete", HTTP_ANY, handleDelete);
  server.on("/api/show", HTTP_ANY, [] {
    int id;
    if (!argMotif(id)) { sendError(404, "Motiv nicht gefunden."); return; }
    actionShowMotif(id);
    sendOk();
  });
  server.on("/api/next", HTTP_ANY, [] { actionNext(); sendOk(); });
  server.on("/api/lastshot", HTTP_ANY, [] { actionLastShot(); sendOk(); });
  server.on("/api/refresh", HTTP_ANY, [] { requestFull = true; sendOk(); });
  server.on("/api/pause", HTTP_ANY, [] { actionPause(); sendOk(); });
  server.on("/api/update", HTTP_POST, handleUpdateDone, handleUpdateData);
  server.on("/favicon.ico", HTTP_GET, [] { server.send(204); });
  server.onNotFound([] { sendError(404, "Unbekannte Adresse."); });

  ArduinoOTA.setHostname(HOSTNAME);  // startet auch mDNS (roxy-display.local)
  ArduinoOTA.onStart([] { otaRunning = true; bleRelease(); Serial.println("OTA-Update startet"); });
  ArduinoOTA.onError([](ota_error_t e) { otaRunning = false; Serial.printf("OTA-Fehler %u\n", e); });
}

static void setupWifi() {
  wifiEnabled = strlen(WIFI_SSID) > 0;
  if (!wifiEnabled) { Serial.println("WLAN aus (WIFI_SSID leer)"); return; }
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  setupWeb();
}

static void netLoop() {
  if (!wifiEnabled) return;
  static bool wasUp = false, started = false;
  bool up = WiFi.status() == WL_CONNECTED;
  if (up && !wasUp) {
    Serial.printf("WLAN verbunden: http://%s.local  (IP %s)\n", HOSTNAME, WiFi.localIP().toString().c_str());
    if (!started) {
      server.begin();
      ArduinoOTA.begin();
      MDNS.addService("http", "tcp", 80);
      started = true;
    }
  }
  wasUp = up;
  if (started) {
    server.handleClient();
    ArduinoOTA.handle();
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);
  pinMode(KEY_PAUSE, INPUT_PULLUP);
  pinMode(KEY_TOGGLE, INPUT_PULLUP);
  pinMode(KEY_REFRESH, INPUT_PULLUP);
  dataMutex = xSemaphoreCreateMutex();
  prefs.begin("roxy", false);
  loadShot();
  motifs::begin();
  frameBuf = (uint8_t*)ps_malloc(rimg::DATA_LEN);
  if (!frameBuf) frameBuf = (uint8_t*)malloc(rimg::DATA_LEN);
  standbyMotif = prefs.getInt("motif", 1);
  if (!motifs::exists(standbyMotif)) standbyMotif = 1;

  if (!display.begin<Board_XIAO_ePaper_EE04, Config_Seeed_ePaper_7inch5_BW_UC8179>()) {
    Serial.printf("Display-Fehler: %s\n", display.lastResult().message);
  }

  NimBLEDevice::init("RoxyDisplay");
  NimBLEDevice::setMTU(247);
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(&scanCB, false);
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(100);

  setupWifi();
}

void loop() {
  static Screen lastScreen = SCR_NONE;
  static uint32_t lastSeq = 0, lastRefresh = 0, lastFull = 0;
  static int partials = 0, lastTemp = -100, lastMotif = -1;

  netLoop();
  if (otaRunning) { delay(2); return; }  // während eines Updates nur noch das Update bedienen

  handleButtons();
  bool forceFull = requestFull;
  requestFull = false;
  if (pauseUntil && (int32_t)(millis() - pauseUntil) >= 0) pauseUntil = 0;

  // Bluetooth: suchen und verbinden
  if (!pauseUntil && !connected) {
    if (doConnect) {
      doConnect = false;
      if (!connectToRoxy()) delay(1000);
    } else if (!NimBLEDevice::getScan()->isScanning()) {
      NimBLEDevice::getScan()->start(0, false, true);
    }
  }

  xSemaphoreTake(dataMutex, portMAX_DELAY);
  snap = roxyData;
  xSemaphoreGive(dataMutex);

  uint32_t now = millis();
  updateView(snap, now);
  Screen s = currentScreen(snap);
  bool draw = false, full = false;

  if (s != lastScreen || (s == SCR_CUP && standbyMotif != lastMotif)) {
    draw = true;
    // Bezugsstart: schnell (partiell). Alles andere: sauber (komplett).
    full = (s != SCR_BREWING);
  } else if (s == SCR_BREWING && snap.seq != lastSeq) {
    draw = true;  // so schnell, wie das Display kann (Refresh blockiert ~1 s)
  } else if (s == SCR_READY || s == SCR_HEATING) {
    int t = (int)(snap.tempHeater + 0.5f);
    if (t != lastTemp && now - lastRefresh > 10000) draw = true;
  } else if (s != SCR_BREWING && s != SCR_CUP && snap.seq != lastSeq && now - lastRefresh > 2000) {
    draw = true;  // Gewicht hat nach dem Bezug nachgezogen
  }
  if (!draw && s != SCR_BREWING && partials > 0 && now - lastFull > FULL_REFRESH_MS) draw = full = true;
  if (forceFull) draw = full = true;
  if (draw && s != SCR_BREWING && partials >= PARTIALS_BEFORE_FULL) full = true;

  if (draw) {
    render(s, snap);
    GfxResult r = full ? display.refresh() : display.refreshPartial(0, 0, W, H);
    if (!r) Serial.printf("Refresh-Fehler: %s\n", r.message);
    if (full) { partials = 0; lastFull = millis(); } else partials++;
    lastRefresh = millis();
    lastScreen = s;
    lastMotif = standbyMotif;
    lastSeq = snap.seq;
    lastTemp = (int)(snap.tempHeater + 0.5f);
  }
  delay(20);
}
