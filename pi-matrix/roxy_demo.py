#!/usr/bin/env python3
"""roxy_demo.py – Roxy-Anzeige allein auf der Matrix (zum Ausprobieren auf dem Pi 4).

    sudo python3 roxy_demo.py --replay roxy_replay.txt   # aufgezeichneten Bezug abspielen, ohne Maschine
    sudo python3 roxy_demo.py                            # live mit der Roxy
"""
import argparse
import time

from rgbmatrix import RGBMatrix, RGBMatrixOptions

from roxy import RoxyClient, RoxyReplay
from roxy_screen import RoxyScreen, screen_mode, GREY

ap = argparse.ArgumentParser()
ap.add_argument("--replay", help="Datei mit aufgezeichneten SHOT:/TEMP:-Nachrichten")
ap.add_argument("--fonts", default="../../../fonts", help="Ordner mit den BDF-Fonts")
args = ap.parse_args()

options = RGBMatrixOptions()
options.rows, options.cols = 32, 64
options.hardware_mapping = "adafruit-hat"
options.drop_privileges = False  # sonst kein Zugriff auf Bluetooth nach dem Start
with open("/proc/device-tree/model") as f:
    model = f.read()
if "Raspberry Pi 4" in model or "Raspberry Pi 5" in model:
    options.gpio_slowdown = 4
matrix = RGBMatrix(options=options)
canvas = matrix.CreateFrameCanvas()

roxy = RoxyReplay(args.replay) if args.replay else RoxyClient()
roxy.start()
screen = RoxyScreen(args.fonts)

while True:
    st = roxy.snapshot()
    mode = screen_mode(st)
    canvas.Clear()
    if mode:
        screen.draw(canvas, st, mode)
    else:  # hier stünde sonst die normale Anzeige (z. B. PV/Wetter)
        label = "ROXY ok" if st.connected else "suche ROXY"
        screen._text(canvas, screen.small, (64 - screen._width(screen.small, label)) // 2, 12, GREY, label)
    canvas = matrix.SwapOnVSync(canvas)
    time.sleep(0.1)
