# Inter-Board Communication Interface Specification

**Module ID:** `MOD-01` (Subsystem H)  
**Header:** `include/hal/hal_comm.h`  
**Mock Header:** `include/mock/mock_comm.h`  

---

## 1. Functional Purpose
Provides full-duplex byte stream transmission and reception between the ESP32-CAM vision node and the NPG Lite ESP32-C6 main controller.
Keeps UART peripheral assignments, baud rates, and buffer sizes completely configurable.

---

## 2. Core API Functions
- `hal_status_t hal_comm_init(const comm_config_t *config)`: Configures baud rate and buffer capacity.
- `hal_status_t hal_comm_send_bytes(const uint8_t *data, size_t length, size_t *out_written)`: Transmits bytes.
- `hal_status_t hal_comm_read_bytes(uint8_t *buffer, size_t max_len, size_t *out_read, uint32_t timeout_ms)`: Receives bytes with timeout.
- `hal_status_t hal_comm_available(size_t *out_count)`: Queries unread bytes in buffer.
- `hal_status_t hal_comm_flush(void)`: Clears buffers.
- `hal_status_t hal_comm_get_status(comm_status_t *out_status)`: Returns `IDLE`, `BUSY`, `TIMEOUT`, or `CORRUPTED`.

---

## 3. Mock Adapter Features
- In-memory FIFO loopback buffer (1024-byte capacity).
- Timeout simulation on empty reads.
- Data corruption injection (inverts first byte to test checksum parsers).

---

## 4. Test Verification
Tested in `tests/test_hal_comm.py`:
- Full-duplex loopback packet transmission.
- Timeout detection when buffer is empty.
- Simulated bit corruption injection.
Result: **100% Pass**.
