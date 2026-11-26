# Safety & Fault Supervision Interface Specification

**Module ID:** `MOD-01` (Subsystem I)  
**Header:** `include/hal/hal_safety.h`  
**Mock Header:** `include/mock/mock_safety.h`  

---

## 1. Functional Purpose
Provides deterministic, high-priority safety supervision:
- Emergency stop latching and recovery.
- Immediate motor-stop requests (preempts PWM and commands active dynamic braking).
- Fault reporting, latching, and clearing.

> [!IMPORTANT]
> Software safety interfaces do NOT substitute for a physical emergency power-cut circuit or mechanical disconnect.

---

## 2. Core API Functions
- `hal_status_t hal_safety_init(void)`: Initializes safety state to `NORMAL`.
- `hal_status_t hal_safety_trigger_estop(fault_code_t reason)`: Latches emergency stop.
- `hal_status_t hal_safety_reset_estop(void)`: Recovers to `NORMAL` if fault condition cleared.
- `bool hal_safety_is_estop_active(void)`: Preemptive safety interlock query.
- `hal_status_t hal_safety_report_fault(fault_code_t code)`: Reports non-critical or critical faults.
- `hal_status_t hal_safety_clear_fault(fault_code_t code)`: Clears specific latched fault.
- `hal_status_t hal_safety_get_status(safety_status_t *out_status, fault_code_t *out_active_fault)`
- `hal_status_t hal_safety_request_motor_stop(void)`: Broadcasts immediate actuator shutdown.

---

## 3. Mock Adapter Features
- `mock_safety_inject_fault(fault_code_t fault)`: Injects over-grip, stall, comm timeout, or hardware E-stop.
- `mock_safety_was_motor_stop_requested()`: Verifies motor kill broadcast.

---

## 4. Test Verification
Tested in `tests/test_hal_safety.py`:
- E-Stop trigger, latching, and safe reset lifecycle.
- Over-grip fault automatic escalation to emergency stop.
- Non-critical warning reporting and clearing without tripping E-stop.
Result: **100% Pass**.
