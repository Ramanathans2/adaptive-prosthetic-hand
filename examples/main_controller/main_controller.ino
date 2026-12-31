/*
 * main_controller - the complete program of the hand.
 * Board: NPG Lite ESP32-C6 (Arduino board "ESP32C6 Dev Module").
 * Settings and pins: hardware_config.h (second tab).
 *
 * Starts in SIMULATION: a virtual hand, no wiring needed. Open the Serial Monitor
 * at 115200 baud. Commands: c close, o open, s STOP, r reset, k calibrate EMG, h help.
 *
 * STATUS: simulation mode tested on a PC and in an ESP32 emulator.
 * Real hardware NOT TESTED YET.
 */
#include <AdaptiveHand.h>
#include "hardware_config.h"

static hand_app_t app;
static hand_app_config_t cfg;
static bool running = false;
#if CONF_SIMULATION_MODE
static virtual_hand_t hand;
#endif

#if !CONF_SIMULATION_MODE
static float batteryMillivolts() {
  float mv = 0;
  return esp32_adc_read_mv(CONF_BATTERY_MONITOR_ADC_PIN, &mv) == HAL_OK ? mv * CONF_BATTERY_DIVIDER_RATIO : 0;
}

#endif

static void loadSettings() {
  hand_app_default_config(&cfg);
  cfg.sys.emg.sampling_rate_hz = CONF_EMG_SAMPLING_FREQ_HZ;
  cfg.sys.emg.mode = CONF_EMG_SIGNAL_TYPE ? EMG_MODE_CONDITIONED_ENVELOPE : EMG_MODE_RAW_DIFFERENTIAL;
  cfg.mains_hz = CONF_EMG_NOTCH_FREQ_HZ;
  cfg.activation.min_delta = CONF_EMG_MIN_RISE_MV;
  cfg.sys.ads1115.i2c_address = CONF_ADS1115_I2C_ADDR;
  cfg.sys.safety.battery_low_voltage_cutoff_mv = CONF_BATTERY_LOW_VOLTAGE_MV;
  cfg.sys.servo.min_pulse_us = CONF_SERVO_MIN_PULSE_US;
  cfg.sys.servo.max_pulse_us = CONF_SERVO_MAX_PULSE_US;
  for (int f = 0; f < FINGER_COUNT; f++) {
    cfg.sys.fsr_calibration[f].min_voltage_mv = CONF_FSR_NO_LOAD_MV;
    cfg.sys.fsr_calibration[f].max_voltage_mv = CONF_FSR_RATED_MV;
    cfg.sys.fsr_calibration[f].rated_force_n = CONF_FSR_RATED_FORCE_N;
    cfg.sys.fsr_calibration[f].max_safe_force_n = CONF_MAX_GRIP_FORCE_N;
    cfg.sys.motors[f].pwm_frequency_hz = CONF_MOTOR_USE_PCA9685 ? 1000 : CONF_MOTOR_PWM_FREQ_HZ;
    cfg.sys.encoders[f].counts_per_revolution = CONF_ENCODER_CPR;
    cfg.sys.encoders[f].gear_ratio = CONF_MOTOR_GEAR_RATIO;
    cfg.finger[f].travel_ticks = CONF_FINGER_TRAVEL_TICKS;
    cfg.finger[f].timeout_ms = CONF_FINGER_TIMEOUT_MS;
  }
}

#if !CONF_SIMULATION_MODE
static void useRealHardware() {
  const esp32_motor_pins_t motor[FINGER_COUNT] = {
    {CONF_MOTOR_0_DIR_IN1_PIN, CONF_MOTOR_0_DIR_IN2_PIN, CONF_MOTOR_0_PWM_EN_PIN},
    {CONF_MOTOR_1_DIR_IN1_PIN, CONF_MOTOR_1_DIR_IN2_PIN, CONF_MOTOR_1_PWM_EN_PIN},
    {CONF_MOTOR_2_DIR_IN1_PIN, CONF_MOTOR_2_DIR_IN2_PIN, CONF_MOTOR_2_PWM_EN_PIN},
    {CONF_MOTOR_3_DIR_IN1_PIN, CONF_MOTOR_3_DIR_IN2_PIN, CONF_MOTOR_3_PWM_EN_PIN},
    {CONF_MOTOR_4_DIR_IN1_PIN, CONF_MOTOR_4_DIR_IN2_PIN, CONF_MOTOR_4_PWM_EN_PIN}};
  const esp32_encoder_pins_t enc[FINGER_COUNT] = {
    {CONF_ENCODER_0_EN1_PIN, CONF_ENCODER_0_EN2_PIN}, {CONF_ENCODER_1_EN1_PIN, CONF_ENCODER_1_EN2_PIN},
    {CONF_ENCODER_2_EN1_PIN, CONF_ENCODER_2_EN2_PIN}, {CONF_ENCODER_3_EN1_PIN, CONF_ENCODER_3_EN2_PIN},
    {CONF_ENCODER_4_EN1_PIN, CONF_ENCODER_4_EN2_PIN}};
  bool i2c = CONF_ADS1115_I2C_SDA_PIN >= 0 && CONF_ADS1115_I2C_SCL_PIN >= 0;

  esp32_i2c_configure(CONF_ADS1115_I2C_SDA_PIN, CONF_ADS1115_I2C_SCL_PIN, CONF_ADS1115_I2C_FREQ_HZ);
  if (CONF_MOTOR_USE_PCA9685) esp32_motor_configure_pca9685(CONF_PCA9685_I2C_ADDR);
  else esp32_motor_configure_gpio(motor);
  esp32_encoder_configure(enc);
  esp32_emg_configure(CONF_EMG_INPUT_PIN);
  esp32_adc_direct_configure(CONF_FSR_PIN_PINKY_DIRECT_ADC);
  esp32_servo_configure(CONF_SERVO_PWM_PIN);
  esp32_comm_configure(CONF_COMM_NPG_TX_PIN, CONF_COMM_NPG_RX_PIN);
  esp32_safety_configure(CONF_ESTOP_PIN);

  hal_motor_register_driver(esp32_motor_get_interface());
  hal_encoder_register_driver(esp32_encoder_get_interface());
  hal_emg_register_driver(esp32_emg_get_interface());
  hal_ads1115_register_driver(esp32_ads1115_get_interface());
  hal_adc_direct_register_driver(esp32_adc_direct_get_interface());
  hal_servo_register_driver(esp32_servo_get_interface());
  hal_comm_register_driver(esp32_comm_get_interface());
  hal_safety_register_driver(esp32_safety_get_interface());

  // A part without pins is switched off, so the hand can be connected step by step.
  int fingers = 0;
  for (int f = 0; f < FINGER_COUNT; f++) {
    cfg.finger_enabled[f] = CONF_MOTOR_USE_PCA9685 ? (i2c && f < CONF_PCA9685_FINGERS)
                                                  : (motor[f].in1 >= 0 && motor[f].in2 >= 0 && motor[f].en >= 0);
    cfg.finger[f].has_encoder = enc[f].a >= 0 && enc[f].b >= 0;
    cfg.fsr_enabled[f] = f == FINGER_PINKY ? CONF_FSR_PIN_PINKY_DIRECT_ADC >= 0 : i2c;
    fingers += cfg.finger_enabled[f];
  }
  cfg.emg_enabled = CONF_EMG_INPUT_PIN >= 0;
  cfg.emg_queued = true;
  cfg.servo_enabled = CONF_SERVO_PWM_PIN >= 0;
  cfg.camera_enabled = CONF_COMM_NPG_RX_PIN >= 0;
  cfg.read_battery_mv = CONF_BATTERY_MONITOR_ADC_PIN >= 0 ? batteryMillivolts : NULL;

  Serial.printf("Connected: %d finger motors | EMG %s | servo %s | camera %s | battery %s\n", fingers,
                cfg.emg_enabled ? "yes" : "no", cfg.servo_enabled ? "yes" : "no",
                cfg.camera_enabled ? "yes" : "no", cfg.read_battery_mv ? "yes" : "no");
  if (fingers == 0) Serial.println("NOTE: no motor pins are set in hardware_config.h.");
  if (CONF_ESTOP_PIN < 0) Serial.println("WARNING: no emergency switch configured. Bench tests only!");
}

#endif

void setup() {
  Serial.setTxBufferSize(1024);   // printing must not hold up the control loop
  Serial.begin(115200);
  loadSettings();
#if !CONF_SIMULATION_MODE && CONF_MOTOR_USE_PCA9685
  // The PCA9685 keeps driving when the ESP32 restarts: switch all its outputs off first.
  esp32_i2c_configure(CONF_ADS1115_I2C_SDA_PIN, CONF_ADS1115_I2C_SCL_PIN, CONF_ADS1115_I2C_FREQ_HZ);
  esp32_motor_configure_pca9685(CONF_PCA9685_I2C_ADDR);
  hal_motor_register_driver(esp32_motor_get_interface());
  hal_motor_init(0, &cfg.sys.motors[0]);
#endif
  delay(1000);
#if CONF_SIMULATION_MODE
  Serial.println("\nADAPTIVE HAND - SIMULATION MODE (virtual hand, synthetic data, no pins used)");
  virtual_hand_init(&hand, &cfg);
#else
  Serial.println("\nADAPTIVE HAND - REAL HARDWARE");
  useRealHardware();
#endif
  hal_status_t res = hand_app_init(&app, &cfg);
  running = res == HAL_OK;
  if (!running) { Serial.printf("START FAILED: %s (error %d). Check wiring and hardware_config.h.\n", app.failed_part, res); return; }
  Serial.println("Relax the muscle: calibrating. Commands: c o s r k h");
  enableLoopWDT();   // restarts the board (motors off) if the program ever hangs
}

static void printStatus() {
  Serial.printf("%-11s EMG %.0f mV%s | pos", hand_state_name(app.state), app.envelope, app.muscle.active ? " ACTIVE" : "");
  for (int f = 0; f < FINGER_COUNT; f++) Serial.printf(" %ld", (long)app.finger[f].position);
  Serial.print(" | N");
  for (int f = 0; f < FINGER_COUNT; f++) Serial.printf(" %.1f", app.fsr.reading[f].force_n);
  Serial.printf(" | sees %s %u%%", vision_class_name(app.vision.object), app.vision.confidence_percent);
  if (app.safety.warnings & SAFETY_WARN_CAMERA_LOST) Serial.print(" | no camera");
  if (app.safety.warnings & SAFETY_WARN_EMG_LOST) Serial.print(" | NO EMG");
  if (app.state == HAND_FAULT) Serial.printf(" | FAULT: %s", hand_fault_name(app.safety.fault));
  for (int f = 0; f < FINGER_COUNT; f++) {
    if (app.finger[f].state == FINGER_STATE_FAULT_DIRECTION) Serial.printf(" | finger %d: swap encoder A/B or motor wires", f);
    if (app.finger[f].state == FINGER_STATE_FAULT_STALL) Serial.printf(" | finger %d: blocked", f);
    if (app.finger[f].state == FINGER_STATE_FAULT_IO) Serial.printf(" | finger %d: driver not answering", f);
  }
  Serial.println();
}

static void readCommands(uint32_t now) {
  while (Serial.available()) {
    hal_status_t res = HAL_OK;
    switch (Serial.read()) {
      case 'c': res = hand_app_command(&app, HAND_CMD_CLOSE, now); break;
      case 'o': res = hand_app_command(&app, HAND_CMD_OPEN, now); break;
      case 's': res = hand_app_command(&app, HAND_CMD_STOP, now); break;
      case 'r': res = hand_app_command(&app, HAND_CMD_RESET, now); break;
      case 'k': res = hand_app_command(&app, HAND_CMD_CALIBRATE, now); break;
      case 'h': Serial.println("c close | o open | s STOP | r reset after stop | k calibrate EMG"); break;
      default: continue;
    }
    if (res != HAL_OK) Serial.printf("Not possible now (error %d)\n", res);
  }
}

void loop() {
  static uint32_t next = 0, lastPrint = 0, slowest = 0;
  static int lastState = -1;
  if (!running) { delay(1000); return; }
  uint32_t now = millis();
  if (next == 0) next = now;
  if ((int32_t)(now - next) < 0) { delay(1); return; }
  next += HAND_APP_TICK_MS;
  if ((int32_t)(now - next) > 100) next = now + HAND_APP_TICK_MS;   // after a long pause: do not rush to catch up

  uint32_t t0 = micros();
#if CONF_SIMULATION_MODE
  static uint32_t simTime = 0;
  now = simTime;
  simTime += HAND_APP_TICK_MS;
  const char *event = virtual_hand_scenario(&hand, &app, now);
  if (event) Serial.printf(">> %s\n", event);
#endif
  readCommands(now);
  hand_app_step(&app, now);
#if CONF_SIMULATION_MODE
  virtual_hand_step(&hand, HAND_APP_TICK_MS / 1000.0f);
#endif
  uint32_t used = micros() - t0;
  if (used > slowest) slowest = used;

  if ((int)app.state != lastState || now - lastPrint >= 1000) {
    lastState = (int)app.state;
    lastPrint = now;
    printStatus();
    if (slowest > HAND_APP_TICK_MS * 1000) Serial.printf("WARNING: control step took %lu us (limit %u)\n", (unsigned long)slowest, HAND_APP_TICK_MS * 1000);
    slowest = 0;
  }
}
