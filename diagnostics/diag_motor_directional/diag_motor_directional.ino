/*
 * diag_motor_directional - runs ONE finger motor: forward, brake, reverse, coast.
 * Board: NPG Lite ESP32-C6 (Arduino board "ESP32C6 Dev Module"). Libraries: none.
 * Wiring: modules/motor_control/HARDWARE_CONNECTIONS.md
 * STATUS: compiles; NOT YET RUN ON HARDWARE.
 *
 * SAFETY: use a current-limited bench supply for the motor rail, not the battery.
 * The motor moves only after you send g. Send any other character to stop.
 * Fit a 10 kohm pull-down on the L293D enable pin so it stays off during reset.
 *
 * One finger at a time: test it, move the three wires, test the next.
 */
const int IN1_PIN = -1;   // TODO: to L293D input 1A (pin 2) or 3A (pin 10)
const int IN2_PIN = -1;   // TODO: to L293D input 2A (pin 7) or 4A (pin 15)
const int EN_PIN  = -1;   // TODO: to L293D enable 1,2EN (pin 1) or 3,4EN (pin 9)

const uint32_t PWM_HZ = 20000;   // provisional, see docs/ELECTRONICS_DECISION_SHEET.md D-3
const uint8_t TEST_DUTY = 128;   // 50 % for the first test (0-255)

void halt(const char *msg) { while (true) { Serial.println(msg); delay(2000); } }

void drive(const char *name, int in1, int in2, uint8_t duty) {
  ledcWrite(EN_PIN, 0);            // never change direction while driving
  digitalWrite(IN1_PIN, in1);
  digitalWrite(IN2_PIN, in2);
  ledcWrite(EN_PIN, duty);
  Serial.printf("[MOTOR-DIAG] %s (IN1=%d IN2=%d duty=%d)\n", name, in1, in2, duty);
}

// Waits, but returns false at once if the user sends anything.
bool waitOrStop(uint32_t ms) {
  for (uint32_t start = millis(); millis() - start < ms; delay(5))
    if (Serial.available()) return false;
  return true;
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  if (IN1_PIN < 0 || IN2_PIN < 0 || EN_PIN < 0) halt("SET the three pins at the top of this sketch, then upload again.");
  pinMode(IN1_PIN, OUTPUT); digitalWrite(IN1_PIN, LOW);
  pinMode(IN2_PIN, OUTPUT); digitalWrite(IN2_PIN, LOW);
  if (!ledcAttach(EN_PIN, PWM_HZ, 8)) halt("PWM could not start on EN_PIN. Choose another pin.");
  ledcWrite(EN_PIN, 0);
  Serial.println("Motor is OFF. Send g to run the test once.");
}

void loop() {
  if (!Serial.available()) return;
  char c = Serial.read();
  delay(20);
  while (Serial.available()) Serial.read();   // drop the line ending
  if (c != 'g') return;
  bool finished = true;
  drive("FORWARD", HIGH, LOW, TEST_DUTY);  finished = waitOrStop(2000);
  if (finished) { drive("BRAKE", HIGH, HIGH, 255);          finished = waitOrStop(1000); }
  if (finished) { drive("REVERSE", LOW, HIGH, TEST_DUTY);   finished = waitOrStop(2000); }
  drive("COAST", LOW, LOW, 0);
  while (Serial.available()) Serial.read();
  Serial.println(finished ? "Test finished. Motor is OFF. Send g to repeat." : "STOPPED by user. Send g to repeat.");
}
