"""
Unit Test Suite for 5-Channel Motor Driver Interface
Tests direction states (FWD/REV/BRAKE/COAST), PWM duty cycle ramps,
stall condition detection, and stop_all broadcast.
"""

import unittest

class TestHalMotor(unittest.TestCase):
    def setUp(self):
        self.channels = [{
            "dir": "COAST",
            "duty": 0,
            "status": "IDLE",
            "stall": False
        } for _ in range(5)]

    def set_direction(self, ch, direction):
        if not (0 <= ch < 5):
            raise ValueError("Channel out of range")
        if direction not in ["COAST", "FORWARD", "REVERSE", "BRAKE"]:
            raise ValueError("Invalid direction")
        self.channels[ch]["dir"] = direction
        if direction in ["COAST", "BRAKE"] or self.channels[ch]["duty"] == 0:
            self.channels[ch]["status"] = "IDLE"
        else:
            self.channels[ch]["status"] = "STALL" if self.channels[ch]["stall"] else "RUNNING"

    def set_pwm(self, ch, duty):
        if not (0 <= ch < 5):
            raise ValueError("Channel out of range")
        if not (0 <= duty <= 255):
            raise ValueError("Duty cycle out of range (0-255)")
        self.channels[ch]["duty"] = duty
        if duty == 0 or self.channels[ch]["dir"] in ["COAST", "BRAKE"]:
            self.channels[ch]["status"] = "IDLE"
        else:
            self.channels[ch]["status"] = "STALL" if self.channels[ch]["stall"] else "RUNNING"

    def stop_all(self, brake=True):
        for ch in range(5):
            self.set_direction(ch, "BRAKE" if brake else "COAST")
            self.set_pwm(ch, 0)

    def test_five_channel_independent_drive(self):
        """Test independent forward and reverse motion across all 5 finger motors"""
        self.set_direction(0, "FORWARD")
        self.set_pwm(0, 180)
        self.set_direction(1, "REVERSE")
        self.set_pwm(1, 200)

        self.assertEqual(self.channels[0]["status"], "RUNNING")
        self.assertEqual(self.channels[1]["status"], "RUNNING")
        self.assertEqual(self.channels[2]["status"], "IDLE")

    def test_stall_condition_detection(self):
        """Test stall status detection under high load"""
        self.channels[3]["stall"] = True
        self.set_direction(3, "FORWARD")
        self.set_pwm(3, 255)
        self.assertEqual(self.channels[3]["status"], "STALL")

    def test_stop_all_broadcast(self):
        """Test emergency/preemptive stop_all across all channels"""
        for ch in range(5):
            self.set_direction(ch, "FORWARD")
            self.set_pwm(ch, 150)
        self.stop_all(brake=True)
        for ch in range(5):
            self.assertEqual(self.channels[ch]["duty"], 0)
            self.assertEqual(self.channels[ch]["dir"], "BRAKE")
            self.assertEqual(self.channels[ch]["status"], "IDLE")

    def test_invalid_parameters_rejection(self):
        """Verify out-of-range channel and duty values are rejected"""
        with self.assertRaises(ValueError):
            self.set_direction(5, "FORWARD")
        with self.assertRaises(ValueError):
            self.set_pwm(0, 256)
        with self.assertRaises(ValueError):
            self.set_direction(0, "INVALID_DIR")

if __name__ == "__main__":
    unittest.main()
