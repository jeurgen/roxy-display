"""roxy_screen.py – zeichnet die Roxy-Daten auf eine 64×32-Matrix (rpi-rgb-led-matrix)."""
import time

from rgbmatrix import graphics

# ---------------- Einstellungen ----------------
RESULT_SECONDS = 300   # Ergebnis nach dem Bezug so lange zeigen, dann zurück zur normalen Anzeige
SHOW_HEATING = True    # nach dem Einschalten Aufheizen anzeigen, bis Zieltemperatur erreicht
READY_DELTA = 1.5      # °C unter Ziel gilt als „bereit“

W, H = 64, 32
WHITE = graphics.Color(255, 255, 255)
GREY = graphics.Color(110, 110, 110)
DIM = graphics.Color(30, 30, 30)
RED = graphics.Color(255, 40, 30)
BLUE = graphics.Color(40, 90, 255)
GREEN = graphics.Color(40, 220, 60)
YELLOW = graphics.Color(230, 180, 20)
ORANGE = graphics.Color(255, 110, 0)


def screen_mode(st, now=None):
    """'shot' | 'result' | 'heating' | None (None = normale Anzeige)."""
    now = time.monotonic() if now is None else now
    if st.brewing:
        return "shot"
    if st.have_shot and now - st.shot_ended_at < RESULT_SECONDS:
        return "result"
    if SHOW_HEATING and st.connected and st.have_temp and st.temp_heater < st.temp_target - READY_DELTA:
        return "heating"
    return None


class RoxyScreen:
    def __init__(self, font_dir):
        self.small = graphics.Font()
        self.small.LoadFont(f"{font_dir}/5x7.bdf")
        self.big = graphics.Font()
        self.big.LoadFont(f"{font_dir}/10x20.bdf")

    # ---- Hilfen ----
    @staticmethod
    def _width(font, s):
        return sum(font.CharacterWidth(ord(c)) for c in s)

    @staticmethod
    def _text(canvas, font, x, top, color, s):
        graphics.DrawText(canvas, font, x, top + font.baseline, color, s)

    @staticmethod
    def _degree(canvas, x, y, c):
        for dx, dy in ((1, 0), (0, 1), (2, 1), (1, 2)):
            canvas.SetPixel(x + dx, y + dy, c.red, c.green, c.blue)

    @staticmethod
    def _scale(v, vmax, y0, h):
        px = max(0, min(h - 1, round(v / vmax * (h - 1))))
        return y0 + h - 1 - px

    # ---- Bildschirme ----
    def draw(self, canvas, st, mode):
        if mode in ("shot", "result"):
            self._draw_shot(canvas, st, done=(mode == "result"))
        elif mode == "heating":
            self._draw_heating(canvas, st)

    def _draw_shot(self, canvas, st, done):
        f = self.small
        # Zeile 1: Zeit | Gewicht
        self._text(canvas, f, 0, 0, GREEN if done else WHITE, f"{st.shot_s:.1f}s")
        s = f"{st.weight:.1f}g"
        self._text(canvas, f, W - self._width(f, s), 0, YELLOW, s)
        # Zeile 2: Druck | Brühtemperatur
        if done:
            self._text(canvas, f, 0, 9, GREY, "fertig")
        else:
            self._text(canvas, f, 0, 9, RED, f"{st.pressure:.1f}bar")
        s = f"{st.temp_brew:.0f}"
        self._text(canvas, f, W - self._width(f, s) - 4, 9, GREEN, s)
        self._degree(canvas, W - 3, 9, GREEN)
        # Fortschritt zum Zielgewicht
        graphics.DrawLine(canvas, 0, 17, W - 1, 17, DIM)
        if st.weight_target > 0 and st.weight > 0:
            w = min(W, int(W * st.weight / st.weight_target))
            graphics.DrawLine(canvas, 0, 17, w - 1, 17, YELLOW)
        # Kurve: Druck rot (0–10 bar), Fluss blau (0–6 ml/s)
        gy, gh = 19, 13
        prev = None
        for i, (p, fl) in enumerate(zip(st.hist_p, st.hist_f)):
            py, fy = self._scale(p, 10, gy, gh), self._scale(fl, 6, gy, gh)
            if prev:
                graphics.DrawLine(canvas, i - 1, prev[1], i, fy, BLUE)
                graphics.DrawLine(canvas, i - 1, prev[0], i, py, RED)
            else:
                canvas.SetPixel(i, fy, BLUE.red, BLUE.green, BLUE.blue)
                canvas.SetPixel(i, py, RED.red, RED.green, RED.blue)
            prev = (py, fy)

    def _draw_heating(self, canvas, st):
        s = f"{st.temp_heater:.0f}"
        w = self._width(self.big, s)
        x = (W - w - 4) // 2
        self._text(canvas, self.big, x, 0, ORANGE, s)
        self._degree(canvas, x + w + 1, 4, ORANGE)
        label = f"heizt auf {st.temp_target:.0f}"
        self._text(canvas, self.small, (W - self._width(self.small, label)) // 2, 23, GREY, label)
