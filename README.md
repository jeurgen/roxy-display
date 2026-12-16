# roxy-display

A small e-paper display for the **Roxy espresso machine**. It shows shot time, weight, pressure, temperature and the extraction curve live while brewing, without opening the phone app. When idle it shows a picture of your choice, which you can change from your phone over Wi-Fi.

🇩🇪 [Deutsche Version](README.de.md)

<img src="docs/images/display_photo.jpg" width="600" alt="roxy-display on the wall next to the espresso machine">
<p>
  <img src="docs/images/standby_cup.png" width="400" alt="Standby picture on the 800×480 e-paper">
  <img src="docs/images/web_ui.png" width="300" alt="Web interface of the display">
</p>

> **Made with Claude.** Essentially all of the code and documentation in this repository was written by [Claude](https://claude.ai) (Anthropic) in a conversation with the repository owner. The owner contributed the idea, the hardware, the Bluetooth captures and testing on real hardware.

## Features
- **Live shot data** over Bluetooth LE (read-only): time, weight vs. target, pressure, flow, brew temperature, and the curve
- **Automatic switching:** data appear when the machine is switched on or a shot starts, and stay for 5 minutes after the shot. After that, or when the machine is off, the standby picture returns.
- **Web interface** (`http://roxy-display.local`): upload pictures (PNG/JPG/GIF/WebP/BMP/SVG). They are converted to 1-bit in the browser with an exact preview. You can also manage up to 30 pictures, trigger actions and update the firmware.
- **URL actions** for iOS Shortcuts and the like: `/api/next`, `/api/lastshot`, `/api/show?id=N`, `/api/refresh`, `/api/pause`
- **Over-the-air updates** from the Arduino IDE (network port) or via the web page
- **Input validation** at every step: browser checks, a fixed file format with a CRC, an atomic save, and a fallback picture
- **Alternative:** a Python version for a 64×32 LED matrix on a Raspberry Pi (`pi-matrix/`)

## Hardware
| Part | Notes |
|---|---|
| Seeed Studio **XIAO ePaper Display Board EE04** (XIAO ESP32-S3 Plus) | ~14 € |
| Seeed Studio **7.5" monochrome e-paper**, 800×480, 24-pin FPC | ~45 € |
| USB-C power supply | runs permanently on power (Bluetooth scans continuously) |

## Quick start
1. Install Arduino IDE 2, the **esp32 board package 3.x** (4.x currently does not compile Seeed_GFX2), and the libraries **Seeed_GFX2** and **NimBLE-Arduino**.
2. Copy `firmware/roxy_epaper/wifi_config.example.h` to `wifi_config.h` and enter your Wi-Fi details. The ESP32 needs a 2.4 GHz network.
3. Board **XIAO_ESP32S3_PLUS**, PSRAM **OPI PSRAM**, Partition Scheme **16M Flash (3MB APP/9.9MB FATFS)**, then upload via USB.
4. Open `http://roxy-display.local`.

Details, troubleshooting and the panel quirks are in [firmware/README.md](firmware/README.md) (German).

## Repository layout
```
firmware/roxy_epaper/   Arduino sketch for the XIAO EE04 + 7.5" e-paper
  web/index.html        source of the web interface (embedded as web_ui.h)
pi-matrix/              Python version for a 64×32 HUB75 LED matrix on a Raspberry Pi
docs/PROTOCOL.md        what is known about the Roxy Bluetooth LE data
tools/                  helper to turn an image into a built-in picture (C header)
```

## How it works
```
Roxy ──BLE notifications──▶ ESP32-S3 ──SPI──▶ 7.5" e-paper
                               │
                               └── Wi-Fi: web interface, URL actions, OTA updates
```
The display connects to the machine as a Bluetooth LE central and subscribes to two notification characteristics. It never writes to the machine. The machine accepts only one connection at a time. To use the official app, close the display's connection with the “Pause for app” button or `/api/pause`.

## Disclaimer
- This is an independent hobby project. It is **not affiliated with, endorsed by or supported by** the maker of the Roxy espresso machine. "Roxy" is used only to describe compatibility.
- The protocol notes come from observing the Bluetooth traffic of the author's own machine, for interoperability. No firmware or app was decompiled or modified. The display only reads data.
- Use at your own risk. This is not a safety device. A machine firmware update may break compatibility at any time.

## License
[MIT](LICENSE). That covers the code, documentation and the built-in cup picture in this repository.

Third-party components are **not included**. You install them separately, and each has its own license:

| Component | License |
|---|---|
| [Seeed_GFX2](https://github.com/Seeed-Studio/Seeed_GFX2) (incl. its fonts) | MIT (fonts: see library) |
| [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) | Apache-2.0 |
| [arduino-esp32](https://github.com/espressif/arduino-esp32) | LGPL-2.1 |
| [bleak](https://github.com/hbldh/bleak) (Pi version) | MIT |
| [rpi-rgb-led-matrix](https://github.com/hzeller/rpi-rgb-led-matrix) (Pi version) | GPL-2.0 |

Pictures you upload to your display stay on your device. Check the license of any picture before adding it to a public fork.
