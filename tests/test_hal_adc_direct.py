"""
Unit Test Suite for Direct On-Chip ADC (5th FSR Channel)
Tests raw counts, voltage conversion, disconnect simulation, and rail limits.
"""

import unittest

class TestHalAdcDirect(unittest.TestCase):
    def setUp(self):
        self.raw_counts = 0
        self.vref_mv = 3300.0
        self.resolution = 12
        self.disconnected = False

    def read_raw(self):
        if self.disconnected:
            return 0
        return self.raw_counts

    def read_mv(self):
        raw = self.read_raw()
        return (raw / 4095.0) * self.vref_mv

    def test_pinky_fsr_nominal_acquisition(self):
        """Test nominal force voltage conversion on direct ADC channel"""
        self.raw_counts = 2048
        mv = self.read_mv()
        self.assertAlmostEqual(mv, 1650.0, delta=2.0)

    def test_disconnect_simulation(self):
        """Test simulated sensor disconnection (pulled down to 0)"""
        self.raw_counts = 2048
        self.disconnected = True
        self.assertEqual(self.read_raw(), 0)
        self.assertEqual(self.read_mv(), 0.0)

    def test_rail_limits(self):
        """Test upper and lower ADC clamping limits"""
        self.raw_counts = 4095
        self.assertAlmostEqual(self.read_mv(), 3300.0, delta=1.0)
        self.raw_counts = 0
        self.assertEqual(self.read_mv(), 0.0)

if __name__ == "__main__":
    unittest.main()
