# PWM Ventilo Noctua — ESP32

Noctua 4-pin fan controller (25 kHz PWM) driven by an ESP32, with two modes:

- **Manual**: speed follows a potentiometer
- **Auto**: speed follows the PC's CPU temperature, fetched over the network (Core Temp Remote Server), through a customizable curve

All with an **embedded web interface**: live temperature and speed, 30 min history chart, real RPM, and temperature → speed curve editing (saved in flash, persistent across reboots).

<!-- Web interface screenshot: -->
![Web interface](docs/webui.png)

## Features

- 25 kHz / 10-bit PWM, compliant with the Intel 4-pin fan spec
- RPM reading via the tachometer wire (interrupt)
- Physical manual / auto switch
- 6-point curve (0 / 50 / 60 / 70 / 80 / 90 °C) editable on the web page, stored in NVS
- Failsafe: if the PC stops responding > 15 s in auto mode → fan at 100%
- 30 min history (1 point / 5 s) rendered in the browser, no external dependency (no CDN)
- FR / EN interface
- JSON API: `/api/status`, `/api/history`, `/api/curve`

## Hardware

| Item | Detail |
|---|---|
| ESP32 | "ESP32 Dev Module" type board |
| Fan | Noctua 4-pin (PWM), powered from 12 V |
| Step-up converter | boosts USB 5 V → 12 V for the fan |
| Buck converter | steps down 12 V → 5 V to power the ESP32 |
| Potentiometer | 10 kΩ between 3V3 and GND, wiper on GPIO34 |
| Switch | between GPIO27 and 3V3 (or GND, configurable) |
| Transistor (optional) | if a level-shifter/transistor sits on the PWM line → enable `PWM_INVERTED` |

### Wiring (default)

| Signal | GPIO |
|---|---|
| Fan PWM | 25 |
| Tachometer | 33 |
| Manual/auto switch | 27 |
| Potentiometer | 34 |

**Power flow**: USB 5 V → step-up → 12 V (fan) → buck → 5 V (ESP32). Fan, ESP32, and converters share a common GND.

<img src="docs/DC-DC%20MT3608.jpg" width="250" />  <img src="docs/Buck%20DC-DC%205v.jpg" width="250" />

**Important**: fan GND and ESP32 GND must be common. The tach wire is open-collector (internal pull-up enabled in code).

<!-- Build photo: -->
![Build](docs/montage.jpg)

## PC side

Download and install [Core Temp](https://www.alcpu.com/CoreTemp/) and its [Core Temp Remote Server](https://www.alcpu.com/CoreTemp/addons.html) add-on (extract it into C:\Program Files\Core Temp\plugins — create the plugins folder if it doesn't exist), then press F8 in Core Temp to open the plugin manager. Default port is 5200. The ESP32 connects to it over TCP and reads the JSON:

```json
{"CpuInfo":{"fTemp":[56,66,58,68], ...}}
```

The temperature used is the **average of all cores**.

## Installation

1. Install the [PlatformIO IDE](https://marketplace.visualstudio.com/items?itemName=platformio.platformio-ide) VSCode extension
2. Clone the repo and open it in VSCode (PlatformIO will install the toolchain and libraries automatically)
3. Copy the config:
   ```
   include/config.h.example  →  include/config.h
   ```
4. Fill in `config.h`: SSID, WiFi password, PC IP, and the wiring options:
   - `SWITCH_TO_3V3` / `SWITCH_TO_GND` — switch wiring
   - `POT_INVERTED` — if the potentiometer is wired backwards
   - `PWM_INVERTED` — if a transistor inverts the PWM signal
   - `LANG_FR` / `LANG_EN` — web interface language
5. Optionally adjust the static IP in `src/main.cpp` (default `192.168.1.250`)
6. Flash with the upload arrow (top right) or `Ctrl+Alt+U`

## Usage

- Web interface: `http://192.168.1.250/`
- The physical switch toggles between manual (pot) and auto (network temperature)
- Edit the curve on the web page then "Save" — values survive a reboot


## API

| Endpoint | Method | Description |
|---|---|---|
| `/api/status` | GET | mode, CPU temp, fan %, RPM, PC link, IP |
| `/api/history` | GET | temp + % history (30 min) |
| `/api/curve` | GET | curve points |
| `/api/curve` | POST | `c0=20&c1=30...` updates and saves the curve |

## License

MIT
