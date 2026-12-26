"""Profile 9 Pi/Windows API. One serial owner, fixed legacy frames plus 0x14 diagnostics."""
import math
import struct
from car_link import CarLink

FAULTS=('NONE HOST_TIMEOUT ENCODER_STALE CONTROL_TIMING WRONG_DIRECTION OVERSPEED '
        'REVERSE_ENTRY_NO_RESPONSE REVERSE_INTERLOCK DRIVE_WITHOUT_MOTION PWM_WRITE '
        'ACCELERATION_FEEDBACK_STALE BRAKE_RESPONSE_TIMEOUT BRAKE_DECELERATION_EXCESS IMU_STALE RECEIPTS_LOST SHORT_DIRECTION_NOISE').split()
STATES=('DISARMED READY STATIONARY_TARGET FORWARD_SPEED_CONTROL REVERSE_SPEED_CONTROL '
        'DECELERATING_FORWARD DECELERATING_REVERSE STOPPED_DECELERATION_HELD BRAKE_NEUTRAL_TRANSITION '
        'COAST_DECELERATION_SUFFICIENT ACCELERATION_BRAKE_FEEDBACK COAST_BRAKE_INTERVAL_SPENT '
        'COAST_NO_FORWARD_DRIVE_HISTORY REVERSE_DECELERATION_COAST REVERSE_PROBE_ENTRY '
        'REVERSE_ENTRY_FIRST REVERSE_ENTRY_NEUTRAL REVERSE_PROBE REVERSE_SEARCH_NEXT FAULT '
        'FEEDBACK_UNAVAILABLE_HOLD ACCELERATION_UNAVAILABLE_HOLD CONTROL_GAP_HOLD WRONG_DIRECTION_HOLD '
        'NO_MOTION_WARNING REVERSE_ENTRY_NO_RESPONSE_HOLD PWM_WRITE_HOLD STARTUP_TAKEUP STARTUP_HANDOFF').split()
STEERING_MAX=.33161256

def decode_diagnostic(p):
    if len(p)!=128 or p[:4]!=b'\xa5\x5a\x14\x01':
        raise ValueError('Wrong integrated diagnostic frame')
    from protocol import crc16
    if crc16(p[2:126])!=struct.unpack_from('<H',p,126)[0]:raise ValueError('Diagnostic CRC failed')
    flags=struct.unpack_from('<H',p,4)[0]
    profile=struct.unpack_from('<I',p,120)[0]
    recovery=profile==1101
    if flags&~1023 or p[6]>4 or p[107]>1 or (not recovery and p[124:126]!=b'\0\0'):
        raise ValueError('Reserved diagnostic field')
    if recovery and (p[124] not in (0,0x06,0x46) or p[125]>6):
        raise ValueError('Invalid encoder recovery diagnostics')
    values=struct.unpack_from('<12f',p,44)
    if not all(math.isfinite(v) for v in values):
        raise ValueError('Nonfinite diagnostic')
    profile=struct.unpack_from('<I',p,120)[0]
    if profile not in (9,10,11,1101):
        raise ValueError('Wrong integrated firmware profile')
    d=dict(type='integrated',flags=flags,unacked_pairs=p[6],
           boot=struct.unpack_from('<I',p,8)[0],report_us=struct.unpack_from('<Q',p,12)[0],
           source_us=struct.unpack_from('<Q',p,20)[0],accel_fit_start_us=struct.unpack_from('<Q',p,28)[0],
           accel_fit_end_us=struct.unpack_from('<Q',p,36)[0],armed=bool(flags&1),
           output_saturated=bool(flags&8),speed_limited=bool(flags&16),pending_acceleration=bool(flags&32),
           stationary_neutral_ready=bool(flags&64),imu_axes_confirmed=bool(p[107]),profile=profile,manual_stop_only=profile in (10,11,1101),imu_sensor_healthy=bool(flags&256),imu_sample_fresh=bool(flags&512))
    if recovery:
        d.update(encoder_address=p[124] or None,encoder_link_state=('WAITING','SEARCHING','READY','LINE_STUCK','NO_ACK','REGISTER_READ_FAILED','FAST_READ_FAILED')[p[125]],encoder_i2c_controller=0)
    names=('speed_mps','target_mps','requested_accel_mps2','measured_accel_mps2','control_accel_mps2',
           'raw_accel_mps2','raw_control_accel_mps2','pulse_us','servo_us','steering_rad','acceleration_trim_us','feedback_coverage')
    d.update(zip(names,values))
    if not flags&2:d['speed_mps']=None
    if not flags&4:d['control_accel_mps2']=d['raw_control_accel_mps2']=None
    if not flags&128:d['measured_accel_mps2']=d['raw_accel_mps2']=None
    d['speed_kmh']=None if d['speed_mps'] is None else d['speed_mps']*3.6
    d['target_kmh']=d['target_mps']*3.6
    d['motor_rpm']=None if d['speed_mps'] is None else d['speed_mps']*60*8.27/(math.pi*.065)
    d.update(zip(('i2c_errors','timing_gaps','imu_errors'),struct.unpack_from('<3I',p,92)))
    d.update(imu_state=p[104],imu_fault=p[105],state=STATES[p[106]] if p[106]<len(STATES) else 'OTHER',
             fault=FAULTS[p[7]] if p[7]<len(FAULTS) else 'OTHER',parser_errors=struct.unpack_from('<I',p,108)[0],
             tx_drops=struct.unpack_from('<I',p,112)[0],acceleration_intent=struct.unpack_from('<I',p,116)[0])
    return d

class IntegratedLink(CarLink):
    # Existing firmware accepts up to 100 ms. The four-pair guard is unchanged.
    command_horizon_us=100000
    accepted_profiles=(9,)
    command_refresh_required=True
    auto_stop_on_exit=True
    def __init__(self,port,on_event=None):
        super().__init__(port,on_event,speed_details=False)
        self.diagnostic=None
        self.acceleration=0.
        self.steering=0.
        self.intent=0
    def _write(self,packet):
        super()._write(packet)
        if packet[2]==0x10 and self.on_event:
            self.on_event(dict(type='command_tx',action=packet[4],
                sequence=struct.unpack_from('<I',packet,12)[0],
                intent=struct.unpack_from('<I',packet,28)[0],
                created_us=struct.unpack_from('<Q',packet,32)[0],
                deadline_us=struct.unpack_from('<Q',packet,40)[0],
                steering_rad=struct.unpack_from('<f',packet,48)[0],
                acceleration_mps2=struct.unpack_from('<f',packet,52)[0]))
    def poll(self):
        events=super().poll()
        for event in events:
            if event['type']=='integrated':self.diagnostic=event
        return events
    def set_acceleration(self,value):
        if not math.isfinite(value) or abs(value)>.5:raise ValueError('A range is -0.5..+0.5 m/s2')
        self.acceleration=float(value)
        self.intent=(self.intent+1)&0xffffffff or 1
    def set_steering(self,value):
        if not math.isfinite(value) or abs(value)>STEERING_MAX:raise ValueError('Steering range is +/-0.33161256 radians (+/-19 degrees)')
        self.steering=float(value)
    def refresh(self):
        if not self.diagnostic or self.diagnostic['profile'] not in self.accepted_profiles:raise RuntimeError('Upload the matching firmware profile first')
        self.request('set','applied',self.steering,self.acceleration,target=self.intent)


class LaptopTestLink(IntegratedLink):
    """Explicit manual-stop-only firmware. Reconnect does not neutralize outputs."""
    accepted_profiles=(11,)
    command_refresh_required=False
    auto_stop_on_exit=False
    def __init__(self,port,on_event=None):
        super().__init__(port,on_event)
        self.user_acceleration=False;self.user_steering=False
    def set_acceleration(self,value):
        super().set_acceleration(value);self.user_acceleration=True
    def set_steering(self,value):
        super().set_steering(value);self.user_steering=True
    def request(self,*args,**kwargs):
        import time
        end=time.monotonic()+.3
        while self.last_received is None or time.monotonic()-self.last_received>.04:
            if time.monotonic()>=end:raise TimeoutError('No fresh status for manual command')
            self.poll()
        return super().request(*args,**kwargs)
    def arm(self):
        import time
        end=time.monotonic()+3
        while True:
            self.poll()
            if self.diagnostic and self.last_received is not None and time.monotonic()-self.last_received<.04:break
            if time.monotonic()>end:raise TimeoutError('No manual-test firmware status')
        d=self.diagnostic
        if d['profile'] not in self.accepted_profiles:raise RuntimeError('Upload the matching manual firmware; accepted profiles: '+str(self.accepted_profiles))
        # Recover existing intent before attaching. A steering-only command must
        # not silently replace the currently running acceleration request.
        if self.user_acceleration:self.intent=(d['acceleration_intent']+1)&0xffffffff or 1
        else:self.intent=d['acceleration_intent'];self.acceleration=d['requested_accel_mps2']
        if not self.user_steering:self.steering=d['steering_rad']
        self.boot=self.last['boot'];self.sequence=self.last['sequence']
        self.session=(self.last['session']+1)&0xffffffff or 1
        self.request('install','installed')
        if not self.last['flags']&2:self.request('arm','applied')
    def stop(self):
        if self.session is None:
            if self.last is None:raise RuntimeError('STOP cannot be confirmed without ESP status; disconnect motor power')
            if self.last['flags']&2:self.arm()
        super().stop()
        self.user_acceleration=False;self.user_steering=False

class EncoderRecoveryLink(LaptopTestLink):
    """Same manual command semantics, distinct encoder-recovery firmware identity."""
    accepted_profiles=(1101,)
