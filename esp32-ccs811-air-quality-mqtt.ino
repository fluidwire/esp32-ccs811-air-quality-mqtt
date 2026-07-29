/*
 * ESP32 CCS811 Air-Quality Node (MQTT)
 * ------------------------------------
 * Reads indoor air quality from a CCS811 gas sensor and publishes it to MQTT
 * on a fixed interval. The CCS811 measures two things over I2C:
 *   - eCO2  : equivalent CO2 in ppm (400-8192), estimated from the gas load
 *   - TVOC  : total volatile organic compounds in ppb (0-1187)
 *
 * The CCS811 needs to warm up. On a brand-new sensor the datasheet asks for a
 * 48-hour initial burn-in; after that, allow ~20 minutes of run time for the
 * readings to settle each session. Until it has settled the numbers will sit
 * near the floor (eCO2 ~400 ppm, TVOC ~0) and then start tracking the room.
 *
 * Each interval this sketch publishes:
 *   - eco2_ppm  : equivalent CO2 in parts per million
 *   - tvoc_ppb  : total VOC in parts per billion
 *   - uptime_s  : seconds since boot (handy for judging warm-up)
 *
 * Required libraries (install via Library Manager):
 *   - "Adafruit CCS811 Library" by Adafruit
 *   - "Adafruit BusIO" by Adafruit  (pulled in as a dependency)
 *   - "PubSubClient" by Nick O'Leary
 *
 * Wiring (I2C):
 *   CCS811 VCC  -> ESP32 3V3
 *   CCS811 GND  -> ESP32 GND
 *   CCS811 SDA  -> ESP32 GPIO21
 *   CCS811 SCL  -> ESP32 GPIO22
 *   CCS811 WAK  -> ESP32 GND   (WAKE is active-low; tie low to keep it awake)
 *
 * Setup:
 *   1. Copy config.h.example to config.h
 *   2. Fill in WiFi + MQTT broker details.
 *   3. Flash. Open Serial Monitor at 115200.
 *
 * Sample MQTT payload:
 *   {"eco2_ppm":612,"tvoc_ppb":34,"uptime_s":120}
 *
 * (c) 2026 Fluidwire. Released under the MIT License.
 * https://github.com/fluidwire
 */

#include <WiFi.h>
#include <Wire.h>
#include <Adafruit_CCS811.h>
#include <PubSubClient.h>
#include "config.h"

// Default I2C address is 0x5A. Some breakouts strap it to 0x5B -- pass that to
// ccs.begin(0x5B) below if your board's ADDR pin is pulled high.
const uint8_t  CCS811_ADDR = 0x5A;

// How often to publish an air-quality report.
const uint32_t PUBLISH_MS  = 60UL * 1000UL;

Adafruit_CCS811 ccs;
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

uint32_t lastPublish = 0;

void connectWiFi() {
  Serial.print(F("[wifi] connecting to "));
  Serial.println(WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print('.');
  }
  Serial.println();
  Serial.print(F("[wifi] IP: "));
  Serial.println(WiFi.localIP());
}

void connectMQTT() {
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  while (!mqtt.connected()) {
    Serial.print(F("[mqtt] connecting... "));
    bool ok = strlen(MQTT_USER) > 0
      ? mqtt.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASSWORD)
      : mqtt.connect(MQTT_CLIENT_ID);
    if (ok) {
      Serial.println(F("ok"));
    } else {
      Serial.print(F("failed state="));
      Serial.println(mqtt.state());
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);

  Wire.begin();
  if (!ccs.begin(CCS811_ADDR)) {
    Serial.println(F("[ccs811] not found -- check wiring and I2C address"));
    while (true) delay(1000);
  }
  Serial.println(F("[ccs811] found; warming up (allow ~20 min to settle)"));

  // Wait for the sensor's own calibration to be ready before first read.
  while (!ccs.available()) delay(100);

  connectWiFi();
  lastPublish = millis() - PUBLISH_MS;  // publish promptly after connecting
}

void loop() {
  if (!mqtt.connected()) connectMQTT();
  mqtt.loop();

  uint32_t now = millis();
  if (now - lastPublish < PUBLISH_MS) {
    delay(20);
    return;
  }
  lastPublish = now;

  if (!ccs.available()) {
    Serial.println(F("[ccs811] no data ready this cycle"));
    return;
  }
  if (ccs.readData() != 0) {
    Serial.println(F("[ccs811] read error"));
    return;
  }

  uint16_t eco2 = ccs.geteCO2();
  uint16_t tvoc = ccs.getTVOC();

  char buf[96];
  snprintf(buf, sizeof(buf),
           "{\"eco2_ppm\":%u,\"tvoc_ppb\":%u,\"uptime_s\":%lu}",
           (unsigned)eco2, (unsigned)tvoc,
           (unsigned long)(now / 1000UL));

  Serial.print(F("[mqtt] "));
  Serial.println(buf);
  mqtt.publish(MQTT_TOPIC, buf);
}
