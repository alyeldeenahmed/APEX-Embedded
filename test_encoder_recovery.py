import struct
import unittest
from protocol import frame,Decoder
from integrated_link import EncoderRecoveryLink,decode_diagnostic
from test_integrated_link import diagnostic,Port

def recovery(flags=0,address=0,state=4):
    p=bytearray(diagnostic(flags,1101)[2:-2]);p[122]=address;p[123]=state;return frame(p)

class RecoveryTests(unittest.TestCase):
    def test_real_no_ack_stays_unavailable(self):
        d=decode_diagnostic(recovery())
        self.assertIsNone(d['speed_mps']);self.assertIsNone(d['encoder_address'])
        self.assertEqual(d['encoder_link_state'],'NO_ACK');self.assertTrue(d['manual_stop_only'])
    def test_ready_zero_is_valid_zero(self):
        p=bytearray(recovery(2,6,2)[2:-2]);struct.pack_into('<f',p,42,0.)
        d=decode_diagnostic(frame(p));self.assertEqual(d['speed_mps'],0)
        self.assertEqual(d['encoder_address'],6);self.assertEqual(d['encoder_link_state'],'READY')
    def test_fragmented_alternate_address(self):
        dec=Decoder();out=[]
        for byte in recovery(2,0x46,2):out+=dec.feed(bytes([byte]))
        self.assertEqual(out[0]['encoder_address'],0x46)
    def test_old_profiles_keep_reserved_bytes_zero(self):
        p=bytearray(diagnostic(profile=11)[2:-2]);p[122]=6
        with self.assertRaises(ValueError):decode_diagnostic(frame(p))
        for address,state in [(0x68,2),(6,7)]:
            with self.assertRaises(ValueError):decode_diagnostic(recovery(0,address,state))
    def test_client_rejects_original_firmware_before_command_write(self):
        port=Port();link=EncoderRecoveryLink(port);link.diagnostic={'profile':11}
        with self.assertRaises(RuntimeError):link.refresh()
        self.assertEqual(port.writes,[])

if __name__=='__main__':unittest.main()
