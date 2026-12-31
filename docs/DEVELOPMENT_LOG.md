# Development Log

[Back to the main guide](../README.md)

This log follows the Git history. Dates are the original commit dates, and you can check them with `git log --reverse`.

| Date | Commit | Milestone | Evidence |
|---|---|---|---|
| 2026-11-25 | `98a5b79` | Project started: specification, architecture, task tracker | documents |
| 2026-11-25 | `9159224` | Requirements corrected; confirmed and unconfirmed hardware separated | documents |
| 2026-11-25 | `bf87d94` | Hardware reference taken from the project report | [HARDWARE_REFERENCE.md](HARDWARE_REFERENCE.md) |
| 2026-11-26 | `869a40d` | Hardware interfaces, simulated drivers, configuration | compiled for both boards |
| 2026-11-26 | `a958ab9` | C tests for that foundation, with defects fixed | [audit](PHASE_1_VERIFICATION_AUDIT.md) |
| 2026-11-26 | `390f8d5` | Motor control tests, demos and documentation | 124 checks |
| 2026-12-31 | `681837b` | EMG acquisition and filtering | 311 checks |
| 2026-12-31 | `3d9fde2` | Guide, circuit and demo for each part; nine hardware test sketches | sketches compile |
| 2026-12-31 | `297e3d2` | Hand logic, object recognition, virtual hand, ESP32 drivers, firmware, handover guide | [1018 checks](TEST_RESULTS.md) |
| 2026-12-31 | later commits | Repository review: records restored, status updated, control and safety documented | `git log 297e3d2..` |

## Notes on the dates

- There are no commits between 27 November and 30 December 2026.
- A commit date shows when work was saved to Git, not how long it took. The EMG stage, for example, was committed on 31 December, while its handoff note is dated 26 November.

## Decisions along the way

| Decision | Reason | Record |
|---|---|---|
| Hide hardware behind interfaces | software could be tested before the circuits existed | [ARCHITECTURE.md](ARCHITECTURE.md) |
| Use native ESP-IDF drivers | access to all motor, timer and ADC functions | [ADR-001](decisions/ADR-001-esp-idf-target-framework.md) |
| Deliver as an Arduino library | one ZIP to install, one file with all pins | [ADR-002](decisions/ADR-002-arduino-library-packaging.md) |
| Leave unknown pins at -1 | nothing is driven on a guessed pin | [decision sheet](ELECTRONICS_DECISION_SHEET.md) |

## Next entries

Add a row for each hardware test, with the date, the board, the result and the saved Serial Monitor output.
