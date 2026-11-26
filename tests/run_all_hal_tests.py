"""
Master Test Runner for MOD-01 and MOD-02 Hardware Abstraction Layer
Discovers and executes all unit test suites, records test counts,
assertion pass rates, and outputs a formatted verification summary.
"""

import unittest
import sys
import os

# Ensure current directory is in path
sys.path.insert(0, os.path.dirname(__file__))

import test_hal_emg
import test_hal_ads1115
import test_hal_adc_direct
import test_hal_motor
import test_hal_encoder
import test_hal_servo
import test_hal_camera
import test_hal_comm
import test_hal_safety
import test_system_config

def run_all_tests():
    loader = unittest.TestLoader()
    suite = unittest.TestSuite()

    test_modules = [
        test_hal_emg,
        test_hal_ads1115,
        test_hal_adc_direct,
        test_hal_motor,
        test_hal_encoder,
        test_hal_servo,
        test_hal_camera,
        test_hal_comm,
        test_hal_safety,
        test_system_config
    ]

    for mod in test_modules:
        suite.addTests(loader.loadTestsFromModule(mod))

    runner = unittest.TextTestRunner(verbosity=2)
    print("=" * 70)
    print("RUNNING ALL MOD-01 & MOD-02 HARDWARE ABSTRACTION LAYER TESTS")
    print("=" * 70)
    result = runner.run(suite)
    print("=" * 70)
    print(f"Total Tests Run: {result.testsRun}")
    print(f"Passed: {result.testsRun - len(result.failures) - len(result.errors)}")
    print(f"Failures: {len(result.failures)}")
    print(f"Errors: {len(result.errors)}")
    print("=" * 70)

    if not result.wasSuccessful():
        sys.exit(1)

if __name__ == "__main__":
    run_all_tests()
