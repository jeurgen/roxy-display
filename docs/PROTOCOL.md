# Roxy Espresso – Bluetooth LE protocol (read-only part)

Unofficial notes. They were derived by observing the Bluetooth traffic between a Roxy machine and the official app on the author's own devices. They are incomplete and may change with firmware updates. Fields marked with "?" are guesses.

## Connection

| | |
|---|---|
| Advertised name | `ROXY` |
| Primary service | `3f9a5dd1-37be-4822-a1f0-0f4e5d71176d` |
| Pairing / encryption | none observed |
| Connections | only one central at a time (the app and a display cannot both be connected) |
| MTU | the official app requests a large MTU; messages are up to ~100 bytes |

## Characteristics

| UUID | Handle* | Properties | Content |
|---|---|---|---|
| `a85d53b6-73ff-464c-bd19-7e3882fc87bd` | 0x2A | notify | `SHOT:` live data, every ~400 ms while brewing |
| `e0da30a1-7e0d-4a1e-8a08-cd4bb5dc8d83` | 0x39 | notify | `TEMP:` temperatures, every 1–2 s, also when idle |
| `9deae6cf-47fe-416e-9925-178d484e2adf` | 0x3F | notify | `1` when a shot starts, `0` when it ends |
| `a61b4645-a97a-4d92-becb-19536199a9cf` | 0x42 | write | commands sent by the app (`i`, `m`, `p1`–`p3`, `s`, `c`). Their meaning is not documented here and this project never writes them. |
| `984d865f-…`, `e26db103-…` | 0x33, 0x4B | notify | responses to those commands (profiles `P1`–`P3`, settings `M_…`/`S_…`, counters) |

\* Handles as seen on the tested machine. Use the UUIDs, not the handles.

All payloads are plain ASCII, with values separated by `;`.

## `SHOT:` message

Example: `SHOT:10.00;6.31;1.60;1.60;92.00;90.84;91.53;92.01;30.50;20.80;20852;16.69;1;0;1`

| # | Example | Meaning |
|---|---|---|
| 0 | 10.00 | pressure limit (bar) |
| 1 | 6.31 | **pressure, measured (bar)** |
| 2 | 1.60 | flow target (ml/s), e.g. 4.5 during pre-infusion, then 1.6 |
| 3 | 1.60 | **flow, measured (ml/s)** |
| 4 | 92.00 | **target temperature (°C)** |
| 5 | 90.84 | heater temperature (°C) |
| 6 | 91.53 | second sensor (°C) ? |
| 7 | 92.01 | **brew temperature (°C)**, the curve shown in the app |
| 8 | 30.50 | **target weight (g)** |
| 9 | 20.80 | **weight (g)**, matches the app's final value |
| 10 | 20852 | **shot time (ms)** |
| 11 | 16.69 | always 0.8 × field 9 ? |
| 12 | 1 | pump on (1) / off (0) |
| 13 | 0 | end code, 3 = shot finished ? |
| 14 | 1 | phase: 0 = pre-infusion, 1 = extraction ? |

The first message with pump = 0 marks the end of the shot. Its time value matches the "live" time the app shows at the end. The app's saved shot uses the last value with pump = 1. A few more messages follow after the end, with the final weight.

## `TEMP:` message

Example: `TEMP:92.00;91.34;37.23;78.81;0`. The fields are target temperature, heater, second sensor ? (≈ 37 °C when idle), brew temperature, and an unknown value.

## Reference implementation

- `firmware/roxy_epaper/roxy_protocol.h`: C++ parser (no Arduino dependency)
- `pi-matrix/roxy.py`: Python parser and client (bleak)
- `pi-matrix/roxy_replay.txt`: a recorded shot (`SHOT:`/`TEMP:` lines) for testing without a machine
