/*
 * diag_fsr_5channel - reads all five fingertip force sensors.
 * Board: NPG Lite ESP32-C6 (Arduino board "ESP32C6 Dev Module").
 * Libraries: Wire (comes with the ESP32 board package).
 * Wiring: modules/fsr_sensing/README.md
 * STATUS: compiles; NOT YET RUN ON HARDWARE.
 */
#include <Wire.h>

const int SDA_PIN = -1;        // TODO: provisional candidate GPIO23 (electronics team)
const int SCL_PIN = -1;        // TODO: provisional candidate GPIO22 (electronics team)
const int PINKY_ADC_PIN = -1;  // TODO: ADC-capable pin (electronics team)

const uint8_t ADS_ADDR = 0x48;           // ADDR pin connected to GND
const float SUPPLY_MV = 3300.0f;
const float PULLDOWN_OHM = 10000.0f;
const char *const FINGER[5] = {"Thumb", "Index", "Middle", "Ring", "Pinky"};

void halt(const char *msg) { while (true) { Serial.println(msg); delay(2000); } }

bool adsWrite(uint8_t reg, uint16_t value) {
  Wire.beginTransmission(ADS_ADDR);
  Wire.write(reg); Wire.write(value >> 8); Wire.write(value & 0xFF);
  return Wire.endTransmission() == 0;
}

bool adsRead(uint8_t reg, uint16_t &value) {
  Wire.beginTransmission(ADS_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission() != 0 || Wire.requestFrom(ADS_ADDR, (uint8_t)2) != 2) return false;
  value = (uint16_t)Wire.read() << 8;
  value |= (uint16_t)Wire.read();
  return true;
}

// One single-shot conversion of channel 0-3 against GND.
// Range is +/-4.096 V because the divider can reach the 3.3 V supply
// (the +/-2.048 V range would clip a firm press).
bool adsReadMv(uint8_t ch, float &mv) {
  uint16_t cfg = 0x8000                       // start conversion
               | (uint16_t)((4 + ch) << 12)   // AINch vs GND
               | (1 << 9)                     // +/-4.096 V, 0.125 mV per count
               | (1 << 8)                     // single-shot mode
               | (4 << 5)                     // 128 samples per second
               | 3;                           // comparator off
  if (!adsWrite(1, cfg)) return false;
  uint16_t v = 0;
  uint32_t start = millis();
  do {
    delay(1);
    if (!adsRead(1, v) || millis() - start > 50) return false;
  } while (!(v & 0x8000));                    // bit 15 = conversion finished
  if (!adsRead(0, v)) return false;
  mv = (int16_t)v * 0.125f;
  return true;
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  if (SDA_PIN < 0 || SCL_PIN < 0 || PINKY_ADC_PIN < 0) halt("SET the three pins at the top of this sketch, then upload again.");
  if (digitalPinToAnalogChannel(PINKY_ADC_PIN) < 0) halt("PINKY_ADC_PIN is not an ADC pin on this board.");
  Wire.begin(SDA_PIN, SCL_PIN, 400000);
  analogReadResolution(12);
}

void loop() {
  Serial.print("[FSR-DIAG]");
  for (int f = 0; f < 5; f++) {
    float mv = 0;
    bool ok = true;
    if (f < 4) ok = adsReadMv(f, mv);
    else mv = analogReadMilliVolts(PINKY_ADC_PIN);
    if (!ok) { Serial.printf(" | %s: ADS1115 NOT ANSWERING", FINGER[f]); continue; }
    Serial.printf(" | %s: %.0f mV", FINGER[f], mv);
    if (mv > 20) Serial.printf(" (%.1f kohm)", PULLDOWN_OHM * max(0.0f, SUPPLY_MV - mv) / mv / 1000.0f);
    else Serial.print(" (no press)");
  }
  Serial.println();
  delay(200);
}
