/*
 * diag_interboard_comm_cam - echoes every byte back to the main board.
 * Board: ESP32-CAM (Arduino board "AI Thinker ESP32-CAM"). Libraries: none.
 * Partner: diag_interboard_comm_main on the NPG Lite ESP32-C6.
 * Wiring: modules/board_communication/README.md
 * STATUS: compiles; NOT YET RUN ON HARDWARE.
 *
 * The link uses U0R/U0T, which are also the programming pins: disconnect the
 * USB programmer from them after uploading, before connecting the main board.
 */
void setup() { Serial.begin(115200); }

void loop() { while (Serial.available()) Serial.write(Serial.read()); }
