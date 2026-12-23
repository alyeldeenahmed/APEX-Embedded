"""ESP->Pi receive/decoder test. Does not write receipts, commands, ARM or STOP."""
import argparse
from collections import Counter
from datetime import datetime,timezone
import json
from pathlib import Path
import statistics
import time
from protocol import Decoder
from sensor_events import SensorEvents

class Receiver:
    def __init__(self):
        self.decoder=Decoder();self.sensors=SensorEvents();self.frames=Counter();self.observations=Counter()
        self.pairs=0;self.last_data=None;self.last_timing=None;self.intervals=[];self.last_report=None;self.boot=None
    def feed(self,chunk,received_us):
        result=self.decoder.feed(chunk)
        for event in result:
            self.frames[event['type']]+=1
            if event['type']=='status' and self.boot!=event['boot']:
                self.boot=event['boot'];self.last_report=None
            if event['type']=='data':self.last_data=event
            before=self.sensors.report
            observations=self.sensors.feed(event,received_us)
            self.observations.update(x['sensor'] for x in observations)
            if event['type']=='timing' and self.sensors.boot is not None and self.sensors.report>before:
                self.pairs+=1;self.last_timing=event
                if self.last_report is not None:self.intervals.append(event['report_us']-self.last_report)
                self.last_report=event['report_us']
        return result
    def summary(self,complete_file=False):
        passed=self.pairs>0 and self.frames['status']>0 and self.decoder.crc_errors==0 and self.decoder.header_errors==0
        if complete_file and self.decoder.buffer:passed=False
        return dict(result='PASS' if passed else 'CHECK',scope='receive/decode only; not actuator, ROS or timing acceptance',
                    frames=dict(self.frames),matched_boot_confirmed_pairs=self.pairs,valid_unique_observations=dict(self.observations),
                    crc_errors=self.decoder.crc_errors,header_errors=self.decoder.header_errors,
                    buffered_bytes=len(self.decoder.buffer),pair_rejections=self.sensors.rejected,
                    median_device_report_spacing_ms=statistics.median(self.intervals)/1000 if self.intervals else None,
                    last_decoded_payload=self.last_data,commands_written=0,
                    note='IMU valid observations may be zero while mounting axes remain unconfirmed. Raw payload can still decode correctly.')

def decode_file(path):
    receiver=Receiver()
    with path.open('rb') as source:
        while True:
            chunk=source.read(4096)
            if not chunk:break
            receiver.feed(chunk,time.monotonic_ns()//1000)
    summary=receiver.summary(complete_file=True);print(json.dumps(summary,indent=2));return summary

def main():
    parser=argparse.ArgumentParser(description=__doc__);sub=parser.add_subparsers(dest='mode',required=True)
    offline=sub.add_parser('file');offline.add_argument('path',type=Path)
    sub.add_parser('ports')
    live=sub.add_parser('live');live.add_argument('--port',required=True);live.add_argument('--seconds',type=float,default=30)
    live.add_argument('--output',type=Path,default=Path('pi_receive_01.jsonl'))
    args=parser.parse_args()
    if args.mode=='file':return 0 if decode_file(args.path)['result']=='PASS' else 1
    if args.mode=='ports':
        from serial.tools import list_ports
        for port in list_ports.comports():print(port.device,'|',port.description)
        return 0
    if not 0<args.seconds<=600:parser.error('Use a duration between 0 and 600 seconds')
    import serial
    receiver=Receiver();port=None;error=None;summary_path=args.output.with_suffix('.summary.json')
    if summary_path.exists():parser.error('Choose a new output name; summary already exists')
    print('Receive-only: 921600 baud. Motor battery disconnected; close other serial owners first.')
    print('No serial writes, acknowledgements or actuator commands are sent.')
    with args.output.open('x',encoding='utf-8') as capture:
        try:
            port=serial.Serial(port=None,baudrate=921600,timeout=.02,exclusive=True)
            port.dtr=False;port.rts=False;port.port=args.port;port.open()
            end=time.monotonic()+args.seconds;next_display=0.
            while time.monotonic()<end:
                chunk=port.read(min(4096,max(1,port.in_waiting)))
                if chunk:
                    received=time.monotonic_ns()//1000
                    for event in receiver.feed(chunk,received):
                        capture.write(json.dumps(dict(event,received_monotonic_us=received,host_utc=datetime.now(timezone.utc).isoformat()))+'\n')
                if time.monotonic()>=next_display:
                    print('pairs',receiver.pairs,'CRC errors',receiver.decoder.crc_errors,'frames',dict(receiver.frames))
                    next_display=time.monotonic()+1
        except KeyboardInterrupt:pass
        except (OSError,serial.SerialException) as exc:error=str(exc)
        finally:
            if port is not None:port.close()
    summary=receiver.summary();summary['port']=args.port;summary['capture']=str(args.output)
    if error:summary['result']='CHECK';summary['error']=error
    summary_path.write_text(json.dumps(summary,indent=2)+'\n');print(json.dumps(summary,indent=2))
    print('Saved:',args.output,summary_path)
    return 0 if summary['result']=='PASS' else 1

if __name__=='__main__':raise SystemExit(main())
