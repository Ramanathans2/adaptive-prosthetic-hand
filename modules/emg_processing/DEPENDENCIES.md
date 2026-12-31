# EMG Processing: Software Dependencies

Part of the [emg_processing module](README.md). Versions are those used by the verification run.

## 1. Code dependencies

| Code | Depends on |
|---|---|
| `src/emg/*.c` (production) | C99 standard library only: `<math.h>` (`fabs`, `sqrt`, `sin`, `cos`, `isfinite`, `floor`), `<string.h>`; HAL headers `hal/hal_common.h`, `hal/hal_emg.h` |
| `src/hal/hal_emg.c`, `src/mock/mock_emg.c` | Phase 1 HAL and mock (C99) |
| `modules/emg_processing/simulation/emg_synth.c` (test/demo only) | `<math.h>` (`log`, `sqrt`, `cos`, `sin`, `floor`) |
| `modules/emg_processing/simulation/plot_emg.py` (visual aid only) | Python standard library (`csv`, `os`, `sys`); **no matplotlib** |

There are no external C libraries and no dynamic memory allocation. On the ESP32 targets, `<math.h>` comes from newlib (`-lm` when linking firmware).

## 2. Tools

| Tool | Version | Purpose | Install | Required |
|---|---|---|---|---|
| Python | 3.14.3 | hosts Zig; runs the plot script and behavioural models | python.org | yes |
| Zig (`ziglang`) | 0.17.1 | native Windows C compiler | `python -m pip install ziglang==0.17.1` | yes |
| Windows PowerShell | 5.1 | `tools/build_and_test.ps1` | built in | yes |
| Arduino ESP32 core | 3.3.12 (GCC 14.2.0) | ESP32-C6 / ESP32-CAM object compilation | Arduino IDE Boards Manager | optional (SKIP if absent) |
| ESP-IDF APIs | the version inside Arduino ESP32 core 3.3.12 (ADR-002) | real EMG driver | Arduino Boards Manager | only for the real board |

## 3. Exact build commands (as run by the script)

```powershell
$F = @('-target','x86_64-windows-gnu','-std=c99','-O0','-Wall','-Wextra','-Wpedantic','-Werror',
       '-fsanitize=undefined','-fsanitize-trap=undefined','-Isrc','-Imodules\emg_processing\simulation')
$EMG = (Get-ChildItem src\emg\*.c).FullName + @('src\hal\hal_emg.c','src\mock\mock_emg.c','modules\emg_processing\simulation\emg_synth.c')
New-Item -ItemType Directory -Force build\host | Out-Null

python -m ziglang cc @F modules\emg_processing\tests\test_emg_processing.c $EMG -o build\host\test_emg_processing.exe
.\build\host\test_emg_processing.exe

python -m ziglang cc @F modules\emg_processing\simulation\emg_demo.c $EMG -o build\host\emg_demo.exe
New-Item -ItemType Directory -Force build\host\out\emg_demo | Out-Null
.\build\host\emg_demo.exe build\host\out\emg_demo
python -I modules\emg_processing\simulation\plot_emg.py build\host\out\emg_demo modules\emg_processing\images
```
