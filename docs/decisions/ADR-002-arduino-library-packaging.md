# ADR-002: Deliver the firmware as an Arduino library with ESP-IDF drivers

| | |
|---|---|
| **Status** | ACCEPTED (2026-12-31) |
| **Changes** | [ADR-001](ADR-001-esp-idf-target-framework.md): rule 3 (drivers outside `src/`) and the separate `firmware/esp32c6/` project |

## Decision

The repository root is an Arduino library. The drivers in `src/drivers/` still use native ESP-IDF APIs, as ADR-001 requires, but they are built by the Arduino ESP32 core 3.3.12, which contains ESP-IDF.

## Reasons

- The team that connects the hardware needs one ZIP and one Upload button, not a second toolchain.
- Arduino only compiles library code that is inside `src/`, so the drivers must be there.

## Consequences

- Every driver file is wrapped in `#ifdef ESP_PLATFORM`, so PC builds still see no ESP-IDF code.
- `src/hal/` stays free of ESP-IDF types, and pins still come only from `hardware_config.h`.
- PWM uses LEDC (option P1): five motors and the servo use all six channels. With a PCA9685 only the servo uses LEDC.
- Encoders use GPIO interrupts, because five encoders do not fit the pulse-counter units. Missed counts at full motor speed must be checked on the real hand.
- EMG is sampled by an `esp_timer` callback, not by ADC DMA. Timing jitter must be measured on the real board.
