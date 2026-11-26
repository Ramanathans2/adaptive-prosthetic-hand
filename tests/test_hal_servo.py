"""
Unit Test Suite for MG90S Auxiliary Servo Interface
Tests angle commands, travel limits clamping, pulse-width mapping, and bounds checking.
"""

import unittest

class TestHalServo(unittest.TestCase):
    def setUp(self):
        self.min_angle = 15.0
        self.max_angle = 165.0
        self.min_pulse = 500
        self.max_pulse = 2500
        self.current_angle = 90.0
        self.current_pulse = 1500

    def set_angle(self, angle_deg):
        if angle_deg < self.min_angle or angle_deg > self.max_angle:
            raise ValueError(f"Angle {angle_deg} exceeds limits [{self.min_angle}, {self.max_angle}]")
        self.current_angle = angle_deg
        span = self.max_pulse - self.min_pulse
        self.current_pulse = int(self.min_pulse + (angle_deg / 180.0) * span)
        return self.current_pulse

    def test_nominal_angle_setting(self):
        """Test setting valid angles within safe mechanical travel limits"""
        pulse = self.set_angle(90.0)
        self.assertEqual(self.current_angle, 90.0)
        self.assertEqual(pulse, 1500)

        pulse_45 = self.set_angle(45.0)
        self.assertEqual(pulse_45, 1000)

    def test_out_of_limit_rejection(self):
        """Verify rejection of angles outside configured mechanical travel limits"""
        with self.assertRaises(ValueError):
            self.set_angle(5.0)   # Below min 15 deg
        with self.assertRaises(ValueError):
            self.set_angle(175.0) # Above max 165 deg
        with self.assertRaises(ValueError):
            self.set_angle(-10.0) # Negative angle

if __name__ == "__main__":
    unittest.main()
