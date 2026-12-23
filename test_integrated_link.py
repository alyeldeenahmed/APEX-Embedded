import math
import struct
import unittest
from unittest.mock import patch
from integrated_console import parse_command
from integrated_link import IntegratedLink,LaptopTestLink,decode_diagnostic
from protocol import Decoder,frame

class Port:
    def __init__(self):self.writes=[]
    def write(self,p):self.writes.append(p);return len(p)
    def read(self,n):return b''
    @property
    def in_waiting(self):return 0

def diagnostic(flags=255,profile=9):
    p=bytearray(124);p[0]=0x14;p[1]=1
    struct.pack_into('<H',p,2,flags);struct.pack_into('<I',p,6,42)
    struct.pack_into('<4Q',p,10,9000000,8999000,8499000,8999000)
    struct.pack_into('<12f',p,42,.5,1.,.2,.19,.21,.25,.26,1700,1400,.1,2.,.98)
    p[102]=4;p[105]=0
    struct.pack_into('<I',p,118,profile)
    return frame(p)

class Tests(unittest.TestCase):
    def test_diagnostic(self):
        events=Decoder().feed(diagnostic());self.assertEqual(len(events),1)
        d=events[0];self.assertEqual(d['profile'],9);self.assertAlmostEqual(d['speed_kmh'],1.8)
        self.assertAlmostEqual(d['pulse_us'],1700);self.assertTrue(d['pending_acceleration'])
        d=Decoder().feed(diagnostic(0))[0]
        self.assertIsNone(d['speed_mps']);self.assertIsNone(d['measured_accel_mps2']);self.assertIsNone(d['control_accel_mps2'])
    def test_crc_corruption(self):
        p=bytearray(diagnostic());p[55]^=1;decoder=Decoder()
        self.assertEqual(decoder.feed(p),[]);self.assertGreater(decoder.crc_errors,0)
    def test_fragmentation(self):
        decoder=Decoder();events=[]
        for byte in diagnostic():events+=decoder.feed(bytes([byte]))
        self.assertEqual(events[0]['profile'],9)
    def test_explicit_intent(self):
        car=IntegratedLink(Port());car.diagnostic={'profile':9}
        car.set_acceleration(-.2);token=car.intent;car.set_steering(.1)
        self.assertEqual(car.intent,token)
        with patch.object(car,'request') as send:
            car.refresh();car.refresh()
            self.assertEqual(send.call_count,2)
            self.assertEqual(send.call_args.kwargs['target'],token)
        car.set_acceleration(-.2);self.assertNotEqual(car.intent,token)
    def test_wire_intent_and_steering_refresh(self):
        from test_car_link import FakeESP
        class Peer(FakeESP):
            def __init__(self):self.commands=[];super().__init__()
            def write(self,data):
                if data[2]==0x10:self.commands.append(bytes(data))
                return super().write(data)
        port=Peer();car=IntegratedLink(port);car.diagnostic={'profile':9}
        car.arm();car.set_acceleration(.2);car.refresh()
        token=struct.unpack_from('<I',port.commands[-1],28)[0]
        sent=port.commands[-1]
        self.assertEqual(struct.unpack_from('<Q',sent,40)[0]-struct.unpack_from('<Q',sent,32)[0],100000)
        car.set_steering(.1);car.refresh()
        self.assertEqual(struct.unpack_from('<I',port.commands[-1],28)[0],token)
        self.assertAlmostEqual(struct.unpack_from('<f',port.commands[-1],48)[0],.1)
        car.stop()
        self.assertIsNone(car.session)

    def test_manual_attach_and_manual_stop_without_receipts(self):
        from test_car_link import FakeESP
        class ManualPeer(FakeESP):
            def __init__(self):
                self.running=True;super().__init__();self.buffer.clear()
                self.reply(0,0,0,0,6,receipt_capable=False);self.pair(1,10200)
            def write(self,data):
                self.asserted_kind=data[2]
                assert data[2]==0x10, 'manual client must not send telemetry receipts'
                action=data[4];boot,seq,session,_,ident=struct.unpack_from('<5I',data,8)
                self.actions.append(action)
                if action==2:self.running=True
                if action==5:self.running=False
                self.reply({1:1,2:3,3:3,5:6}[action],seq,session,ident,6 if self.running else 4,receipt_capable=False)
                return len(data)
        port=ManualPeer();car=LaptopTestLink(port)
        car.diagnostic=dict(profile=11,acceleration_intent=9,requested_accel_mps2=.2,steering_rad=.1)
        car.set_steering(.15);car.arm();car.refresh()
        self.assertEqual(port.actions,[1,3]) # Attach did not rearm or neutralize.
        self.assertEqual(car.acceleration,.2);self.assertEqual(car.intent,9)
        car.stop();self.assertEqual(port.actions[-1],5);self.assertFalse(port.running)
        self.assertFalse(car.auto_stop_on_exit)

    def test_profile11_startup_and_direction_noise_diagnostics(self):
        body=bytearray(diagnostic(profile=11)[2:-2]);body[104]=27;body[5]=15
        d=Decoder().feed(frame(body))[0]
        self.assertEqual(d['profile'],11);self.assertTrue(d['manual_stop_only'])
        self.assertEqual(d['state'],'STARTUP_TAKEUP')
        self.assertEqual(d['fault'],'SHORT_DIRECTION_NOISE')

    def test_inputs(self):
        self.assertEqual(parse_command('A0.2'),('A',.2))
        action,value=parse_command('SD -19');self.assertEqual(action,'S');self.assertAlmostEqual(value,-math.radians(19))
        car=IntegratedLink(Port())
        for value in [math.nan,math.inf,1.0]:
            with self.assertRaises(ValueError):car.set_acceleration(value)
        with self.assertRaises(ValueError):car.set_steering(.4)
        with self.assertRaises(ValueError):parse_command('A --0.2')

if __name__=='__main__':unittest.main()
