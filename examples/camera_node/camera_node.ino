/*
 * camera_node - looks at the object and tells the main board what it is.
 * Board: ESP32-CAM (Arduino board "AI Thinker ESP32-CAM").
 * Wiring: U0T (GPIO1) -> main board RX, plus common GND. Disconnect the USB
 * programmer's TX/RX from the board before connecting the main board.
 *
 * Serial Monitor (115200): one text line per second. The packets for the main board
 * use the same wire and show up as a few unreadable characters; that is normal.
 * Send c to get one raw picture (used by tools/vision/capture_images.py).
 *
 * STATUS: compiles. Real hardware NOT TESTED YET. The included model knows only
 * generated shapes; retrain it with photos (docs/HANDOVER_GUIDE.md).
 */
#include <AdaptiveHand.h>

#ifndef CAMERA_SIMULATION
#define CAMERA_SIMULATION 0      // 1 = use drawn pictures instead of the camera
#endif

static bool cameraOk = false;

void setup() {
  Serial.begin(115200);
  delay(500);
  system_config_t sys;
  system_config_get_default(&sys);
  hal_camera_register_driver(CAMERA_SIMULATION ? mock_camera_get_interface() : esp32_camera_get_interface());
  cameraOk = hal_camera_init(&sys.camera) == HAL_OK;
}

static void sendPacket(uint8_t type, const vision_result_t *r) {
  static uint8_t sequence = 0;
  comm_packet_t p = {};
  uint8_t raw[COMM_MAX_PACKET];
  size_t n = 0;
  p.type = type;
  p.sequence = sequence++;
  if (r) { p.length = 2; p.payload[0] = (uint8_t)r->object; p.payload[1] = r->confidence_percent; }
  if (comm_encode(&p, raw, sizeof raw, &n) == HAL_OK) Serial.write(raw, n);
}

void loop() {
  static uint32_t lastText = 0;
  bool sendPicture = false, text = millis() - lastText >= 1000;
  while (Serial.available()) if (Serial.read() == 'c') sendPicture = true;
  if (text) lastText = millis();

#if CAMERA_SIMULATION
  static uint8_t drawn[VISION_IMAGE_SIZE * VISION_IMAGE_SIZE];
  virtual_camera_draw(drawn, (vision_class_t)((millis() / 5000) % VISION_CLASS_COUNT));
  mock_camera_inject_frame_data(drawn, sizeof drawn);
#endif

  camera_frame_t *frame = NULL;
  vision_result_t result;
  if (cameraOk && hal_camera_capture_frame(&frame) == HAL_OK) {
    if (sendPicture) { Serial.print("IMG9696\n"); Serial.write(frame->buffer, frame->length); }
    uint32_t t0 = micros();
    bool ok = vision_classify(frame->buffer, frame->length, &result) == HAL_OK;
    uint32_t us = micros() - t0;
    hal_camera_release_frame(frame);
    if (ok) {
      sendPacket(COMM_MSG_VISION, &result);
      if (text) Serial.printf("\nsees %s, %u %% sure, %lu us\n", vision_class_name(result.object), result.confidence_percent, (unsigned long)us);
    }
  } else {
    sendPacket(COMM_MSG_HEARTBEAT, NULL);
    if (text) Serial.println(cameraOk ? "\nno picture" : "\nCAMERA NOT FOUND: check ribbon cable, 5 V supply and board type");
  }
  delay(200);
}
