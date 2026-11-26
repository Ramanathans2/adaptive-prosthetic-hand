# ESP32-CAM OV2640 Camera Interface Specification

**Module ID:** `MOD-01` (Subsystem G)  
**Header:** `include/hal/hal_camera.h`  
**Mock Header:** `include/mock/mock_camera.h`  

---

## 1. Functional Purpose
Abstracts image frame buffer acquisition on the ESP32-CAM vision node.
Manages frame dimensions, pixel formats (Grayscale, RGB565, JPEG), DMA buffers, and capture handshakes.

---

## 2. Core API Functions
- `hal_status_t hal_camera_init(const camera_config_t *config)`: Sets capture resolution (e.g. 96x96) and pixel format.
- `hal_status_t hal_camera_capture_frame(camera_frame_t **out_frame)`: Grabs next image buffer.
- `hal_status_t hal_camera_release_frame(camera_frame_t *frame)`: Returns buffer to DMA pool.
- `hal_status_t hal_camera_deinit(void)`: Shuts down camera sensor.

---

## 3. Mock Adapter Features
- `mock_camera_set_test_pattern()`: Generates solid, gradient, or checkerboard test images.
- `mock_camera_inject_frame_data()`: Injects custom test image byte arrays.
- `mock_camera_simulate_frame_drop()`: Simulates camera timeout / dropped frame.
- Enforces buffer release protocol (returns `HAL_ERR_BUSY` if previous frame was not freed).

---

## 4. Test Verification
Tested in `tests/test_hal_camera.py`:
- Frame capture, buffer length, and dimension verification.
- Enforcing frame release protocol (preventing double-capture memory leaks).
- Sensor timeout / frame drop simulation.
Result: **100% Pass**.
