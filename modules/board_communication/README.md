# Board-to-Board Communication (UART)

[Back to the main guide](../../README.md)

Carries bytes between the main board (NPG Lite ESP32-C6) and the camera board (ESP32-CAM).

| Written | Tested on PC | Compiles for ESP32 | Tested on real hardware |
|:---:|:---:|:---:|:---:|
| Interface, simulated driver and real driver | Yes | Yes | **Not yet** |

## 1. Circuit

```mermaid
flowchart LR
    subgraph C6["NPG Lite ESP32-C6 (3.3 V logic)"]
        TX["TX (TODO, provisional GPIO16)"]
        RX["RX (TODO, provisional GPIO17)"]
        G1["GND"]
    end
    subgraph CAM["ESP32-CAM (3.3 V logic)"]
        URX["U0R (GPIO3)"]
        UTX["U0T (GPIO1)"]
        G2["GND"]
    end
    TX --> URX
    UTX --> RX
    G1 --- G2
```

TX always goes to the other board's RX, and both boards must share GND.

**Pin conflict to settle:** GPIO16/17 are also UART0 of the ESP32-C6, normally used for programming and logs ([decision sheet, item 1.6](../../docs/ELECTRONICS_DECISION_SHEET.md)). Likewise `U0R`/`U0T` are the camera's programming pins, so disconnect the programmer before connecting the boards.

*Conceptual wiring, not yet checked on a bench. TODO = the electronics team must confirm the pin.*

**Parts:** NPG Lite ESP32-C6, ESP32-CAM, 3 wires

**Arduino libraries to install:** None

## 2. Code files

| Purpose | File |
|---|---|
| Interface | [hal_comm.h](../../src/hal/hal_comm.h), [hal_comm.c](../../src/hal/hal_comm.c) |
| Simulated driver | [mock_comm.c](../../src/mock/mock_comm.c) |
| Real driver | [esp32_io.c](../../src/drivers/esp32_io.c) |
| PC demo | [comm_demo.c](examples/comm_demo.c) |
| Hardware test | [diag_interboard_comm_main.ino](../../diagnostics/diag_interboard_comm_main/diag_interboard_comm_main.ino) |
| Hardware test | [diag_interboard_comm_cam.ino](../../diagnostics/diag_interboard_comm_cam/diag_interboard_comm_cam.ino) |
| PC tests | [test_c_hal_suite.c](../../tests/test_c_hal_suite.c) |

## 3. Test it on your PC (no hardware)

**Synthetic data used:** `PING` sent, `PONG` received, then a silent link and a corrupted byte.

```powershell
powershell -ExecutionPolicy Bypass -File tools\build_and_test.ps1 -Part Demos
.\build\host\comm_demo.exe
```

Real captured output ([comm_demo.txt](expected_output/comm_demo.txt)). Negative numbers are error codes that the test expects:

```text
system_config_get_default(&cfg)                      -> 0 (expected)
hal_comm_register_driver(mock_comm_get_interface())  -> 0 (expected)
hal_comm_init(&cfg.comm)                             -> 0 (expected)

main board -> camera board
hal_comm_send_bytes(PING, sizeof PING, &n)           -> 0 (expected)
on the wire: PING (4 bytes)

camera board -> main board
hal_comm_read_bytes(buf, sizeof buf, &n, 100)        -> 0 (expected)
received: PONG (4 bytes)

Link faults
hal_comm_read_bytes(buf, sizeof buf, &n, 100)        -> -5 (expected)
hal_comm_send_bytes(PING, sizeof PING, &n)           -> 0 (expected)
first byte sent 0x50, on the wire 0xAF (corrupted)
hal_comm_deinit()                                    -> 0 (expected)
DEMO RESULT: OK
```

## 4. Test it on the real hardware

1. Wire the circuit above with the power off.
2. Open the hardware test sketch, replace each `-1` pin with your confirmed pin, and upload it. Full steps: [diagnostics/README.md](../../diagnostics/README.md).
3. Open the Serial Monitor at 115200 baud.

**What you should see:** Upload the `cam` sketch to the ESP32-CAM first, then the `main` sketch to the NPG Lite. The main board sends 1000 packets and must print `good 1000 | lost 0 | corrupted 0 -> PASS`.

*This is the designed behaviour. No hardware run has been recorded yet.*

## 5. In the complete hand

The packet format with checksum is in [comm_protocol.c](../../src/comm/comm_protocol.c). Damaged packets are dropped; the camera repeats its result several times per second, so no retry is needed.

**Left for the hardware team:** Confirm the RX pin, and run the link test on the real boards. The camera only sends, so the main board's TX is optional. See the [handover guide](../../docs/HANDOVER_GUIDE.md).
