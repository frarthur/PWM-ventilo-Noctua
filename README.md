<p align="right"><a href="README.fr.md"><kbd>&nbsp;🇫🇷&nbsp;Français</kbd></a></p>

# PWM Ventilo Noctua

ESP32 controller for a 4-pin Noctua fan (25 kHz PWM). The fan runs either from a potentiometer (manual mode) or from the PC's CPU temperature fetched over the network (auto mode), with an embedded web interface.

![Web interface](docs/webui.png)

## Features

- 25 kHz, 10-bit PWM and RPM reading from the tachometer wire
- Manual mode with a potentiometer, auto mode with a 6-point temperature curve
- Curve edited in the browser and saved in flash (NVS)
- Failsafe: fan at 100% if the PC stops responding for more than 15 s
- 30 min history chart (one point every 5 s)
- FR / EN interface and JSON API

## Hardware

| Signal | GPIO |
| --- | --- |
| Fan PWM | 25 |
| Tachometer | 33 |
| Manual/auto switch | 27 |
| Potentiometer | 34 |

Power: USB 5 V → step-up converter → 12 V (fan) → buck converter → 5 V (ESP32). Fan, ESP32 and converters share a common GND. The tachometer wire is open-collector (internal pull-up enabled).

## Requirements

- ESP32 board (`esp32dev`) and a 4-pin PWM fan powered from 12 V
- [PlatformIO](https://platformio.org/) (VS Code extension or CLI)
- On the PC: [Core Temp](https://www.alcpu.com/CoreTemp/) with the [Core Temp Remote Server](https://www.alcpu.com/CoreTemp/addons.html) add-on (default port 5200)

## Configuration

Copy `include/config.h.example` to `include/config.h` and fill in `WIFI_SSID`, `WIFI_PASSWORD` and `PC_IP`.

| Option | Role |
| --- | --- |
| `SWITCH_TO_3V3` / `SWITCH_TO_GND` | Switch wiring (uncomment one) |
| `POT_INVERTED` | Potentiometer wired backwards |
| `PWM_INVERTED` | PWM driven through an inverting transistor |
| `LANG_FR` / `LANG_EN` | Web interface language |

The pinout is set in `include/config.h` and the static IP (default `192.168.1.250`) in `src/main.cpp`.

## Installation

```bash
git clone https://github.com/frarthur/PWM-ventilo-Noctua.git
cd PWM-ventilo-Noctua
cp include/config.h.example include/config.h
pio run -t upload
```

## Usage

Open `http://192.168.1.250/`. The switch selects manual mode (potentiometer) or auto mode (average of all CPU cores reported by Core Temp). Edit the curve and click **Save**.

The ESP32 polls the Core Temp Remote Server over TCP (port 5200) every 2 s. API endpoints: `GET /api/status`, `GET /api/history`, `GET /api/curve`, `POST /api/curve` (`c0=20&c1=30...`).
