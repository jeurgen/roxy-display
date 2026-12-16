// roxy_protocol.h – Parser für die BLE-Textnachrichten der Roxy Espresso
// Reines C++ ohne Arduino-Abhängigkeit (lässt sich am PC testen).
//
// SHOT:<15 Felder, ';'-getrennt>  – alle ~400 ms während des Bezugs
//   [0]  Druck-Obergrenze (bar)      [1]  Druck gemessen (bar)
//   [2]  Fluss-Ziel (ml/s)           [3]  Fluss gemessen (ml/s)
//   [4]  Zieltemperatur (°C)         [5]  Heizer-Temperatur (°C)
//   [6]  Auslauf-Fühler? (°C)        [7]  Brühtemperatur (°C, Kurve in der App)
//   [8]  Zielgewicht (g)             [9]  Gewicht (g)
//   [10] Bezugszeit (ms)             [11] = 0,8 × Gewicht (unklar)
//   [12] Pumpe an (1/0)              [13] Ende-Code (3 = fertig)
//   [14] Phase (0 = Präinfusion, 1 = Extraktion)
// TEMP:<Ziel>;<Heizer>;<Auslauf?>;<Brühtemp>;<?>  – alle 1–2 s

#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

namespace roxy {

static const int MAX_SAMPLES = 200;  // 200 × 0,4 s = 80 s

struct Sample {
  float t, p, f, w;  // Zeit (s), Druck (bar), Fluss (ml/s), Gewicht (g)
};

// Bewusst ohne Zeiger, damit der letzte Bezug als Block gespeichert werden kann.
struct Data {
  // Temperatur (laufend)
  bool haveTemp = false;
  float tempTarget = 0, tempHeater = 0, tempBrew = 0;
  // Bezug
  bool brewing = false;
  bool haveShot = false;
  float pressure = 0, flow = 0, weight = 0, weightTarget = 0;
  float shotS = 0, maxPressure = 0, shotTemp = 0;
  uint32_t seq = 0;  // zählt jede verarbeitete Nachricht (Änderungserkennung)
  int n = 0;
  Sample s[MAX_SAMPLES];
};

inline int splitFloats(const char* str, float* out, int maxN) {
  int n = 0;
  const char* p = str;
  while (n < maxN && *p) {
    char* end;
    float v = strtof(p, &end);
    if (end == p) break;
    out[n++] = v;
    p = end;
    if (*p == ';') p++;
    else break;
  }
  return n;
}

inline bool parseShot(Data& d, const char* msg) {
  if (strncmp(msg, "SHOT:", 5) != 0) return false;
  float f[16];
  if (splitFloats(msg + 5, f, 16) < 15) return false;
  bool pump = f[12] > 0.5f;

  if (pump && !d.brewing) {  // neuer Bezug beginnt
    d.brewing = true;
    d.n = 0;
    d.maxPressure = 0;
  }
  if (!pump && !d.brewing) {  // Nachlauf-Pakete: Zeit bleibt stehen
    if (d.haveShot && d.weight != f[9]) { d.weight = f[9]; d.seq++; }
    return true;
  }

  d.tempTarget = f[4];
  d.tempHeater = f[5];
  d.weightTarget = f[8];
  d.weight = f[9];
  d.shotS = f[10] / 1000.0f;

  if (pump) {
    d.pressure = f[1];
    d.flow = f[3];
    d.shotTemp = f[7];
    if (f[1] > d.maxPressure) d.maxPressure = f[1];
    if (d.n < MAX_SAMPLES) d.s[d.n++] = Sample{d.shotS, f[1], f[3], f[9]};
  } else {  // erstes Paket mit Pumpe aus = Bezug fertig (= Live-Zeit der App)
    d.brewing = false;
    d.haveShot = true;
    d.pressure = 0;
    d.flow = 0;
  }
  d.seq++;
  return true;
}

inline bool parseTemp(Data& d, const char* msg) {
  if (strncmp(msg, "TEMP:", 5) != 0) return false;
  float f[8];
  if (splitFloats(msg + 5, f, 8) < 4) return false;
  d.tempTarget = f[0];
  d.tempHeater = f[1];
  d.tempBrew = f[3];
  d.haveTemp = true;
  return true;
}

}  // namespace roxy
