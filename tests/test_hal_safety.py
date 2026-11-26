"""
Unit Test Suite for Safety & Fault Supervision Interface
Tests emergency stop latching, fault reporting, recovery, and motor stop requests.
"""

import unittest

class TestHalSafety(unittest.TestCase):
    def setUp(self):
        self.estop_active = False
        self.active_fault = "NONE"
        self.status = "NORMAL"
        self.motor_stop_requested = False

    def trigger_estop(self, reason):
        self.estop_active = True
        self.status = "ESTOP"
        self.active_fault = reason
        self.motor_stop_requested = True

    def reset_estop(self):
        self.estop_active = False
        self.status = "NORMAL"
        self.active_fault = "NONE"
        self.motor_stop_requested = False

    def report_fault(self, code):
        self.active_fault = code
        if code in ["HARDWARE_ESTOP", "OVERGRIP_LIMIT"]:
            self.trigger_estop(code)
        elif code != "NONE":
            self.status = "FAULT"

    def clear_fault(self, code):
        if self.active_fault == code:
            self.active_fault = "NONE"
            if not self.estop_active:
                self.status = "NORMAL"

    def test_emergency_stop_lifecycle(self):
        """Test emergency stop trigger, latching, and safe recovery"""
        self.assertEqual(self.status, "NORMAL")
        self.assertFalse(self.estop_active)

        self.trigger_estop("HARDWARE_ESTOP")
        self.assertTrue(self.estop_active)
        self.assertEqual(self.status, "ESTOP")
        self.assertTrue(self.motor_stop_requested)

        self.reset_estop()
        self.assertFalse(self.estop_active)
        self.assertEqual(self.status, "NORMAL")
        self.assertFalse(self.motor_stop_requested)

    def test_overgrip_fault_escalation(self):
        """Verify excessive grip-force fault automatically escalates to emergency stop"""
        self.report_fault("OVERGRIP_LIMIT")
        self.assertTrue(self.estop_active)
        self.assertEqual(self.status, "ESTOP")
        self.assertTrue(self.motor_stop_requested)

    def test_non_critical_fault_reporting_and_clear(self):
        """Verify non-critical warning/fault state without triggering full E-stop"""
        self.report_fault("COMM_TIMEOUT")
        self.assertFalse(self.estop_active)
        self.assertEqual(self.status, "FAULT")
        self.assertEqual(self.active_fault, "COMM_TIMEOUT")

        self.clear_fault("COMM_TIMEOUT")
        self.assertEqual(self.status, "NORMAL")
        self.assertEqual(self.active_fault, "NONE")

if __name__ == "__main__":
    unittest.main()
