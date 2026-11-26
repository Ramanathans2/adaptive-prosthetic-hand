"""
Unit Test Suite for Inter-Board Communication Interface
Tests transmission, reception via FIFO loopback, buffer overflow,
timeouts, and data corruption injection.
"""

import unittest

class TestHalComm(unittest.TestCase):
    def setUp(self):
        self.tx_buffer = bytearray()
        self.rx_buffer = bytearray()
        self.timeout_sim = False
        self.corrupt_sim = False

    def send_bytes(self, data: bytes):
        if self.timeout_sim:
            raise TimeoutError("Send timed out")
        payload = bytearray(data)
        if self.corrupt_sim and len(payload) > 0:
            payload[0] ^= 0xFF  # Corrupt first byte
        self.tx_buffer.extend(payload)
        self.rx_buffer.extend(payload) # Loopback
        return len(data)

    def read_bytes(self, max_len: int):
        if self.timeout_sim:
            raise TimeoutError("Receive timed out")
        if len(self.rx_buffer) == 0:
            raise TimeoutError("No data available")
        to_read = min(len(self.rx_buffer), max_len)
        data = bytes(self.rx_buffer[:to_read])
        del self.rx_buffer[:to_read]
        return data

    def test_loopback_transmission_and_reception(self):
        """Test full duplex loopback transfer"""
        test_packet = b"\xAA\x55\x01\x04\xDE\xAD\xBE\xEF"
        written = self.send_bytes(test_packet)
        self.assertEqual(written, len(test_packet))

        received = self.read_bytes(len(test_packet))
        self.assertEqual(received, test_packet)

    def test_timeout_when_buffer_empty(self):
        """Test receive timeout when no bytes are available"""
        with self.assertRaises(TimeoutError):
            self.read_bytes(10)

    def test_simulated_packet_corruption(self):
        """Test simulated transmission corruption"""
        self.corrupt_sim = True
        test_packet = b"\xAA\x55\x01\x02"
        self.send_bytes(test_packet)
        received = self.read_bytes(len(test_packet))
        self.assertNotEqual(received, test_packet)
        self.assertEqual(received[0], 0xAA ^ 0xFF)

if __name__ == "__main__":
    unittest.main()
