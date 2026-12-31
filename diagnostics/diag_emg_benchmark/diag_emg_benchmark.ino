/*
 * diag_emg_benchmark - does the EMG input see muscle activity?
 * Board: NPG Lite ESP32-C6 (Arduino board "ESP32C6 Dev Module"). Libraries: none.
 * Wiring: modules/emg_processing/HARDWARE_CONNECTIONS.md
 * STATUS: compiles; NOT YET RUN ON HARDWARE.
 *
 * SAFETY: with electrodes on a person, run from battery only. If you need the
 * Serial Monitor, use a laptop that is UNPLUGGED from its charger.
 *
 * This is a simple mean/RMS check, not the filter pipeline in src/emg/.
 */
const int EMG_PIN = -1;                 // TODO: ADC-capable pin of the EMG output (electronics team)

const uint32_t SAMPLE_PERIOD_US = 1000; // 1000 samples per second
const int BLOCK = 100;                  // one printed line per 100 ms
const int BASELINE_BLOCKS = 20;         // first 2 s: keep the muscle relaxed

uint32_t nextSampleUs;
int blockNo = 0;
float baseline = 0;

void halt(const char *msg) { while (true) { Serial.println(msg); delay(2000); } }

void setup() {
  Serial.begin(115200);
  delay(1000);
  if (EMG_PIN < 0) halt("SET EMG_PIN at the top of this sketch, then upload again.");
  if (digitalPinToAnalogChannel(EMG_PIN) < 0) halt("EMG_PIN is not an ADC pin on this board.");
  analogReadResolution(12);
  Serial.println("Relax the muscle for 2 seconds...");
  nextSampleUs = micros();
}

void loop() {
  float sum = 0, sumSq = 0;
  int lo = 100000, hi = 0, late = 0;
  for (int i = 0; i < BLOCK; i++) {
    while ((int32_t)(micros() - nextSampleUs) < 0) { }
    if ((int32_t)(micros() - nextSampleUs) > (int32_t)SAMPLE_PERIOD_US) { late++; nextSampleUs = micros(); }
    nextSampleUs += SAMPLE_PERIOD_US;
    int mv = analogReadMilliVolts(EMG_PIN);
    sum += mv; sumSq += (float)mv * mv;
    lo = min(lo, mv); hi = max(hi, mv);
  }
  float mean = sum / BLOCK;
  float rms = sqrtf(max(0.0f, sumSq / BLOCK - mean * mean));   // activity around the mean

  if (blockNo < BASELINE_BLOCKS) {
    baseline += rms / BASELINE_BLOCKS;
    if (++blockNo == BASELINE_BLOCKS) Serial.printf("Baseline RMS %.1f mV. Now contract the muscle.\n", baseline);
    return;
  }
  Serial.printf("[EMG-DIAG] mean %.0f mV | min %d | max %d | RMS %.1f mV | %.1fx baseline | late %d\n",
                mean, lo, hi, rms, baseline > 0 ? rms / baseline : 0.0f, late);
}
