# Limitations and Proposed Enhancements

[Back to the main guide](../README.md)

## Current limitations

| Area | Limitation |
|---|---|
| Hardware | Nothing has run on a real board. Pins, wiring and calibration are open ([handover guide](HANDOVER_GUIDE.md)) |
| Test data | All signals are synthetic. The virtual hand is a simple model, not measured from the real one |
| EMG | One channel; it tells contraction from rest, not different gestures |
| Object recognition | Trained on drawn shapes, four classes; needs real photos |
| Grasp retention | Holds the last position; no slip detection and no re-tightening |
| Force | Approximate values; the final force overshoots the target |
| Motors | No current measurement; the L293D may be too weak for a stalled N20 |
| Speed | Control timing on the ESP32-C6 has not been measured |
| Medical use | No clinical test, no certification. Not to be worn |

## Proposed enhancements

**None of these exist in the code, and the project report lists no hardware for them.** They are ideas for later work.

| Proposal | Idea | Needed first |
|---|---|---|
| Bistable mechanical lock | Hold an object without motor power | Mechanical design, an actuator and a way to sense the lock position |
| Heart rate and SpO2 monitoring | Show basic health values of the user | Sensor choice, placement on the body, validation against a reference device |
| Temperature monitoring | Detect a warm motor, or measure skin temperature | Decide which one, then choose the sensor |
| Slip detection | Tighten the grip when force changes suddenly | Recorded force data from real slips |
| Actuator power management | Sleep modes and switching off idle drivers | Current measurements on the real hand |
| More EMG channels | Recognise several gestures | Confirmed electrode wiring and recorded signals |
| Better motor driver with current sensing | Direct stall and overload protection | Measured stall current |

Health sensors would share the I2C bus or need free pins, and pins are already short ([decision sheet](ELECTRONICS_DECISION_SHEET.md)). Any health value shown to a user would need its own validation.
