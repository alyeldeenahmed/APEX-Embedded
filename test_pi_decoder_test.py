import unittest
from pathlib import Path
from pi_decoder_test import Receiver
from protocol import data_packet,timing_packet
from test_car_link import FakeESP

class Tests(unittest.TestCase):
    def stream(self):
        peer=FakeESP();return bytes(peer.buffer)
    def test_fragmented_input_and_valid_zero(self):
        r=Receiver()
        for byte in self.stream():r.feed(bytes([byte]),1000000)
        self.assertEqual(r.pairs,1);self.assertEqual(r.summary(True)['result'],'PASS')
        self.assertEqual(r.last_data['wheel_speed'],0);self.assertEqual(r.summary()['commands_written'],0)
    def test_corrupt_packet_is_not_paired(self):
        raw=bytearray(self.stream());raw[64+20]^=1
        r=Receiver();r.feed(raw,1000000)
        self.assertEqual(r.pairs,0);self.assertEqual(r.decoder.crc_errors,1)
    def test_missing_boot_not_accepted(self):
        r=Receiver();r.feed(data_packet(1,1000)+timing_packet(1,1000,0,0,0),1000000)
        self.assertEqual(r.pairs,0);self.assertEqual(r.summary()['result'],'CHECK')
    def test_duplicate_does_not_renew_freshness(self):
        raw=self.stream();r=Receiver();r.feed(raw,1000000);r.feed(raw[64:],2000000)
        self.assertEqual(r.pairs,1)

if __name__=='__main__':unittest.main()
