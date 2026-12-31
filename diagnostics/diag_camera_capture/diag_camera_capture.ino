/*
 * diag_camera_capture - takes 96x96 grayscale pictures and draws them as text.
 * Board: ESP32-CAM (Arduino board "AI Thinker ESP32-CAM").
 * Libraries: esp_camera (comes with the ESP32 board package).
 * Wiring: modules/camera_capture/README.md
 * STATUS: compiles; NOT YET RUN ON HARDWARE.
 *
 * Pin numbers are the AI-Thinker map from Espressif's CameraWebServer example.
 * TODO: confirm that your ESP32-CAM is the AI-Thinker variant.
 */
#include "esp_camera.h"

void halt(const char *msg) { while (true) { Serial.println(msg); delay(2000); } }

void setup() {
  Serial.begin(115200);
  delay(1000);

  camera_config_t c = {};
  c.pin_pwdn = 32;  c.pin_reset = -1; c.pin_xclk = 0;
  c.pin_sccb_sda = 26; c.pin_sccb_scl = 27;
  c.pin_d7 = 35; c.pin_d6 = 34; c.pin_d5 = 39; c.pin_d4 = 36;
  c.pin_d3 = 21; c.pin_d2 = 19; c.pin_d1 = 18; c.pin_d0 = 5;
  c.pin_vsync = 25; c.pin_href = 23; c.pin_pclk = 22;
  c.ledc_timer = LEDC_TIMER_0;
  c.ledc_channel = LEDC_CHANNEL_0;
  c.xclk_freq_hz = 20000000;
  c.pixel_format = PIXFORMAT_GRAYSCALE;
  c.frame_size = FRAMESIZE_96X96;
  c.fb_count = 1;
  c.fb_location = CAMERA_FB_IN_DRAM;
  c.grab_mode = CAMERA_GRAB_WHEN_EMPTY;

  esp_err_t err = esp_camera_init(&c);
  if (err != ESP_OK) {
    Serial.printf("esp_camera_init failed: 0x%x (%s)\n", err, esp_err_to_name(err));
    halt("Check the camera ribbon cable, the 5 V supply and the board variant.");
  }
}

void loop() {
  camera_fb_t *fb = esp_camera_fb_get();
  if (!fb) { Serial.println("[CAM-DIAG] no frame"); delay(1000); return; }

  uint32_t sum = 0;
  for (size_t i = 0; i < fb->len; i++) sum += fb->buf[i];
  Serial.printf("[CAM-DIAG] %u x %u, %u bytes, mean brightness %u\n",
                (unsigned)fb->width, (unsigned)fb->height, (unsigned)fb->len, (unsigned)(sum / fb->len));

  static const char SHADES[] = " .:-=+*#%@";
  for (size_t y = 0; y < fb->height; y += 4) {
    for (size_t x = 0; x < fb->width; x += 2) Serial.print(SHADES[fb->buf[y * fb->width + x] * 10 / 256]);
    Serial.println();
  }
  esp_camera_fb_return(fb);
  delay(2000);
}
