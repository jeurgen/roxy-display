// roxy_image.h – Dateiformat und Prüfung der hochgeladenen Standby-Bilder
// Reines C++ ohne Arduino-Abhängigkeit (lässt sich am PC testen).
//
// Aufbau einer Bilddatei (immer genau 48 016 Byte):
//   Byte  0– 7  Kennung "RXIMG1\0\0"
//   Byte  8– 9  Breite  (800, little endian)
//   Byte 10–11  Höhe    (480, little endian)
//   Byte 12–15  CRC-32 der Bilddaten (wie zlib/PNG, little endian)
//   Byte 16–    Bilddaten: 480 Zeilen à 100 Byte, 1 Bit pro Pixel,
//               höchstwertiges Bit = linkes Pixel, 1 = schwarz
// Die Webseite erzeugt dieses Format im Browser; das Display entschlüsselt
// nie selbst PNG/JPG und nimmt nichts anderes an.

#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace rimg {

static const uint16_t W = 800, H = 480;
static const size_t DATA_LEN = (size_t)W * H / 8;  // 48 000
static const size_t HDR_LEN = 16;
static const size_t FILE_LEN = HDR_LEN + DATA_LEN; // 48 016
static const uint8_t MAGIC[8] = {'R', 'X', 'I', 'M', 'G', '1', 0, 0};

inline uint32_t crc32(uint32_t crc, const uint8_t* p, size_t n) {
  crc = ~crc;
  while (n--) {
    crc ^= *p++;
    for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

inline void writeHeader(uint8_t* h, uint32_t crc) {
  memcpy(h, MAGIC, 8);
  h[8] = W & 0xFF;  h[9] = W >> 8;
  h[10] = H & 0xFF; h[11] = H >> 8;
  h[12] = crc & 0xFF; h[13] = (crc >> 8) & 0xFF; h[14] = (crc >> 16) & 0xFF; h[15] = crc >> 24;
}

// Prüft den Kopf. Gibt nullptr zurück, wenn er in Ordnung ist, sonst eine Fehlermeldung.
inline const char* checkHeader(const uint8_t* h, uint32_t* crcOut) {
  if (memcmp(h, MAGIC, 8) != 0) return "Falsches Format (kein Roxy-Bild). Bitte ueber die Webseite hochladen.";
  uint16_t w = h[8] | (h[9] << 8), hh = h[10] | (h[11] << 8);
  if (w != W || hh != H) return "Falsche Bildgroesse (800 x 480 erwartet).";
  *crcOut = (uint32_t)h[12] | ((uint32_t)h[13] << 8) | ((uint32_t)h[14] << 16) | ((uint32_t)h[15] << 24);
  return nullptr;
}

// Prüft eine komplette Datei im Speicher.
inline const char* checkFile(const uint8_t* f, size_t len) {
  if (len != FILE_LEN) return "Datei hat die falsche Laenge.";
  uint32_t crc;
  const char* e = checkHeader(f, &crc);
  if (e) return e;
  if (crc32(0, f + HDR_LEN, DATA_LEN) != crc) return "Pruefsumme stimmt nicht (Datei beschaedigt).";
  return nullptr;
}

// Prüft eine Datei, die stückweise ankommt (Upload), ohne sie ganz im Speicher zu halten.
struct Receiver {
  uint8_t hdr[HDR_LEN];
  size_t got = 0;
  uint32_t crc = 0;
  const char* err = nullptr;

  void reset() { got = 0; crc = 0; err = nullptr; }

  // Liefert false, sobald die Datei sicher ungültig ist (dann nicht weiter speichern).
  bool feed(const uint8_t* p, size_t n) {
    if (err) return false;
    if (got + n > FILE_LEN) { err = "Datei ist zu gross."; return false; }
    size_t i = 0;
    while (got < HDR_LEN && i < n) hdr[got++] = p[i++];
    if (got == HDR_LEN && i > 0 && got - i < HDR_LEN) {  // Kopf gerade vollständig
      uint32_t dummy;
      if ((err = checkHeader(hdr, &dummy))) return false;
    }
    if (i < n) { crc = crc32(crc, p + i, n - i); got += n - i; }
    return true;
  }

  // Abschlussprüfung. nullptr = gültig.
  const char* finish() {
    if (err) return err;
    if (got != FILE_LEN) return (err = "Datei ist unvollstaendig oder hat die falsche Laenge.");
    uint32_t expected;
    if ((err = checkHeader(hdr, &expected))) return err;
    if (crc != expected) return (err = "Pruefsumme stimmt nicht (Uebertragung fehlerhaft).");
    return nullptr;
  }
};

}  // namespace rimg
