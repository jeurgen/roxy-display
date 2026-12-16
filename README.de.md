# roxy-display

Ein kleines ePaper-Display für die **Roxy Espresso**. Es zeigt während des Bezugs live Bezugszeit, Gewicht, Druck, Temperatur und die Extraktionskurve, ganz ohne Handy-App. Im Standby zeigt es ein Bild deiner Wahl, das du per WLAN vom Handy aus wechseln kannst.

🇬🇧 [English version](README.md)

<img src="docs/images/display_photo.jpg" width="600" alt="roxy-display an der Wand neben der Espressomaschine">

<p>
  <img src="docs/images/standby_cup.png" width="400" alt="Standby-Bild auf dem 800×480-ePaper">
  <img src="docs/images/web_ui.png" width="300" alt="Webseite des Displays">
</p>

> **Mit Claude erstellt.** Im Wesentlichen der gesamte Code und die Dokumentation in diesem Repository wurden von [Claude](https://claude.ai) (Anthropic) im Gespräch mit dem Repository-Inhaber geschrieben. Von ihm stammen die Idee, die Hardware, die Bluetooth-Mitschnitte und die Tests an echter Hardware.

## Funktionen
- **Live-Bezugsdaten** per Bluetooth LE (nur lesend): Zeit, Gewicht und Zielgewicht, Druck, Fluss, Brühtemperatur und Kurve
- **Automatischer Wechsel:** Die Daten erscheinen, wenn die Maschine eingeschaltet wird oder ein Bezug startet, und bleiben nach dem Bezug 5 Minuten stehen. Danach, oder wenn die Maschine aus ist, kommt wieder das Standby-Bild.
- **Webseite** (`http://roxy-display.local`): Bilder hochladen (PNG/JPG/GIF/WebP/BMP/SVG). Der Browser wandelt sie in Schwarz-Weiß um und zeigt eine exakte Vorschau. Außerdem: bis zu 30 Motive verwalten, Aktionen auslösen, Firmware aktualisieren.
- **URL-Aktionen** z. B. für iOS-Kurzbefehle: `/api/next`, `/api/lastshot`, `/api/show?id=N`, `/api/refresh`, `/api/pause`
- **Updates per WLAN** aus der Arduino IDE (Netzwerk-Port) oder über die Webseite
- **Eingabeprüfung** auf allen Stufen: Prüfung im Browser, festes Dateiformat mit Prüfsumme, Übernahme erst nach erfolgreicher Prüfung, Ersatzbild bei Fehlern
- **Alternative:** Python-Version für eine 64×32-LED-Matrix am Raspberry Pi (`pi-matrix/`)

## Hardware
| Teil | Hinweis |
|---|---|
| Seeed Studio **XIAO ePaper Display Board EE04** (XIAO ESP32-S3 Plus) | ca. 14 € |
| Seeed Studio **7,5"-ePaper monochrom**, 800×480, 24-poliges FPC | ca. 45 € |
| USB-C-Netzteil | Dauerbetrieb am Netz (Bluetooth sucht ständig) |

## Schnellstart
1. Arduino IDE 2, **Boardpaket esp32 in Version 3.x** (mit 4.x kompiliert Seeed_GFX2 derzeit nicht) sowie die Bibliotheken **Seeed_GFX2** und **NimBLE-Arduino** installieren.
2. `firmware/roxy_epaper/wifi_config.example.h` nach `wifi_config.h` kopieren und die WLAN-Daten eintragen. Der ESP32 braucht ein 2,4-GHz-Netz.
3. Board **XIAO_ESP32S3_PLUS**, PSRAM **OPI PSRAM**, Partition Scheme **16M Flash (3MB APP/9.9MB FATFS)**, dann per USB hochladen.
4. `http://roxy-display.local` öffnen.

Ausführliche Anleitung, Fehlersuche und Eigenheiten des Panels: [firmware/README.md](firmware/README.md).

## Aufbau des Repositorys
```
firmware/roxy_epaper/   Arduino-Sketch für XIAO EE04 + 7,5"-ePaper
  web/index.html        Quelltext der Webseite (eingebettet als web_ui.h)
pi-matrix/              Python-Version für eine 64×32-HUB75-LED-Matrix am Raspberry Pi
docs/PROTOCOL.md        bekannte Details zu den Bluetooth-Daten der Roxy (englisch)
tools/                  Werkzeug, um ein Bild in ein eingebautes Motiv (C-Header) umzuwandeln
```

## Funktionsweise
```
Roxy ──BLE-Benachrichtigungen──▶ ESP32-S3 ──SPI──▶ 7,5"-ePaper
                                    │
                                    └── WLAN: Webseite, URL-Aktionen, Updates
```
Das Display verbindet sich als Bluetooth-LE-Zentrale mit der Maschine und abonniert zwei Datenkanäle. Es schreibt nie etwas an die Maschine. Die Maschine nimmt nur eine Verbindung gleichzeitig an. Für die offizielle App gibt man die Verbindung per „Pause für die App“ bzw. `/api/pause` frei.

## Haftungsausschluss
- Unabhängiges Hobbyprojekt. Es ist **nicht mit dem Hersteller der Roxy Espresso verbunden** und wird von ihm weder unterstützt noch empfohlen. „Roxy“ wird nur verwendet, um die Kompatibilität zu beschreiben.
- Die Protokollangaben stammen aus der Beobachtung des Bluetooth-Verkehrs der eigenen Maschine, zum Zweck der Interoperabilität. Es wurde weder eine Firmware noch eine App dekompiliert oder verändert. Das Display liest nur.
- Nutzung auf eigene Gefahr. Das Display ist keine Sicherheitseinrichtung. Ein Firmware-Update der Maschine kann die Kompatibilität jederzeit beenden.

## Lizenz
[MIT](LICENSE). Das gilt für Code, Dokumentation und das eingebaute Tassenmotiv in diesem Repository.

Fremdkomponenten sind **nicht enthalten**. Sie werden separat installiert und stehen unter eigenen Lizenzen:

| Komponente | Lizenz |
|---|---|
| [Seeed_GFX2](https://github.com/Seeed-Studio/Seeed_GFX2) (inkl. Schriften) | MIT (Schriften: siehe Bibliothek) |
| [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) | Apache-2.0 |
| [arduino-esp32](https://github.com/espressif/arduino-esp32) | LGPL-2.1 |
| [bleak](https://github.com/hbldh/bleak) (Pi-Version) | MIT |
| [rpi-rgb-led-matrix](https://github.com/hzeller/rpi-rgb-led-matrix) (Pi-Version) | GPL-2.0 |

Bilder, die du auf dein Display hochlädst, bleiben auf dem Gerät. Prüfe die Lizenz eines Bildes, bevor du es in ein öffentliches Repository aufnimmst.
