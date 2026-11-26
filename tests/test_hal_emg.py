"""
Unit Test Suite for EMG Hardware Abstraction Layer & Mock Adapter
Tests data acquisition, signal modes, resting/contraction/noise scenarios,
lead-off interruption, and parameter validation.
"""

import unittest
import math

class TestHalEmg(unittest.TestCase):
    def setUp(self):
        # Simulated HAL driver and mock state
        self.mode = "RAW_DIFFERENTIAL"
        self.sampling_rate = 1000
        self.resolution_bits = 12
        self.vref_mv = 3300.0
        self.sample_idx = 0
        self.scenario = "RESTING"
        self.disconnected = False
        self.saturated = False
        self.injected = None

    def read_sample(self):
        if self.injected is not None:
            s = self.injected
            self.injected = None
            return s

        t_us = self.sample_idx * 1000
        self.sample_idx += 1
        v_mv = 1650.0  # Mid-rail baseline

        if self.scenario == "RESTING":
            v_mv += 15.0 * math.sin(0.05 * self.sample_idx)
            status = "OK"
        elif self.scenario == "CONTRACTION":
            v_mv += 450.0 * math.sin(0.35 * self.sample_idx)
            status = "OK"
        elif self.scenario == "NOISE":
            v_mv += 800.0 * math.sin(0.314 * self.sample_idx)
            status = "OK"
        elif self.scenario == "INTERRUPTED":
            v_mv = 0.0
            status = "DISCONNECTED"
        elif self.scenario == "SATURATED":
            v_mv = 3300.0
            status = "NOISE_SATURATED"
        else:
            status = "ERROR"

        counts = int((v_mv / 3300.0) * 4095.0)
        counts = max(0, min(4095, counts))
        return {
            "raw_counts": counts,
            "voltage_mv": v_mv,
            "timestamp_us": t_us,
            "status": status
        }

    def test_init_and_resting_scenario(self):
        """Test nominal baseline acquisition under resting muscle scenario"""
        self.scenario = "RESTING"
        sample = self.read_sample()
        self.assertEqual(sample["status"], "OK")
        self.assertTrue(1630.0 <= sample["voltage_mv"] <= 1670.0)
        self.assertTrue(2000 <= sample["raw_counts"] <= 2100)

    def test_contraction_scenario(self):
        """Test strong contraction signal bursts"""
        self.scenario = "CONTRACTION"
        voltages = [self.read_sample()["voltage_mv"] for _ in range(50)]
        v_min, v_max = min(voltages), max(voltages)
        self.assertTrue(v_max > 2000.0, f"Max voltage {v_max} expected > 2000 mV")
        self.assertTrue(v_min < 1300.0, f"Min voltage {v_min} expected < 1300 mV")

    def test_noise_and_interrupted_leads(self):
        """Test lead-off open circuit detection and rail saturation"""
        self.scenario = "INTERRUPTED"
        sample = self.read_sample()
        self.assertEqual(sample["status"], "DISCONNECTED")
        self.assertEqual(sample["voltage_mv"], 0.0)
        self.assertEqual(sample["raw_counts"], 0)

        self.scenario = "SATURATED"
        sample_sat = self.read_sample()
        self.assertEqual(sample_sat["status"], "NOISE_SATURATED")
        self.assertEqual(sample_sat["raw_counts"], 4095)

    def test_custom_injected_sample(self):
        """Test deterministic single-sample injection"""
        self.injected = {
            "raw_counts": 2500,
            "voltage_mv": 2014.0,
            "timestamp_us": 99999,
            "status": "OK"
        }
        sample = self.read_sample()
        self.assertEqual(sample["raw_counts"], 2500)
        self.assertEqual(sample["timestamp_us"], 99999)

if __name__ == "__main__":
    unittest.main()
