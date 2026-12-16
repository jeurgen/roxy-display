# Roxy auf einer 64×32-LED-Matrix (Raspberry Pi)

Alternative zum ePaper: zeigt die Live-Daten der Roxy auf einer HUB75-LED-Matrix (64×32) an einem Raspberry Pi mit Adafruit RGB Matrix HAT/Bonnet. Im Einsatz auf Raspberry Pi 4 und Pi Zero.

Voraussetzung: [rpi-rgb-led-matrix](https://github.com/hzeller/rpi-rgb-led-matrix) inklusive Python-Anbindung.

| Datei | Zweck |
|---|---|
| `roxy.py` | Bluetooth-Teil: verbindet sich mit der Roxy, liest die Daten (Hintergrund-Thread) |
| `roxy_screen.py` | Zeichnet Bezug, Ergebnis und Aufheizen auf die 64×32-Matrix |
| `roxy_demo.py` | Nur die Roxy-Anzeige, zum Ausprobieren auf dem Pi 4 |
| `roxy_replay.txt` | Aufgezeichneter Bezug (24,9 s / 28,7 g) zum Abspielen ohne Maschine |

## 1. Installieren
```bash
sudo apt install python3-bleak
```
Die Dateien in denselben Ordner legen wie das eigene Display-Skript.

## 2. Testen (Pi 4)
```bash
sudo python3 roxy_demo.py --replay roxy_replay.txt   # Matrix testen, ohne Maschine
sudo python3 roxy.py                                 # nur Bluetooth testen, Ausgabe im Terminal
sudo python3 roxy_demo.py                            # live mit der Roxy
```
Die Roxy-App muss dabei geschlossen sein. Die Maschine nimmt nur eine Verbindung an.

## 3. In eine bestehende Anzeige einbauen (z. B. PV/Wetter)
```python
from roxy import RoxyClient
from roxy_screen import RoxyScreen, screen_mode

# in __init__, vor RGBMatrix(options=options):
options.drop_privileges = False   # sonst verliert der Prozess den Zugriff auf Bluetooth
# nach dem Laden der Fonts:
self.roxy = RoxyClient()
self.roxy.start()
self.roxy_screen = RoxyScreen("../../../fonts")

# in der Anzeigeschleife:
st = self.roxy.snapshot()
mode = screen_mode(st)
self.offscreen_canvas.Clear()
if mode:
    self.roxy_screen.draw(self.offscreen_canvas, st, mode)
else:
    ...  # bisherige Anzeige
self.offscreen_canvas = self.matrix.SwapOnVSync(self.offscreen_canvas)
time.sleep(0.1 if mode else 1)
```

## Verhalten
- **Bezug startet:** Die Anzeige schaltet sofort auf Zeit, Gewicht, Druck, Brühtemperatur, Gewichtsbalken und Kurve.
- **Nach dem Bezug:** Das Ergebnis bleibt `RESULT_SECONDS` stehen (5 Minuten), danach kommt wieder die normale Anzeige.
- **Maschine eingeschaltet, noch kalt:** Die Aufheiztemperatur wird angezeigt, bis die Maschine bereit ist (`SHOW_HEATING`).
- **Maschine aus:** normale Anzeige.

## Einstellungen
Oben in `roxy_screen.py`: `RESULT_SECONDS`, `SHOW_HEATING`, `READY_DELTA`.
Die Textpositionen hängen von den Fonts `5x7.bdf` und `10x20.bdf` aus dem Font-Ordner der Bibliothek ab. Die Werte für `top` in `_draw_shot` lassen sich anpassen, falls etwas um 1 px verrutscht.

## App benutzen
Solange die Anzeige verbunden ist, kommt die App nicht an die Maschine. `RoxyClient.pause(300)` gibt die Verbindung für 5 Minuten frei. Zum Auslösen eignet sich zum Beispiel ein Taster an einem freien GPIO.
