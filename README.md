# esp32-ccs811-air-quality-mqtt — publish eCO2 and TVOC from a CCS811 over MQTT

IoT example by [Fluidwire](https://fluidwire.com/).

Sample sketch for an ESP32 dev board that reads indoor air quality from a **CCS811** gas sensor over I2C and publishes it to MQTT on a fixed interval. The CCS811 reports two numbers: an **equivalent CO2** figure (eCO2, in ppm) and **total volatile organic compounds** (TVOC, in ppb). Together they give a cheap, useful read on how "stuffy" a room is — the core of a ventilation or classroom-air monitoring node.

The sensor needs to warm up before its numbers mean much: a brand-new CCS811 wants a 48-hour initial burn-in, and every session it takes roughly 20 minutes to settle. The sketch handles the sensor handshake, waits for each fresh sample, and publishes a compact JSON payload so you can chart air quality from any MQTT dashboard.

## What it does

On boot the sketch starts I2C, brings up the CCS811, and waits for the sensor to signal it has a reading ready. Every `PUBLISH_MS` (default 60 s) it reads eCO2 and TVOC, packs them into JSON alongside an uptime counter, and publishes to MQTT. The uptime field makes it easy to see how far into the warm-up you are when the early readings look flat.

## Required hardware

- 1x ESP32 dev board
- 1x CCS811 air-quality breakout (I2C, e.g. the Adafruit or common CJMCU-811 board)
- An MQTT broker (local Mosquitto, or a public test broker like `broker.hivemq.com`)
- A 2.4 GHz WiFi network

## Required libraries

Install via Library Manager:

- **Adafruit CCS811 Library** by Adafruit
- **Adafruit BusIO** by Adafruit (installed automatically as a dependency)
- **PubSubClient** by Nick O'Leary

## Wiring

The CCS811 is a 3.3 V I2C device. The **WAK** (wake) pin is active-low — tie it to GND so the sensor stays awake.

| CCS811 pin | ESP32 pin |
|------------|-----------|
| VCC        | 3V3       |
| GND        | GND       |
| SDA        | GPIO21    |
| SCL        | GPIO22    |
| WAK        | GND       |

Most breakouts default to I2C address **0x5A**. If yours straps ADDR high it will be **0x5B** — change `CCS811_ADDR` in the sketch to match.

## Setup

1. Copy `config.h.example` → `config.h`. Fill in your WiFi + MQTT broker details.
2. Wire the sensor as above.
3. Flash. Open the Serial Monitor at **115200 baud**. Give it ~20 minutes to settle before trusting the numbers.

## Expected serial output

```
[ccs811] found; warming up (allow ~20 min to settle)
[wifi] connecting to my-network
....
[wifi] IP: 192.168.1.42
[mqtt] connecting... ok
[mqtt] {"eco2_ppm":400,"tvoc_ppb":0,"uptime_s":1}
[mqtt] {"eco2_ppm":612,"tvoc_ppb":34,"uptime_s":61}
```

Subscribe from your machine to watch the reports arrive:

```
mosquitto_sub -h broker.hivemq.com -t fluidwire/demo/airquality
```

## Troubleshooting

- **`[ccs811] not found`** — check the four I2C wires and that WAK is tied to GND. If the board's ADDR pin is pulled high, set `CCS811_ADDR` to `0x5B`. The CCS811 is 3.3 V — don't feed it 5 V.
- **eCO2 stuck at 400, TVOC at 0** — that's the floor. The sensor hasn't warmed up yet (or the room really is that clean). Breathe near it after a few minutes of run time and watch the numbers climb.
- **Readings never settle / look wild** — a fresh sensor needs the 48-hour initial burn-in. After that, allow ~20 minutes each session.
- **`failed state=-2`** on MQTT — the broker host/port is wrong or unreachable. `-2` is a network/connection failure.
- **`[ccs811] read error`** — an I2C hiccup; usually a loose SDA/SCL jumper or a shared bus conflict. Keep the wires short.

## Security note

This sketch keeps your WiFi and MQTT credentials in `config.h`, which is `.gitignore`'d — it never gets committed. Only `config.h.example` ships in the repo. Never hardcode real SSID/password into the `.ino`. On a public broker anyone subscribed to your topic can read your air-quality data; use a private broker with `MQTT_USER`/`MQTT_PASSWORD` (and TLS — see [esp32-mqtt-tls-secure](https://github.com/fluidwire/esp32-mqtt-tls-secure)) for anything you'd rather keep private.

## License

MIT — see [LICENSE](LICENSE).

## Got stuck?

Drop by [fluidwire.com](https://fluidwire.com/) — happy to help.
