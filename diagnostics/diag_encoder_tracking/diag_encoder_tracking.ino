/*
 * diag_encoder_tracking - counts the encoder of ONE finger motor.
 * Board: NPG Lite ESP32-C6 (Arduino board "ESP32C6 Dev Module"). Libraries: none.
 * Wiring: modules/encoder_feedback/README.md
 * STATUS: compiles; NOT YET RUN ON HARDWARE.
 *
 * WARNING: ESP32-C6 pins accept 3.3 V only. Measure the encoder outputs first.
 * Turn the output shaft exactly one turn by hand: the tick count printed is the
 * "ticks per output turn" your motor and gearbox really have. Send z to zero it.
 */
const int ENC_A_PIN = -1;   // TODO: N20 wire EN1 (encoder output A)
const int ENC_B_PIN = -1;   // TODO: N20 wire EN2 (encoder output B)

volatile int32_t ticks = 0;
volatile uint32_t badSteps = 0;
volatile uint8_t lastState = 0;
int32_t lastTicks = 0;

void halt(const char *msg) { while (true) { Serial.println(msg); delay(2000); } }

void ARDUINO_ISR_ATTR onEdge() {
  // Index = previous AB (2 bits) + current AB (2 bits); 2 = impossible jump.
  static const DRAM_ATTR int8_t STEP[16] = {0,-1,1,2, 1,0,2,-1, -1,2,0,1, 2,1,-1,0};
  uint8_t now = (digitalRead(ENC_A_PIN) << 1) | digitalRead(ENC_B_PIN);
  int8_t s = STEP[(lastState << 2) | now];
  if (s == 2) badSteps = badSteps + 1;
  else ticks = ticks + s;
  lastState = now;
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  if (ENC_A_PIN < 0 || ENC_B_PIN < 0) halt("SET the two pins at the top of this sketch, then upload again.");
  pinMode(ENC_A_PIN, INPUT_PULLUP);
  pinMode(ENC_B_PIN, INPUT_PULLUP);
  lastState = (digitalRead(ENC_A_PIN) << 1) | digitalRead(ENC_B_PIN);
  attachInterrupt(digitalPinToInterrupt(ENC_A_PIN), onEdge, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENC_B_PIN), onEdge, CHANGE);
  Serial.println("Turn the shaft. Send z to zero the counter.");
}

void loop() {
  delay(200);
  while (Serial.available()) if (Serial.read() == 'z') { ticks = 0; lastTicks = 0; }
  int32_t now = ticks;
  int32_t delta = now - lastTicks;
  lastTicks = now;
  Serial.printf("[ENC-DIAG] ticks %ld | %ld ticks/s | %s | A=%d B=%d | missed steps %lu\n",
                (long)now, (long)delta * 5, delta > 0 ? "FORWARD" : delta < 0 ? "REVERSE" : "STOPPED",
                digitalRead(ENC_A_PIN), digitalRead(ENC_B_PIN), (unsigned long)badSteps);
}
