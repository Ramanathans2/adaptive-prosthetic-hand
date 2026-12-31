/*
 * diag_servo_sweep - slowly sweeps the MG90S servo inside safe limits.
 * Board: NPG Lite ESP32-C6 (Arduino board "ESP32C6 Dev Module"). Libraries: none.
 * Wiring: modules/servo_control/README.md
 * STATUS: compiles; NOT YET RUN ON HARDWARE.
 *
 * SAFETY: power the servo from the 5 V rail, never from a GPIO.
 * Start with the narrow 60-120 degree range. Widen it in small steps, and stop
 * if the servo buzzes or the linkage binds. The project limit is 15-165.
 */
const int SERVO_PIN = -1;        // TODO: electronics team

const int MIN_ANGLE = 60;
const int MAX_ANGLE = 120;
const int MIN_PULSE_US = 500;    // 0 degrees   (calibrate for your servo)
const int MAX_PULSE_US = 2500;   // 180 degrees (calibrate for your servo)

void halt(const char *msg) { while (true) { Serial.println(msg); delay(2000); } }

void moveTo(int angle) {
  int pulse = map(angle, 0, 180, MIN_PULSE_US, MAX_PULSE_US);
  ledcWrite(SERVO_PIN, (uint32_t)pulse * 16384 / 20000);   // 14-bit duty, 20 ms period
  if (angle % 10 == 0) Serial.printf("[SERVO-DIAG] %d deg, %d us\n", angle, pulse);
  delay(20);
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  if (SERVO_PIN < 0) halt("SET SERVO_PIN at the top of this sketch, then upload again.");
  if (!ledcAttach(SERVO_PIN, 50, 14)) halt("PWM could not start on SERVO_PIN. Choose another pin.");
  Serial.println("Servo is idle. Send g for one sweep.");
}

void loop() {
  if (!Serial.available() || Serial.read() != 'g') return;
  for (int a = 90; a <= MAX_ANGLE; a++) moveTo(a);
  for (int a = MAX_ANGLE; a >= MIN_ANGLE; a--) moveTo(a);
  for (int a = MIN_ANGLE; a <= 90; a++) moveTo(a);
  Serial.println("Sweep finished at 90 deg. Send g to repeat.");
}
