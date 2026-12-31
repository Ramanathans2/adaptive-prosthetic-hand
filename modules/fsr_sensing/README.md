# Fingertip Force Sensing (5 FSRs)

[Back to the main guide](../../README.md)

Reads how hard each fingertip is pressed. Four force sensors (FSRs) go through the ADS1115 converter over I2C. The ADS1115 has only four inputs, so the fifth sensor (Pinky) uses an ADC pin on the main board.

| Written | Tested on PC | Compiles for ESP32 | Tested on real hardware |
|:---:|:---:|:---:|:---:|
| Interface, simulated driver and real driver | Yes | Yes | **Not yet** |

## 1. Circuit

```mermaid
flowchart LR
    V33["3.3 V rail"] --> F1["FSR Thumb"] --> N1(("node 1")) --> A0["ADS1115 A0"]
    V33 --> F2["FSR Index"] --> N2(("node 2")) --> A1["ADS1115 A1"]
    V33 --> F3["FSR Middle"] --> N3(("node 3")) --> A2["ADS1115 A2"]
    V33 --> F4["FSR Ring"] --> N4(("node 4")) --> A3["ADS1115 A3"]
    V33 --> F5["FSR Pinky"] --> N5(("node 5")) --> ADC["NPG Lite ADC pin (TODO)"]
    N1 --- R1["10 kohm"] --- G["GND"]
    N2 --- R2["10 kohm"] --- G
    N3 --- R3["10 kohm"] --- G
    N4 --- R4["10 kohm"] --- G
    N5 --- R5["10 kohm"] --- G
```

| From | To | GPIO |
|---|---|---|
| ADS1115 `VDD` | 3.3 V rail (never 5 V) | - |
| ADS1115 `GND` and `ADDR` | GND (gives I2C address 0x48) | - |
| ADS1115 `SDA` | NPG Lite SDA | TODO, provisional GPIO23 |
| ADS1115 `SCL` | NPG Lite SCL | TODO, provisional GPIO22 |
| Pinky node | NPG Lite ADC pin | TODO (EQ-3) |

SDA and SCL need pull-up resistors to 3.3 V (about 4.7 kohm). Many ADS1115 modules already have them.

*Conceptual wiring, not yet checked on a bench. TODO = the electronics team must confirm the pin.*

**Parts:** 5x FSR, 5x 10 kohm resistor, 1x ADS1115 module, NPG Lite ESP32-C6

**Arduino libraries to install:** `Wire` (included in the ESP32 board package)

## 2. Code files

| Purpose | File |
|---|---|
| Interface | [hal_ads1115.h](../../src/hal/hal_ads1115.h), [hal_ads1115.c](../../src/hal/hal_ads1115.c) |
| Simulated driver | [mock_ads1115.c](../../src/mock/mock_ads1115.c) |
| Real driver | [esp32_i2c.c](../../src/drivers/esp32_i2c.c), [esp32_adc.c](../../src/drivers/esp32_adc.c) |
| Interface | [hal_adc_direct.h](../../src/hal/hal_adc_direct.h), [hal_adc_direct.c](../../src/hal/hal_adc_direct.c) |
| Simulated driver | [mock_adc_direct.c](../../src/mock/mock_adc_direct.c) |
| PC demo | [fsr_demo.c](examples/fsr_demo.c) |
| Hardware test | [diag_fsr_5channel.ino](../../diagnostics/diag_fsr_5channel/diag_fsr_5channel.ino) |
| PC tests | [test_c_hal_suite.c](../../tests/test_c_hal_suite.c) |

## 3. Test it on your PC (no hardware)

**Synthetic data used:** Three made-up force steps (open hand, light touch, firm grip) for all five fingers, plus a wrong channel number and a broken I2C bus.

```powershell
powershell -ExecutionPolicy Bypass -File tools\build_and_test.ps1 -Part Demos
.\build\host\fsr_demo.exe
```

Real captured output ([fsr_demo.txt](expected_output/fsr_demo.txt)). Negative numbers are error codes that the test expects:

```text
system_config_get_default(&cfg)                      -> 0 (expected)
hal_ads1115_register_driver(mock_ads1115_get_interface()) -> 0 (expected)
hal_adc_direct_register_driver(mock_adc_direct_get_interface()) -> 0 (expected)
hal_ads1115_init(&cfg.ads1115)                       -> 0 (expected)
hal_adc_direct_init(&cfg.direct_adc)                 -> 0 (expected)

SYNTHETIC force steps (contact threshold 150 mV)
step         finger  source           mV  contact
open hand    Thumb   ADS1115        60.0  no
open hand    Index   ADS1115        55.0  no
open hand    Middle  ADS1115        62.0  no
open hand    Ring    ADS1115        58.0  no
open hand    Pinky   direct ADC     50.0  no
light touch  Thumb   ADS1115       400.0  yes
light touch  Index   ADS1115       520.0  yes
light touch  Middle  ADS1115        90.0  no
light touch  Ring    ADS1115        70.0  no
light touch  Pinky   direct ADC     60.0  no
firm grip    Thumb   ADS1115      1500.0  yes
firm grip    Index   ADS1115      1750.0  yes
firm grip    Middle  ADS1115      1600.0  yes
firm grip    Ring    ADS1115      1200.0  yes
firm grip    Pinky   direct ADC    900.0  yes

Fault cases
hal_ads1115_read_channel_mv(4, &mv)                  -> -2 (expected)
hal_ads1115_read_channel_mv(0, &mv)                  -> -8 (expected)
hal_ads1115_read_channel_mv(0, &mv)                  -> 0 (expected)
hal_ads1115_deinit()                                 -> 0 (expected)
hal_adc_direct_deinit()                              -> 0 (expected)
DEMO RESULT: OK
```

## 4. Test it on the real hardware

1. Wire the circuit above with the power off.
2. Open the hardware test sketch, replace each `-1` pin with your confirmed pin, and upload it. Full steps: [diagnostics/README.md](../../diagnostics/README.md).
3. Open the Serial Monitor at 115200 baud.

**What you should see:** Each line shows five voltages. With no press a finger reads near 0 mV; pressing makes its voltage rise and its resistance fall. `ADS1115 NOT ANSWERING` means a wiring, address or pull-up problem.

*This is the designed behaviour. No hardware run has been recorded yet.*

## 5. In the complete hand

Force conversion and contact detection are in [fsr_sensors.c](../../src/grip/fsr_sensors.c), and over-grip protection in [grip_force.c](../../src/grip/grip_force.c). The `contact` column in the demo above is a simple comparison inside the demo.

**Left for the hardware team:** Confirm the pins and measure the no-load and known-weight voltages. The software assumes a straight line between them; a real FSR is curved, so readings between these points are approximate. See the [handover guide](../../docs/HANDOVER_GUIDE.md).
