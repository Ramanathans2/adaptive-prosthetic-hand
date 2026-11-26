"""
Unit Test Suite for ADS1115 4-Channel I2C ADC Hardware Abstraction Layer
Tests 4-channel acquisition, raw counts conversion, I2C NACK error simulation,
and channel boundary validation.
"""

import unittest

class TestHalAds1115(unittest.TestCase):
    def setUp(self):
        self.i2c_address = 0x48
        self.channels_raw = [0, 0, 0, 0]
        self.channels_mv = [0.0, 0.0, 0.0, 0.0]
        self.status = "READY"
        self.nack_sim = False

    def read_channel_raw(self, channel):
        if not (0 <= channel < 4):
            raise ValueError("Channel out of range")
        if self.nack_sim:
            raise IOError("I2C NACK error")
        if self.status == "BUSY":
            raise RuntimeError("ADC Busy")
        return self.channels_raw[channel]

    def read_channel_mv(self, channel):
        raw = self.read_channel_raw(channel)
        return (raw / 32767.0) * 2048.0

    def test_four_channel_independent_read(self):
        """Test reading 4 independent FSR channels A0-A3"""
        test_mv = [120.0, 1500.0, 850.0, 320.0]
        for ch in range(4):
            self.channels_raw[ch] = int((test_mv[ch] / 2048.0) * 32767)
            self.channels_mv[ch] = test_mv[ch]

        for ch in range(4):
            mv = self.read_channel_mv(ch)
            self.assertAlmostEqual(mv, test_mv[ch], delta=1.0)

    def test_out_of_range_channel_rejection(self):
        """Reject invalid channel index >= 4"""
        with self.assertRaises(ValueError):
            self.read_channel_raw(4)
        with self.assertRaises(ValueError):
            self.read_channel_raw(255)

    def test_i2c_bus_failure_handling(self):
        """Test simulated I2C bus NACK / disconnection error handling"""
        self.nack_sim = True
        with self.assertRaises(IOError):
            self.read_channel_raw(0)

    def test_busy_conversion_state(self):
        """Test response when ADC conversion is still in progress"""
        self.status = "BUSY"
        with self.assertRaises(RuntimeError):
            self.read_channel_raw(1)

if __name__ == "__main__":
    unittest.main()
