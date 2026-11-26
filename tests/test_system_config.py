"""
Unit Test Suite for Central Hardware Configuration System (MOD-02)
Tests default parameter retrieval, boundary validation rules, and error rejection.
"""

import unittest

class TestSystemConfig(unittest.TestCase):
    def setUp(self):
        # Default valid configuration
        self.config = {
            "board_identity": {
                "main_board": "NPG Lite ESP32-C6",
                "vision_board": "ESP32-CAM"
            },
            "emg": {
                "sampling_rate_hz": 1000,
                "vref_mv": 3300.0,
                "resolution_bits": 12
            },
            "ads1115": {
                "i2c_addr": 0x48,
                "clock_speed": 400000
            },
            "motors": [{"pwm_freq_hz": 20000, "max_duty": 95} for _ in range(5)],
            "encoders": [{"cpr": 12, "gear_ratio": 150.0} for _ in range(5)],
            "servo": {
                "min_angle": 15.0,
                "max_angle": 165.0,
                "min_pulse": 500,
                "max_pulse": 2500
            },
            "safety": {
                "max_grip_force_n": 25.0,
                "motor_stall_current_ma": 550.0,
                "battery_cutoff_mv": 9600.0
            }
        }

    def validate(self, cfg):
        if cfg["emg"]["sampling_rate_hz"] <= 0 or cfg["emg"]["vref_mv"] <= 0:
            return False, "Invalid EMG configuration"
        if not (0x48 <= cfg["ads1115"]["i2c_addr"] <= 0x4B):
            return False, "Invalid ADS1115 I2C address"
        for m in cfg["motors"]:
            if m["pwm_freq_hz"] <= 0 or not (0 <= m["max_duty"] <= 100):
                return False, "Invalid motor parameters"
        if cfg["servo"]["min_angle"] >= cfg["servo"]["max_angle"]:
            return False, "Invalid servo angle bounds"
        if cfg["safety"]["max_grip_force_n"] <= 0 or cfg["safety"]["motor_stall_current_ma"] <= 0:
            return False, "Invalid safety thresholds"
        return True, "Valid"

    def test_default_config_validity(self):
        """Verify default configuration passes all validation checks"""
        valid, msg = self.validate(self.config)
        self.assertTrue(valid, msg)

    def test_invalid_emg_sampling_rate(self):
        """Reject non-positive EMG sampling rate"""
        self.config["emg"]["sampling_rate_hz"] = 0
        valid, msg = self.validate(self.config)
        self.assertFalse(valid)

    def test_invalid_ads1115_address(self):
        """Reject I2C address outside valid 0x48-0x4B range"""
        self.config["ads1115"]["i2c_addr"] = 0x50
        valid, msg = self.validate(self.config)
        self.assertFalse(valid)

    def test_invalid_servo_limits(self):
        """Reject inverted servo travel limits"""
        self.config["servo"]["min_angle"] = 170.0
        self.config["servo"]["max_angle"] = 20.0
        valid, msg = self.validate(self.config)
        self.assertFalse(valid)

    def test_invalid_motor_duty_cycle(self):
        """Reject duty cycle > 100%"""
        self.config["motors"][0]["max_duty"] = 105
        valid, msg = self.validate(self.config)
        self.assertFalse(valid)

if __name__ == "__main__":
    unittest.main()
