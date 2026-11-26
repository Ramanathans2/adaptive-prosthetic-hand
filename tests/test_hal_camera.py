"""
Unit Test Suite for ESP32-CAM (OV2640) Camera Interface
Tests frame buffer acquisition, dimensions, pixel formats, frame release,
and simulated frame drop / busy states.
"""

import unittest

class TestHalCamera(unittest.TestCase):
    def setUp(self):
        self.width = 96
        self.height = 96
        self.format = "GRAYSCALE"
        self.frame_in_use = False
        self.drop_sim = False

    def capture_frame(self):
        if self.drop_sim:
            raise TimeoutError("Camera frame acquisition timed out")
        if self.frame_in_use:
            raise RuntimeError("Frame buffer busy: previous frame not released")
        self.frame_in_use = True
        return {
            "width": self.width,
            "height": self.height,
            "format": self.format,
            "length": self.width * self.height * (1 if self.format == "GRAYSCALE" else 2),
            "buffer": bytes([128] * (self.width * self.height))
        }

    def release_frame(self):
        self.frame_in_use = False

    def test_frame_capture_and_dimensions(self):
        """Test successful frame buffer acquisition and metadata"""
        frame = self.capture_frame()
        self.assertEqual(frame["width"], 96)
        self.assertEqual(frame["height"], 96)
        self.assertEqual(frame["length"], 96 * 96)
        self.assertEqual(len(frame["buffer"]), 96 * 96)
        self.release_frame()

    def test_busy_state_without_release(self):
        """Test that capturing without releasing previous frame raises busy error"""
        _ = self.capture_frame()
        with self.assertRaises(RuntimeError):
            self.capture_frame()
        self.release_frame()

    def test_frame_drop_timeout(self):
        """Test simulated camera frame drop / sensor timeout"""
        self.drop_sim = True
        with self.assertRaises(TimeoutError):
            self.capture_frame()

if __name__ == "__main__":
    unittest.main()
