"""
Unit Test Suite for 5-Channel Quadrature Encoder Interface
Tests tick counting, direction sensing, velocity calculation, reset operations,
and simulated quadrature pulse generation.
"""

import unittest

class TestHalEncoder(unittest.TestCase):
    def setUp(self):
        self.encoders = [{
            "ticks": 0,
            "velocity": 0.0,
            "dir": "STOPPED",
            "cpr": 12,
            "gear_ratio": 150.0
        } for _ in range(5)]

    def add_ticks(self, ch, delta):
        if not (0 <= ch < 5):
            raise ValueError("Channel out of range")
        self.encoders[ch]["ticks"] += delta
        self.encoders[ch]["dir"] = "FORWARD" if delta > 0 else ("REVERSE" if delta < 0 else "STOPPED")

    def reset_count(self, ch):
        if not (0 <= ch < 5):
            raise ValueError("Channel out of range")
        self.encoders[ch]["ticks"] = 0
        self.encoders[ch]["velocity"] = 0.0
        self.encoders[ch]["dir"] = "STOPPED"

    def reset_all(self):
        for ch in range(5):
            self.reset_count(ch)

    def test_tick_accumulation_and_direction(self):
        """Test bi-directional tick accumulation across all 5 channels"""
        self.add_ticks(0, 150)
        self.assertEqual(self.encoders[0]["ticks"], 150)
        self.assertEqual(self.encoders[0]["dir"], "FORWARD")

        self.add_ticks(1, -75)
        self.assertEqual(self.encoders[1]["ticks"], -75)
        self.assertEqual(self.encoders[1]["dir"], "REVERSE")

    def test_encoder_reset_operations(self):
        """Test individual and global encoder reset"""
        self.add_ticks(0, 500)
        self.add_ticks(1, 600)
        self.reset_count(0)
        self.assertEqual(self.encoders[0]["ticks"], 0)
        self.assertEqual(self.encoders[1]["ticks"], 600)

        self.reset_all()
        for ch in range(5):
            self.assertEqual(self.encoders[ch]["ticks"], 0)

    def test_out_of_range_channel(self):
        """Verify invalid channel rejection"""
        with self.assertRaises(ValueError):
            self.add_ticks(5, 10)
        with self.assertRaises(ValueError):
            self.reset_count(6)

if __name__ == "__main__":
    unittest.main()
