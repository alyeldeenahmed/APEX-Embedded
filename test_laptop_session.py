import unittest
from queue import Queue
from laptop_session import SessionPump,refresh_due,finish_link

class Clock:
    def __init__(self):self.t=0.
    def __call__(self):return self.t
class Peer:
    def __init__(self,clock):
        self.clock=clock;self.session=1;self.diagnostic={'report_us':1};self.acceleration=.2;self.steering=0
        self.last_status=0.;self.previous_deadline=.100;self.sends=[];self.stops=0
    def poll(self):
        self.clock.t+=.003;self.diagnostic={'report_us':int(self.clock.t*1e6)+1}
    def refresh(self):
        # Simulate a 30 ms transaction. Delay is in the same range observed
        # on this laptop; the lease was based on the previous ESP response.
        created=self.last_status
        self.clock.t+=.015
        if self.clock.t>=self.previous_deadline:raise RuntimeError('set returned not_armed')
        self.last_status=self.clock.t;self.previous_deadline=created+.100
        self.sends.append(self.clock.t);self.clock.t+=.015
    def stop(self):self.stops+=1;self.session=None
    def set_acceleration(self,a):self.acceleration=a
    def set_steering(self,s):self.steering=s
    def arm(self):self.session=1;self.last_status=self.clock.t;self.previous_deadline=self.clock.t+.1

class Tests(unittest.TestCase):
    def test_response_wait_is_inside_refresh_period(self):
        self.assertAlmostEqual(refresh_due(1,1.015),1.020)
        self.assertAlmostEqual(refresh_due(1,1.035),1.035)
    def test_delayed_responses_without_display_consumer(self):
        clock=Clock();peer=Peer(clock);events=[];commands=Queue()
        pump=SessionPump(peer,commands,events.append,clock=clock)
        for _ in range(400):pump.step()
        self.assertGreater(clock.t,10)
        self.assertGreater(len(peer.sends),300)
        self.assertLess(max(b-a for a,b in zip(peer.sends,peer.sends[1:])),.04)
        # Nothing consumed or printed these events, so display/disk work
        # cannot introduce a synchronous serial wait in this design.
        self.assertGreater(len(events),300)
        commands.put('STOP');pump.step();self.assertEqual(peer.stops,1)
        before=len(peer.sends)
        for _ in range(100):pump.step()
        self.assertEqual(len(peer.sends),before)
    def test_slow_ui_does_not_change_serial_pump(self):
        clock=Clock();peer=Peer(clock);queue=Queue();events=Queue()
        pump=SessionPump(peer,queue,events.put,clock=clock)
        for _ in range(120):pump.step()
        queue.put('S 0.1');pump.step()
        self.assertEqual(peer.steering,.1)
        self.assertEqual(peer.acceleration,.2)
        queue.put('QUIT');pump.step();self.assertTrue(pump.quit)
    def test_manual_mode_no_periodic_refresh_and_no_stop_on_exit(self):
        clock=Clock();peer=Peer(clock);peer.command_refresh_required=False;peer.auto_stop_on_exit=False
        peer.previous_deadline=10000
        commands=Queue();pump=SessionPump(peer,commands,lambda e:None,clock=clock)
        for _ in range(100):pump.step()
        self.assertEqual(peer.sends,[])
        commands.put('A 0.2');pump.step();self.assertEqual(len(peer.sends),1)
        for _ in range(100):pump.step()
        self.assertEqual(len(peer.sends),1)
        finish_link(peer);self.assertEqual(peer.stops,0)
        commands.put('STOP');pump.step();self.assertEqual(peer.stops,1)

    def test_old_post_response_wait_reproduces_expiry(self):
        clock=Clock();peer=Peer(clock)
        with self.assertRaisesRegex(RuntimeError,'not_armed'):
            for _ in range(20):
                peer.poll();peer.refresh();clock.t+=.020

if __name__=='__main__':unittest.main()
