# 5-Channel Motor Driver Interface Specification

**Module ID:** `MOD-01` (Subsystem D)  
**Header:** `include/hal/hal_motor.h`  
**Mock Header:** `include/mock/mock_motor.h`  

---

## 1. Functional Purpose
Controls five independent DC motor actuator channels using three dual H-bridge L293D ICs:
- Channel 0: Thumb Motor
- Channel 1: Index Motor
- Channel 2: Middle Motor
- Channel 3: Ring Motor
- Channel 4: Pinky Motor
*(L293D Channel 6 is held disabled in hardware).*

---

## 2. Operating Modes & API
- **Directions:**
  - `MOTOR_DIR_COAST`: High-impedance freewheeling.
  - `MOTOR_DIR_FORWARD`: IN1=1, IN2=0.
  - `MOTOR_DIR_REVERSE`: IN1=0, IN2=1.
  - `MOTOR_DIR_BRAKE`: IN1=1, IN2=1 (Active dynamic braking).
- **Core Functions:**
  - `hal_status_t hal_motor_init(uint8_t channel, const motor_channel_config_t *config)`
  - `hal_status_t hal_motor_set_direction(uint8_t channel, motor_direction_t direction)`
  - `hal_status_t hal_motor_set_pwm(uint8_t channel, uint8_t duty_cycle)`
  - `hal_status_t hal_motor_set_speed(uint8_t channel, motor_direction_t direction, uint8_t duty)`
  - `hal_status_t hal_motor_stop(uint8_t channel, bool active_brake)`
  - `hal_status_t hal_motor_stop_all(bool active_brake)`
  - `hal_status_t hal_motor_get_status(uint8_t channel, motor_status_t *out_status)`

---

## 3. Mock Adapter Features
- Tracks commanded direction and PWM duty cycle.
- Calculates virtual speed (RPM) and angular displacement.
- Injects simulated current draw and stall detection flag (`mock_motor_inject_stall()`).

---

## 4. Test Verification
Tested in `tests/test_hal_motor.py`:
- 5-channel independent forward and reverse driving.
- Stall condition detection under load.
- Preemptive `stop_all` broadcast across all channels.
- Rejection of invalid duty cycle (>255) and invalid channels.
Result: **100% Pass**.
