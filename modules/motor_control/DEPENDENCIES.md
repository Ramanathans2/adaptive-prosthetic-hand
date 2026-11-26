# Motor Control: Software Dependencies and Installation

Part of the [motor_control module](README.md).

Every version below is what the verification run actually used (recorded by `tools/build_and_test.ps1`). Other versions may work, but they have not been tested.

---

## 1. Code dependencies of the module itself

The motor module uses **only the C99 standard library**. There are no external C libraries.

| File | Includes |
|---|---|
| [src/hal/hal_motor.c](../../src/hal/hal_motor.c) | `hal/hal_motor.h` → `hal/hal_common.h` → `<stdint.h>`, `<stdbool.h>`, `<stddef.h>` |
| [src/mock/mock_motor.c](../../src/mock/mock_motor.c) | `mock/mock_motor.h`, `<string.h>` |
| demos and tests in this folder | the above + `<stdio.h>`, `<math.h>` (tests only) |

Building the motor module alone needs exactly two source files: `src/hal/hal_motor.c` and `src/mock/mock_motor.c`.

---

## 2. Tools

### Required (native build, tests, demos)

| Dependency | Version used | Purpose | Installation |
|---|---|---|---|
| Windows PowerShell | 5.1 | Runs `tools/build_and_test.ps1` | Included with Windows 10/11 |
| Python | 3.14.3 | Hosts the Zig package; runs the Python behavioural models | <https://www.python.org/downloads/>; tick "Add to PATH" |
| Zig (C compiler, via PyPI package `ziglang`) | 0.17.1 | Native Windows x86-64 C compiler (`python -m ziglang cc`) | `python -m pip install ziglang==0.17.1` |

Check the installation:
```powershell
python --version                 # Python 3.14.3
python -m ziglang version        # 0.17.1
```

### Optional (ESP32 target compilation)

| Dependency | Version used | Purpose | Installation |
|---|---|---|---|
| Arduino IDE + "esp32 by Espressif Systems" board package | core 3.3.12 | Provides the ESP32 cross-compilers | Arduino IDE → Boards Manager → search "esp32" → install |
| `riscv32-esp-elf-gcc` | esp-14.2.0_20260121 (GCC 14.2.0), tool dir `esp-rv32\2601` | ESP32-C6 (NPG Lite) object compilation | installed by the board package |
| `xtensa-esp32-elf-gcc` | esp-14.2.0_20260121 (GCC 14.2.0), tool dir `esp-x32\2601` | ESP32-CAM object compilation | installed by the board package |

The script finds them automatically under `%LOCALAPPDATA%\Arduino15\packages\esp32\tools\`. You can override the location with environment variables:
```powershell
$env:APH_RISCV_GCC  = "C:\path\to\riscv32-esp-elf-gcc.exe"
$env:APH_XTENSA_GCC = "C:\path\to\xtensa-esp32-elf-gcc.exe"
```
If neither is found, step 5 of the script is reported as **SKIP** (not FAIL).

### Optional (development)

| Tool | Purpose |
|---|---|
| Git 2.52 (Git for Windows) | Version control |
| Any Markdown viewer with Mermaid support (GitHub renders Mermaid natively) | Viewing the diagrams |

---

## 3. Not yet needed (future real hardware adapter)

| Dependency | Why | Version |
|---|---|---|
| **Native ESP-IDF** (`driver/gpio.h` + `driver/ledc.h` or `driver/mcpwm_prelude.h`) | Real `hal_motor_interface_t` adapter for the ESP32-C6. Arduino APIs are not used | **Proposed pin v6.1.1**, final when the ESP-IDF project is created ([ADR-001](../../docs/decisions/ADR-001-esp-idf-target-framework.md)) |
| `idf.py` / `esptool` (installed with ESP-IDF) | Build and flash the ESP32-C6 firmware | bundled with the pinned ESP-IDF |

---

## 4. The exact commands the script runs

The authoritative source is [tools/build_and_test.ps1](../../tools/build_and_test.ps1). To build and run the motor module manually, from the repository root:

```powershell
# Native flags used for every native build in the script
$F = @('-target','x86_64-windows-gnu','-std=c99','-O0','-Wall','-Wextra','-Wpedantic','-Werror',
       '-fsanitize=undefined','-fsanitize-trap=undefined','-Iinclude')
New-Item -ItemType Directory -Force build\host | Out-Null

python -m ziglang cc @F modules\motor_control\tests\test_motor_control.c src\hal\hal_motor.c src\mock\mock_motor.c -o build\host\test_motor_control.exe
.\build\host\test_motor_control.exe

python -m ziglang cc @F modules\motor_control\simulation\motor_demo.c src\hal\hal_motor.c src\mock\mock_motor.c -o build\host\motor_demo.exe
.\build\host\motor_demo.exe
```
