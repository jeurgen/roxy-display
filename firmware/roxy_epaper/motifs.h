// motifs.h – Standby-Motive: zwei eingebaute Tassen plus hochgeladene Bilder im Flash (FFat)
//
// Motiv-Nummern:  1 (, 2)    = eingebaute Motive (nicht löschbar)
//                 101 … 130  = hochgeladene Bilder (Datei /img/<n>.bin)

#pragma once
#include <Arduino.h>
#include <FFat.h>
#include "roxy_image.h"
#include "cup_bitmap.h"
// Optional: weiteres eingebautes Motiv (nicht im Repository, siehe tools/image_to_header.py)
#if __has_include("cup2_bitmap.h")
#include "cup2_bitmap.h"
#define HAVE_CUP2 1
#endif

namespace motifs {

struct Builtin { const char* name; const uint8_t* bmp; int w, h; };
static const Builtin BUILTIN[] = {
  {"Tasse 1", CUP_BITMAP, CUP_W, CUP_H},
#ifdef HAVE_CUP2
  {"Tasse 2", CUP2_BITMAP, CUP2_W, CUP2_H},
#endif
};
static const int NUM_BUILTIN = sizeof(BUILTIN) / sizeof(BUILTIN[0]);
static const int FILE_BASE = 100;
static const int MAX_FILES = 30;
static const int MAX_TOTAL = NUM_BUILTIN + MAX_FILES;
static const char* TMP_PATH = "/img/upload.tmp";

static bool fsOk = false;

inline bool begin() {
  fsOk = FFat.begin(true);  // formatiert beim allerersten Start
  if (!fsOk) { Serial.println("Speicher (FFat) nicht verfuegbar - Partitionsschema pruefen"); return false; }
  if (!FFat.exists("/img")) FFat.mkdir("/img");
  FFat.remove(TMP_PATH);  // Rest eines abgebrochenen Uploads
  return true;
}

inline bool isBuiltin(int id) { return id >= 1 && id <= NUM_BUILTIN; }
inline bool isFileId(int id)  { return id > FILE_BASE && id <= FILE_BASE + MAX_FILES; }
inline String path(int id)    { return String("/img/") + String(id - FILE_BASE) + ".bin"; }

inline bool exists(int id) {
  if (isBuiltin(id)) return true;
  return fsOk && isFileId(id) && FFat.exists(path(id));
}

// Alle vorhandenen Motive in Anzeigereihenfolge. Rückgabe: Anzahl.
inline int list(int* out, int max) {
  int n = 0;
  for (int i = 1; i <= NUM_BUILTIN && n < max; i++) out[n++] = i;
  for (int k = 1; k <= MAX_FILES && n < max; k++)
    if (exists(FILE_BASE + k)) out[n++] = FILE_BASE + k;
  return n;
}

// Nächstes Motiv nach id, oder -1 wenn id das letzte war.
inline int next(int id) {
  int ids[MAX_TOTAL];
  int n = list(ids, MAX_TOTAL);
  for (int i = 0; i < n - 1; i++) if (ids[i] == id) return ids[i + 1];
  return -1;
}

inline size_t freeBytes() { return fsOk ? FFat.totalBytes() - FFat.usedBytes() : 0; }
inline int countFiles() { int ids[MAX_TOTAL]; return list(ids, MAX_TOTAL) - NUM_BUILTIN; }

inline int freeSlot() {
  for (int k = 1; k <= MAX_FILES; k++) if (!exists(FILE_BASE + k)) return FILE_BASE + k;
  return -1;
}

inline bool remove(int id) { return fsOk && isFileId(id) && FFat.remove(path(id)); }

// Füllt buf (48 000 Byte, 1 = schwarz) mit dem ganzen 800×480-Bild des Motivs.
// Gibt nullptr zurück, wenn es geklappt hat, sonst eine Fehlermeldung.
inline const char* compose(int id, uint8_t* buf) {
  if (isBuiltin(id)) {
    const Builtin& b = BUILTIN[id - 1];
    memset(buf, 0, rimg::DATA_LEN);
    int ox = (rimg::W - b.w) / 2, oy = (rimg::H - b.h) / 2, srcRow = (b.w + 7) / 8;
    for (int y = 0; y < b.h; y++)
      for (int x = 0; x < b.w; x++)
        if (b.bmp[y * srcRow + x / 8] & (0x80 >> (x & 7))) {
          int X = ox + x, Y = oy + y;
          buf[Y * (rimg::W / 8) + X / 8] |= 0x80 >> (X & 7);
        }
    return nullptr;
  }
  if (!exists(id)) return "Motiv nicht gefunden.";
  File f = FFat.open(path(id), "r");
  if (!f) return "Datei laesst sich nicht oeffnen.";
  uint8_t hdr[rimg::HDR_LEN];
  size_t size = f.size();
  bool ok = size == rimg::FILE_LEN && f.read(hdr, rimg::HDR_LEN) == rimg::HDR_LEN &&
            f.read(buf, rimg::DATA_LEN) == rimg::DATA_LEN;
  f.close();
  if (!ok) return "Datei hat die falsche Laenge.";
  uint32_t crc;
  const char* e = rimg::checkHeader(hdr, &crc);
  if (e) return e;
  if (rimg::crc32(0, buf, rimg::DATA_LEN) != crc) return "Datei ist beschaedigt (Pruefsumme).";
  return nullptr;
}

// ---- Upload: Datei kommt stückweise an, wird geprüft und erst am Ende übernommen ----
struct Upload {
  File f;
  rimg::Receiver r;
  bool started = false;
  int id = -1;
  const char* err = nullptr;
};

inline void uploadStart(Upload& u, size_t announcedLen) {
  u.r.reset();
  u.started = true;
  u.id = -1;
  u.err = nullptr;
  if (!fsOk) u.err = "Speicher nicht verfuegbar.";
  else if (announcedLen > rimg::FILE_LEN + 4096) u.err = "Datei ist zu gross.";
  else if (freeSlot() < 0) u.err = "Es sind schon 30 eigene Motive gespeichert. Bitte zuerst eines loeschen.";
  else if (freeBytes() < rimg::FILE_LEN + 8192) u.err = "Speicher ist voll.";
  else {
    u.f = FFat.open(TMP_PATH, "w");
    if (!u.f) u.err = "Zwischendatei laesst sich nicht anlegen.";
  }
}

inline void uploadChunk(Upload& u, const uint8_t* p, size_t n) {
  if (u.err) return;
  if (!u.r.feed(p, n)) { u.err = u.r.err; return; }
  if (u.f.write(p, n) != n) u.err = "Schreibfehler im Speicher.";
}

inline void uploadEnd(Upload& u) {
  if (u.f) u.f.close();
  if (!u.err) u.err = u.r.finish();
  if (!u.err) {
    int id = freeSlot();
    if (id < 0) u.err = "Kein freier Platz mehr.";
    else if (!FFat.rename(TMP_PATH, path(id))) u.err = "Speichern fehlgeschlagen.";
    else u.id = id;
  }
  if (u.err) FFat.remove(TMP_PATH);
}

inline void uploadAbort(Upload& u) {
  if (u.f) u.f.close();
  FFat.remove(TMP_PATH);
  u.err = "Upload abgebrochen.";
}

}  // namespace motifs
