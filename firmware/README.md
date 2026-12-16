# Firmware: Roxy auf dem 7,5"-ePaper (XIAO EE04)

## Was angezeigt wird
- **Standby:** ein Motiv, also die eingebaute Tasse oder ein eigenes hochgeladenes Bild.
- **Kaffeedaten:** Sie erscheinen, sobald die Maschine eingeschaltet wird oder ein Bezug startet. Oben steht der Status (heizt / bereit / Bezug), darunter vier Kacheln (Zeit, Gewicht, Druck, Brühtemperatur), der Fortschrittsbalken und das Diagramm. Nach dem Bezug bleiben sie 5 Minuten stehen (`SHOW_AFTER_SHOT_MS`), danach kommt wieder das Motiv. Wird die Maschine ausgeschaltet, erscheint sofort das Motiv.

## Webseite: http://roxy-display.local
Erreichbar vom Mac oder iPhone im selben WLAN.
- **Anzeige steuern:** nächstes Motiv, letzter Bezug, neu zeichnen, Pause für die Roxy-App. Das sind dieselben Funktionen wie die Tasten.
- **Neues Motiv hochladen:** PNG, JPG, GIF, WebP, BMP oder SVG bis 20 MB. Der Browser rechnet das Bild auf 800 × 480 Schwarz-Weiß um und zeigt eine Vorschau. Dabei kannst du wählen: Einpassen oder Füllen, Helligkeitsschwelle, Raster für Fotos, Invertieren.
- **Motive:** Vorschaubilder, „Anzeigen“, „Löschen“ (nur eigene). Bis zu 30 eigene Motive.
- **Adressen für Kurzbefehle:** zum Kopieren in die iOS-App „Kurzbefehle“.
- **Firmware-Update** per Funk.

Adressen, die man direkt aufrufen kann (z. B. aus Kurzbefehle):

| Adresse | Wirkung |
|---|---|
| `/api/next` | nächstes Motiv, nach dem letzten der letzte Bezug |
| `/api/lastshot` | letzten Bezug zeigen |
| `/api/show?id=N` | Motiv N zeigen (Nummer steht auf der Webseite) |
| `/api/refresh` | komplett neu zeichnen |
| `/api/pause` | Bluetooth-Pause für die App an/aus |
| `/api/status` | Zustand als JSON |

### Eingabeprüfung
1. **Browser:** prüft Dateityp, Größe (max. 20 MB, max. 10 000 Pixel Kantenlänge) und Lesbarkeit. Ist das Ergebnis komplett weiß oder komplett schwarz, wird nicht hochgeladen. Hochgeladen wird immer eine Datei in einem festen Format mit exakt 800 × 480 Pixeln.
2. **Display:** nimmt nur dieses Format an und prüft Kennung, Länge, Maße und Prüfsumme, während die Datei ankommt. Gespeichert wird zuerst in eine Zwischendatei. Übernommen wird sie erst, wenn alles stimmt. Außerdem kontrolliert das Display freien Speicher und die Höchstzahl an Motiven.
3. **Anzeigen:** Jedes Motiv wird vor dem Anzeigen noch einmal geprüft. Ist eine Datei beschädigt, zeigt das Display die eingebaute Tasse.

Ein Firmware-Update muss eine `.bin`-Datei sein, die mit der ESP32-Kennung beginnt. Das Display prüft sie, bevor es neu startet. Ist sie fehlerhaft, läuft die alte Version weiter.

## Erstinstallation (einmal per USB-Kabel)
Voraussetzungen:
- Arduino IDE 2
- Boardpaket **esp32 von Espressif, Version 3.x** (mit 4.x kompiliert Seeed_GFX2 derzeit nicht). Boardverwalter-URL: `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
- Bibliothek **Seeed_GFX2** (github.com/Seeed-Studio/Seeed_GFX2, als ZIP einbinden). TFT_eSPI bzw. die alte „Seeed_GFX“ vorher entfernen.
- Bibliothek **NimBLE-Arduino** (h2zero, Version 2.x) aus dem Bibliotheksverwalter
- Jumper auf dem EE04 auf **24 Pin**

Erst das Beispiel *Seeed_GFX2 → … → XIAO ePaper Display Board - EE04 → 7.5-inch ePaper - Monochrome 800x480 → HelloWorld* testen. Achtung: Es gibt daneben ein Beispiel für das „Breakout Board“ mit anderen Pins.

1. Den Ordner `firmware/roxy_epaper` nach Dokumente → Arduino kopieren.
2. **`wifi_config.example.h` kopieren, die Kopie in `wifi_config.h` umbenennen** und dort WLAN-Name und Passwort eintragen. `wifi_config.h` steht in `.gitignore` und wird nicht veröffentlicht. Es geht der normale Name deines WLANs: Das Board verbindet sich automatisch mit dem 2,4-GHz-Teil.
3. Werkzeuge:
   - Board: **XIAO_ESP32S3_PLUS**
   - PSRAM: **OPI PSRAM**
   - Partition Scheme: **16M Flash (3MB APP/9.9MB FATFS)** ← neu
   - Port: **/dev/cu.usbmodem…**
4. Hochladen und den seriellen Monitor öffnen (115200 Baud). Dort steht nach ein paar Sekunden `WLAN verbunden: http://roxy-display.local (IP …)`.
5. Im Browser `http://roxy-display.local` öffnen. Klappt das nicht, die angezeigte IP-Adresse verwenden.

Beim ersten Start wird der Bildspeicher eingerichtet.

## Spätere Updates ohne Kabel
- **Variante A (am einfachsten):** In der Arduino IDE unter Werkzeuge → Port erscheint ein Netzwerk-Port **roxy-display**. Den auswählen und wie gewohnt auf Hochladen klicken. macOS fragt beim ersten Mal eventuell, ob die IDE Netzwerkverbindungen annehmen darf: erlauben.
- **Variante B (über die Webseite):** Sketch → „Kompilierte Binärdatei exportieren“. Danach liegt im Sketch-Ordner unter `build/…/` die Datei **`roxy_epaper.ino.bin`**. Diese Datei auf der Webseite unter „Firmware-Update“ wählen. Nicht die Datei mit „merged“ im Namen nehmen.

Das Partition Scheme muss bei allen späteren Updates gleich bleiben.

## Tasten am Board
- **KEY0 (GPIO2):** Bluetooth 5 Minuten für die Roxy-App freigeben (ein zweiter Druck beendet die Pause sofort).
- **KEY1 (GPIO3):** durchschalten: alle Motive → letzter Bezug → erstes Motiv … Das zuletzt gewählte Motiv bleibt das Standby-Motiv.
- **KEY2 (GPIO5):** komplett neu zeichnen.

## Wenn es hakt
- **roxy-display.local wird nicht gefunden:** IP-Adresse aus dem seriellen Monitor oder aus der Geräteliste des Routers verwenden. Im Router kann man dem Display auch eine feste IP zuweisen.
- **Kein WLAN:** Name und Passwort in `wifi_config.h` prüfen. Das Board braucht 2,4 GHz. Der serielle Monitor zeigt an, ob die Verbindung steht.
- **„Speicher nicht verfügbar“ auf der Webseite:** Das Partition Scheme ist falsch. Siehe Erstinstallation, Schritt 3.
- **Schwarz und Weiß vertauscht:** oben im Sketch `SWAP_BLACK_WHITE` umstellen. Beim getesteten Panel (Seeed_GFX2, Stand Dezember 2026) muss es `true` sein. Das erkennt man daran, dass das Bild nach dem Blinken invertiert stehen bleibt.
- **Display bleibt leer:** in `setup()` `Config_Seeed_ePaper_7inch5_BW_UC8179` durch `Config_Seeed_ePaper_7inch5_BW_JD79686B` ersetzen. Das Panel gibt es mit zwei Controllern.
- **Keine Verbindung zur Roxy:** Die Roxy-App schließen oder auf der Webseite „Pause für die App“ verwenden. Die Maschine nimmt nur eine Bluetooth-Verbindung an.
- **Kein Port beim USB-Hochladen:** Am XIAO **B** gedrückt halten, kurz **R** drücken, B loslassen.

## Dateien
| Datei | Inhalt |
|---|---|
| `roxy_epaper.ino` | Hauptprogramm: Bluetooth, Anzeige, WLAN, Webserver |
| `wifi_config.example.h` | Vorlage für die WLAN-Zugangsdaten (`wifi_config.h`) |
| `motifs.h` | Motivspeicher (eingebaute Tassen + hochgeladene Bilder) |
| `roxy_image.h` | Bildformat und Prüfung |
| `roxy_protocol.h` | Auswertung der Roxy-Daten |
| `web_ui.h` | Webseite (erzeugt aus `web/index.html`) |
| `cup_bitmap.h` | eingebaute Tasse |
| `cup2_bitmap.h` (optional) | weiteres eingebautes Motiv, wird automatisch eingebunden, wenn vorhanden (`tools/image_to_header.py`) |

## Sicherheit
Die Webseite hat keine Anmeldung. Jeder im Heimnetz kann Motive ändern und Updates einspielen. Das Display nicht aus dem Internet erreichbar machen (keine Portfreigabe im Router).
