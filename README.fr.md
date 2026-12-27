<p align="right"><a href="README.md"><kbd>&nbsp;🇬🇧&nbsp;English</kbd></a></p>

# PWM Ventilo Noctua

Contrôleur ESP32 pour ventilateur Noctua 4 broches (PWM 25 kHz). Le ventilateur suit soit un potentiomètre (mode manuel), soit la température CPU du PC récupérée par le réseau (mode auto), avec une interface web intégrée.

![Interface web](docs/webui.png)

## Fonctionnalités

- PWM 25 kHz sur 10 bits et lecture du régime par le fil tachymètre
- Mode manuel au potentiomètre, mode auto avec courbe de température à 6 points
- Courbe modifiable dans le navigateur et enregistrée en flash (NVS)
- Sécurité : ventilateur à 100 % si le PC ne répond plus depuis plus de 15 s
- Historique de 30 min (un point toutes les 5 s)
- Interface FR / EN et API JSON

## Matériel

| Signal | GPIO |
| --- | --- |
| PWM du ventilateur | 25 |
| Tachymètre | 33 |
| Commutateur manuel/auto | 27 |
| Potentiomètre | 34 |

Alimentation : USB 5 V → convertisseur step-up → 12 V (ventilateur) → convertisseur buck → 5 V (ESP32). Ventilateur, ESP32 et convertisseurs partagent le même GND. Le fil tachymètre est en collecteur ouvert (pull-up interne activée).

## Prérequis

- Carte ESP32 (`esp32dev`) et ventilateur PWM 4 broches alimenté en 12 V
- [PlatformIO](https://platformio.org/) (extension VS Code ou CLI)
- Côté PC : [Core Temp](https://www.alcpu.com/CoreTemp/) et son add-on [Core Temp Remote Server](https://www.alcpu.com/CoreTemp/addons.html) (port 5200 par défaut)

## Configuration

Copie `include/config.h.example` en `include/config.h` et renseigne `WIFI_SSID`, `WIFI_PASSWORD` et `PC_IP`.

| Option | Rôle |
| --- | --- |
| `SWITCH_TO_3V3` / `SWITCH_TO_GND` | Câblage du commutateur (en décommenter un seul) |
| `POT_INVERTED` | Potentiomètre câblé à l'envers |
| `PWM_INVERTED` | PWM passant par un transistor inverseur |
| `LANG_FR` / `LANG_EN` | Langue de l'interface web |

Le brochage se règle dans `include/config.h` et l'IP statique (par défaut `192.168.1.250`) dans `src/main.cpp`.

## Installation

```bash
git clone https://github.com/frarthur/PWM-ventilo-Noctua.git
cd PWM-ventilo-Noctua
cp include/config.h.example include/config.h
pio run -t upload
```

## Utilisation

Ouvre `http://192.168.1.250/`. Le commutateur choisit le mode manuel (potentiomètre) ou auto (moyenne de tous les cœurs CPU remontée par Core Temp). Modifie la courbe puis clique sur **Enregistrer**.

L'ESP32 interroge le Core Temp Remote Server en TCP (port 5200) toutes les 2 s. Endpoints de l'API : `GET /api/status`, `GET /api/history`, `GET /api/curve`, `POST /api/curve` (`c0=20&c1=30...`).
