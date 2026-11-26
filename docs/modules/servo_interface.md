# MG90S Auxiliary Servo Interface Specification

**Module ID:** `MOD-01` (Subsystem F)  
**Header:** `include/hal/hal_servo.h`  
**Mock Header:** `include/mock/mock_servo.h`  

---

## 1. Functional Purpose
Wraps and preserves completed servo angle control functionality for the MG90S auxiliary servo.
Enforces safe mechanical travel limits (e.g. $15^\circ$ to $165^\circ$) to prevent linkage binding and gearbox stripping.

---

## 2. Core API Functions
- `hal_status_t hal_servo_init(const servo_config_t *config)`: Sets min/max travel limits and pulse timing ($500\text{ }\mu\text{s} - 2500\text{ }\mu\text{s}$ at 50 Hz).
- `hal_status_t hal_servo_set_angle(float angle_deg)`: Commands target angle with limit validation.
- `hal_status_t hal_servo_get_angle(float *out_angle_deg)`: Returns current position.
- `hal_status_t hal_servo_set_pulse_us(uint16_t pulse_us)`: Low-level pulse command.
- `hal_status_t hal_servo_deinit(void)`: Releases PWM channel.

---

## 3. Mock Adapter Features
- Tracks commanded angle and converts to microsecond pulse widths.
- Rejects commands outside configured travel limits.
- Supports position following simulation.

---

## 4. Test Verification
Tested in `tests/test_hal_servo.py`:
- Nominal angle commands ($45^\circ, 90^\circ$).
- Pulse width mapping ($1000\text{ }\mu\text{s}, 1500\text{ }\mu\text{s}$).
- Rejection of out-of-limit angles ($5^\circ, 175^\circ, -10^\circ$).
Result: **100% Pass**.
