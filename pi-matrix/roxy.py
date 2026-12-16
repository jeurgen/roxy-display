#!/usr/bin/env python3
"""roxy.py – liest die Live-Daten der Roxy Espresso per Bluetooth LE (nur lesend).

    client = RoxyClient(); client.start()      # läuft als Hintergrund-Thread
    st = client.snapshot()                      # aktueller Zustand (Kopie)

Direkt gestartet (python3 roxy.py) gibt es die Werte im Terminal aus – zum Testen
der Bluetooth-Verbindung ohne Display.
Benötigt: bleak  (sudo apt install python3-bleak)
"""
import asyncio
import dataclasses
import threading
import time
from dataclasses import dataclass, field

DEVICE_NAME = "ROXY"
SHOT_UUID = "a85d53b6-73ff-464c-bd19-7e3882fc87bd"  # SHOT: alle 400 ms während des Bezugs
TEMP_UUID = "e0da30a1-7e0d-4a1e-8a08-cd4bb5dc8d83"  # TEMP: alle 1–2 s
HIST_LEN = 64  # 64 Spalten × 0,4 s = 25,6 s Kurve


@dataclass
class RoxyState:
    connected: bool = False
    have_temp: bool = False
    temp_target: float = 0.0
    temp_heater: float = 0.0
    temp_brew: float = 0.0
    brewing: bool = False          # Pumpe läuft
    have_shot: bool = False        # mindestens ein Bezug abgeschlossen
    shot_ended_at: float = 0.0     # time.monotonic() beim Bezugsende
    pressure: float = 0.0          # bar
    flow: float = 0.0              # ml/s
    weight: float = 0.0            # g
    weight_target: float = 0.0     # g
    shot_s: float = 0.0            # Bezugszeit in s
    hist_p: list = field(default_factory=list)
    hist_f: list = field(default_factory=list)

    def copy(self):
        return dataclasses.replace(self, hist_p=list(self.hist_p), hist_f=list(self.hist_f))


def _floats(s):
    out = []
    for part in s.split(";"):
        try:
            out.append(float(part))
        except ValueError:
            break
    return out


def apply_message(st, msg, now):
    """Verarbeitet eine SHOT:- oder TEMP:-Nachricht. Felder: siehe README."""
    if msg.startswith("SHOT:"):
        f = _floats(msg[5:])
        if len(f) < 15:
            return False
        pump = f[12] > 0.5
        if pump and not st.brewing:  # neuer Bezug
            st.brewing = True
            st.hist_p.clear()
            st.hist_f.clear()
        if not pump and not st.brewing:  # Nachlauf-Pakete: Zeit bleibt stehen
            if st.have_shot:
                st.weight = f[9]
            return True
        st.temp_target, st.temp_heater, st.temp_brew = f[4], f[5], f[7]
        st.weight_target, st.weight, st.shot_s = f[8], f[9], f[10] / 1000.0
        if pump:
            st.pressure, st.flow = f[1], f[3]
            st.hist_p.append(f[1])
            st.hist_f.append(f[3])
            del st.hist_p[:-HIST_LEN]
            del st.hist_f[:-HIST_LEN]
        else:  # erstes Paket mit Pumpe aus = Bezug fertig
            st.brewing = False
            st.have_shot = True
            st.shot_ended_at = now
            st.pressure = st.flow = 0.0
        return True
    if msg.startswith("TEMP:"):
        f = _floats(msg[5:])
        if len(f) < 4:
            return False
        st.temp_target, st.temp_heater, st.temp_brew = f[0], f[1], f[3]
        st.have_temp = True
        return True
    return False


class RoxyClient(threading.Thread):
    """Sucht die Roxy, verbindet sich, abonniert die Daten und verbindet sich bei Abbruch neu."""

    def __init__(self, name=DEVICE_NAME, verbose=True):
        super().__init__(daemon=True)
        self._lock = threading.Lock()
        self._st = RoxyState()
        self._name = name
        self._verbose = verbose
        self._pause_until = 0.0

    def snapshot(self):
        with self._lock:
            return self._st.copy()

    def pause(self, seconds=300):
        """Verbindung für eine Weile freigeben, damit sich die Roxy-App verbinden kann."""
        self._pause_until = time.monotonic() + seconds

    def _log(self, msg):
        if self._verbose:
            print(f"[roxy] {msg}", flush=True)

    def _on_notify(self, _sender, data):
        msg = bytes(data).decode("ascii", "replace").strip("\x00\r\n ")
        with self._lock:
            apply_message(self._st, msg, time.monotonic())

    def run(self):
        asyncio.run(self._main())

    async def _main(self):
        from bleak import BleakClient, BleakScanner
        while True:
            if time.monotonic() < self._pause_until:
                await asyncio.sleep(1)
                continue
            try:
                dev = await BleakScanner.find_device_by_name(self._name, timeout=10)
                if dev is None:
                    continue  # Maschine aus – weiter suchen
                self._log(f"gefunden: {dev.address}")
                async with BleakClient(dev) as client:
                    await client.start_notify(SHOT_UUID, self._on_notify)
                    await client.start_notify(TEMP_UUID, self._on_notify)
                    with self._lock:
                        self._st.connected = True
                    self._log("verbunden, Daten aktiv")
                    while client.is_connected and time.monotonic() >= self._pause_until:
                        await asyncio.sleep(0.5)
                self._log("getrennt")
            except Exception as e:  # noqa: BLE001 – Verbindung soll sich immer wieder aufbauen
                self._log(f"Fehler: {e!r}")
                await asyncio.sleep(3)
            finally:
                with self._lock:
                    self._st.connected = False
                    self._st.brewing = False
                    self._st.have_temp = False


class RoxyReplay(threading.Thread):
    """Spielt einen aufgezeichneten Bezug ab (gleiche Schnittstelle wie RoxyClient)."""

    def __init__(self, path, loop=True):
        super().__init__(daemon=True)
        self._lock = threading.Lock()
        self._st = RoxyState(connected=True)
        self._lines = [l.strip() for l in open(path, encoding="ascii") if l.strip()]
        self._loop = loop

    def snapshot(self):
        with self._lock:
            return self._st.copy()

    def pause(self, seconds=300):
        pass

    def run(self):
        while True:
            for msg in self._lines:
                with self._lock:
                    apply_message(self._st, msg, time.monotonic())
                time.sleep(0.4 if msg.startswith("SHOT:") else 0.2)
            if not self._loop:
                return
            time.sleep(20)  # Ergebnis eine Weile zeigen, dann von vorn


if __name__ == "__main__":
    c = RoxyClient()
    c.start()
    while True:
        s = c.snapshot()
        if not s.connected:
            print("suche Roxy …")
        elif s.brewing:
            print(f"BEZUG {s.shot_s:5.1f}s  {s.pressure:4.1f}bar  {s.flow:4.1f}ml/s  "
                  f"{s.weight:5.1f}/{s.weight_target:.1f}g  {s.temp_brew:.1f}°C")
        else:
            last = f"  letzter Bezug: {s.shot_s:.1f}s {s.weight:.1f}g" if s.have_shot else ""
            print(f"bereit  Heizer {s.temp_heater:.1f}/{s.temp_target:.0f}°C{last}")
        time.sleep(1)
