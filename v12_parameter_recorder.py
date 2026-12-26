"""Read-only V12 parameter bench recorder. Never writes commands to the ESP."""
import argparse
from datetime import datetime,timezone
import json
import math
from pathlib import Path
import statistics
import time

def parse_line(line):
    try:r=json.loads(line)
    except (ValueError,UnicodeError):return None
    if not isinstance(r,dict) or r.get('profile')!=12 or r.get('actuator_outputs_enabled') is not False:return None
    if r.get('type')=='config':return r
    if r.get('type')!='sample':return None
    for k in ['boot','sequence','report_us']:
        if not isinstance(r.get(k),int) or isinstance(r[k],bool) or r[k]<0:return None
    for flag,fields in [('wheel_speed_valid',['speed_mps','speed_kmh','motor_rpm','motor_rad_s']),('imu_valid',['ax','ay','az','gx','gy','gz'])]:
        if not isinstance(r.get(flag),bool):return None
        if r[flag] and any(not isinstance(r.get(k),(int,float)) or isinstance(r[k],bool) or not math.isfinite(r[k]) for k in fields):return None
    return r

class Summary:
    def __init__(self):
        self.samples=0;self.valid_speed=0;self.valid_imu=0;self.boots=set();self.last={};self.spacing=[];self.latest=None;self.duplicates=0;self.resets=0
        self.initial_counters={};self.new_counter_events={}
    def observe(self,r):
        if r['type']!='sample':return
        boot=r['boot'];self.samples+=1;self.boots.add(boot)
        previous=self.last.get(boot)
        if previous:
            if r['sequence']<=previous['sequence'] or r['report_us']<=previous['report_us']:
                self.duplicates+=1;return
            self.spacing.append((r['report_us']-previous['report_us'])/1000)
        self.valid_speed+=int(r['wheel_speed_valid']);self.valid_imu+=int(r['imu_valid'])
        for k in ['encoder_errors','encoder_gaps','timing_gaps','imu_read_errors','imu_config_errors','report_drops']:
            value=r.get(k,0)
            if not isinstance(value,int) or value<0:continue
            if previous is None:self.initial_counters.setdefault(str(boot),{})[k]=value
            else:self.new_counter_events[k]=self.new_counter_events.get(k,0)+max(0,value-previous.get(k,value))
        self.last[boot]=r;self.latest=r
    def result(self):
        return dict(scope='V12 read-only acquisition, not motor-model calibration or actuator acceptance',
                    result='RECORDED' if self.samples else 'NO_V12_SAMPLES',samples=self.samples,
                    fresh_speed_rows=self.valid_speed,fresh_imu_rows=self.valid_imu,
                    boots_seen=len(self.boots),duplicate_or_backward_rows=self.duplicates,
                    median_report_spacing_ms=statistics.median(self.spacing) if self.spacing else None,
                    initial_counters=self.initial_counters,new_counter_events=self.new_counter_events,
                    serial_commands_written=0,body_acceleration_qualified=False,
                    note='Device raw IMU health is separate from vehicle axes/calibration. Missing speed is not a valid zero. No motor voltage/current is measured by this firmware.')

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--port',default='COM3');p.add_argument('--seconds',type=float,default=60)
    p.add_argument('--output',type=Path);p.add_argument('--file',type=Path,help='Summarize an existing V12 JSONL without opening a port')
    p.add_argument('--battery-voltage',type=float,help='Actual manually measured battery voltage, metadata only')
    p.add_argument('--mass-kg',type=float,help='Actual weighed complete-car mass, metadata only')
    a=p.parse_args()
    if not math.isfinite(a.seconds) or not 0<a.seconds<=600:p.error('Duration must be 0..600 seconds')
    for value in [a.battery_voltage,a.mass_kg]:
        if value is not None and (not math.isfinite(value) or value<=0):p.error('Measurements must be finite and positive')
    summary=Summary()
    if a.file:
        for line in a.file.read_text(encoding='utf-8').splitlines():
            r=parse_line(line)
            if r:summary.observe(r)
        print(json.dumps(summary.result(),indent=2));return 0 if summary.samples else 1
    import serial
    out=a.output or Path('captures')/('v12_parameters_'+datetime.now().strftime('%Y%m%d_%H%M%S_%f')+'.jsonl')
    out.parent.mkdir(parents=True,exist_ok=True)
    if out.exists() or out.with_suffix('.summary.json').exists():p.error('Choose a new capture filename')
    print('V12 PARAMETER BENCH: disconnect motor battery and ESC/servo signal leads. Close Arduino Serial Monitor.')
    print('Reading',a.port,'at 115200 baud; no commands are written. Saving',out)
    port=None;error=None;ignored=0;buffer=bytearray()
    with out.open('x',encoding='utf-8') as f:
        f.write(json.dumps(dict(type='capture_metadata',profile=12,created_utc=datetime.now(timezone.utc).isoformat(),
            supplied_battery_voltage_v=a.battery_voltage,supplied_mass_kg=a.mass_kg,measurements='manually supplied metadata; not read through ESP',serial_commands_written=0))+'\n')
        try:
            port=serial.Serial(port=None,baudrate=115200,timeout=.05)
            port.dtr=False;port.rts=False;port.port=a.port;port.open()
            end=time.monotonic()+a.seconds;display_at=0
            while time.monotonic()<end:
                buffer.extend(port.read(min(4096,max(1,port.in_waiting))))
                if len(buffer)>16384:buffer.clear();ignored+=1
                while b'\n' in buffer:
                    line,_,buffer=buffer.partition(b'\n');r=parse_line(line)
                    if not r:ignored+=1;continue
                    r['received_monotonic_us']=time.monotonic_ns()//1000
                    r['host_utc']=datetime.now(timezone.utc).isoformat();f.write(json.dumps(r,allow_nan=False)+'\n');summary.observe(r)
                if time.monotonic()>=display_at:
                    r=summary.latest
                    if r:
                        speed=f"{r['speed_mps']:+.3f} m/s ({r['speed_kmh']:+.2f} km/h)" if r['wheel_speed_valid'] else 'UNAVAILABLE'
                        print('Speed',speed,'| raw IMU fresh',r['imu_valid'],'| encoder errors',r.get('encoder_errors'),'| outputs DISABLED')
                    else:print('Waiting for V12 JSON. Correct sketch and 115200 baud required.')
                    display_at=time.monotonic()+1
        except KeyboardInterrupt:pass
        except (OSError,serial.SerialException) as e:error=str(e)
        finally:
            if port is not None:port.close()
    result=summary.result();result['ignored_lines']=ignored
    if error:result['serial_error']=error
    out.with_suffix('.summary.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
    return int(bool(error) or not summary.samples)

if __name__=='__main__':raise SystemExit(main())
