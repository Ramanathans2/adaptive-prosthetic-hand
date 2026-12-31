/*
 * diag_interboard_comm_main - sends 1000 packets to the ESP32-CAM and checks the echo.
 * Board: NPG Lite ESP32-C6 (Arduino board "ESP32C6 Dev Module"). Libraries: none.
 * Partner: upload diag_interboard_comm_cam to the ESP32-CAM first.
 * Wiring: modules/board_communication/README.md
 * STATUS: compiles; NOT YET RUN ON HARDWARE.
 *
 * NOTE: the provisional pins GPIO16/17 are also UART0 of the ESP32-C6. If you use
 * them, set Tools > USB CDC On Boot > Enabled so Serial uses the USB port instead.
 */
const int LINK_TX_PIN = -1;   // TODO: provisional candidate GPIO16 -> ESP32-CAM U0R (GPIO3)
const int LINK_RX_PIN = -1;   // TODO: provisional candidate GPIO17 <- ESP32-CAM U0T (GPIO1)

const int PACKETS = 1000;
const int PACKET_LEN = 8;

void halt(const char *msg) { while (true) { Serial.println(msg); delay(2000); } }

void setup() {
  Serial.begin(115200);
  delay(1000);
  if (LINK_TX_PIN < 0 || LINK_RX_PIN < 0) halt("SET the two pins at the top of this sketch, then upload again.");
  Serial1.begin(115200, SERIAL_8N1, LINK_RX_PIN, LINK_TX_PIN);
  Serial1.setTimeout(100);
  delay(2000);                 // let the ESP32-CAM finish its boot messages
}

void loop() {
  int good = 0, lost = 0, corrupted = 0;
  for (int n = 0; n < PACKETS; n++) {
    uint8_t out[PACKET_LEN] = {0xA5, (uint8_t)(n >> 8), (uint8_t)n, 0x00, 0xFF, 0x55, (uint8_t)(n * 7), (uint8_t)~n};
    uint8_t in[PACKET_LEN];
    while (Serial1.available()) Serial1.read();
    Serial1.write(out, PACKET_LEN);
    size_t got = Serial1.readBytes(in, PACKET_LEN);
    if (got < PACKET_LEN) lost++;
    else if (memcmp(in, out, PACKET_LEN) != 0) corrupted++;
    else good++;
    if (n == 19 && good == 0) break;      // no link at all: report at once
  }
  Serial.printf("[COMM-DIAG] good %d | lost %d | corrupted %d -> %s\n",
                good, lost, corrupted, good == PACKETS ? "PASS" : "FAIL");
  delay(3000);
}
