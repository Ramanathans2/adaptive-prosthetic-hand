/*
 * diag_emergency_stop - checks the emergency-stop switch input.
 * Board: NPG Lite ESP32-C6 (Arduino board "ESP32C6 Dev Module"). Libraries: none.
 * Wiring: modules/emergency_stop/README.md
 * STATUS: compiles; NOT YET RUN ON HARDWARE.
 *
 * Uses a NORMALLY CLOSED switch between the pin and GND. Pressing it, or a
 * broken wire, opens the circuit and reads as STOP (fail-safe).
 * This tests the input only. It does not cut motor power: a real E-stop must
 * also break the motor supply in hardware.
 */
const int ESTOP_PIN = -1;   // TODO: electronics team

volatile bool stopped = true;    // start in the safe state
bool lastPrinted = false;

void halt(const char *msg) { while (true) { Serial.println(msg); delay(2000); } }

void ARDUINO_ISR_ATTR onOpen() { stopped = true; }

void setup() {
  Serial.begin(115200);
  delay(1000);
  if (ESTOP_PIN < 0) halt("SET ESTOP_PIN at the top of this sketch, then upload again.");
  pinMode(ESTOP_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(ESTOP_PIN), onOpen, RISING);
  Serial.println("Starts in STOP. Send r to reset once the switch is released.");
}

void loop() {
  bool open = digitalRead(ESTOP_PIN) == HIGH;
  if (open) stopped = true;
  while (Serial.available()) {
    if (Serial.read() != 'r') continue;
    if (open) Serial.println("[ESTOP-DIAG] reset refused: switch is still pressed or a wire is broken");
    else stopped = false;
  }
  if (stopped != lastPrinted) {
    lastPrinted = stopped;
    Serial.println(stopped ? "[ESTOP-DIAG] STOP latched" : "[ESTOP-DIAG] READY (motion allowed)");
  }
  delay(10);
}
