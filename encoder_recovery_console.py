"""Manual laptop V11.1 encoder-recovery console: serial worker owns COM3; main thread handles display/files."""
import argparse
from datetime import datetime,timezone
import json
from pathlib import Path
from queue import Queue,Empty
from threading import Thread
import time
from integrated_link import EncoderRecoveryLink as LaptopTestLink
from laptop_session import HELP,SessionPump,parse_command,finish_link

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--port',default='COM3');args=ap.parse_args()
    import serial
    captures=Path(__file__).resolve().parent/'captures';captures.mkdir(exist_ok=True)
    stamp=datetime.now().strftime('%Y%m%d_%H%M%S_%f');base=captures/('integrated_'+stamp)
    journal=base.with_suffix('.jsonl').open('x',encoding='utf-8')
    commands=Queue();events=Queue();records=[]
    def emit(event):
        events.put(dict(event,host_utc=datetime.now(timezone.utc).isoformat(),host_monotonic=time.monotonic()))
    def keyboard():
        while True:
            try:commands.put(input())
            except (EOFError,KeyboardInterrupt):commands.put('QUIT');return
    def serial_worker():
        link=port=None
        try:
            port=serial.Serial(port=None,baudrate=921600,timeout=.003,write_timeout=.04,exclusive=True)
            port.dtr=False;port.rts=False;port.port=args.port;port.open()
            time.sleep(2);port.reset_input_buffer();link=LaptopTestLink(port,on_event=emit)
            pump=SessionPump(link,commands,emit)
            while not pump.quit:pump.step()
        except Exception as error:emit(dict(type='end',reason=str(error)))
        finally:
            if link:
                try:finish_link(link)
                except Exception as error:emit(dict(type='stop_result',reason=str(error)))
            if port:
                try:port.close()
                except Exception:pass
            emit(dict(type='worker_finished'))
    print('V11.1 ENCODER RECOVERY: upload firmware/laptop_encoder_recovery/laptop_encoder_recovery.ino first. Expected profile 1101.')
    print('NO AUTOMATIC SOFTWARE STOP. With ESP powered, communication loss and closing this window do not stop outputs.')
    print('Type STOP before QUIT. Keep wheels raised and motor-power disconnection accessible.')
    print('Close Arduino Serial Monitor and other COM3 clients. Serial baud is 921600.')
    print('Keep wheels raised for the next test. Commands are refreshed by a separate serial worker.')
    print(HELP);print('Recording:',base.with_suffix('.jsonl'))
    worker=Thread(target=serial_worker,daemon=True);worker.start();Thread(target=keyboard,daemon=True).start()
    latest_imu=diagnostic=None;finished=False;next_display=0.
    def record(event):
        nonlocal latest_imu,diagnostic,finished
        journal.write(json.dumps(event)+'\n');records.append(event)
        if event['type']=='data':latest_imu=event
        if event['type']=='integrated':diagnostic=event
        if event['type']=='message':print(event['text'])
        if event['type']=='end':print('Session ended:',event['reason'])
        if event['type']=='worker_finished':finished=True
    try:
        while not finished or not events.empty():
            try:record(events.get(timeout=.02))
            except Empty:pass
            now=time.monotonic();d=diagnostic
            if now>=next_display and d:
                def num(value,places=3):return 'NA' if value is None else f'{value:+.{places}f}'
                limit=' | OUTPUT LIMITED' if d['output_saturated'] else ''
                queued=' | DIRECTION QUEUED' if d['pending_acceleration'] else ''
                label='warning' if d.get('manual_stop_only') else 'fault'
                print(f"Speed {num(d['speed_mps'])} m/s ({num(d['speed_kmh'],2)} km/h) | target {num(d['target_kmh'],2)} km/h | a_req {num(d['requested_accel_mps2'],2)} | a_meas {num(d['measured_accel_mps2'])}, feedback {num(d['control_accel_mps2'])} | ESC {d['pulse_us']:.1f} us | steer {d['steering_rad']:+.3f} rad / {d['servo_us']:.1f} us | {d['state']} | {label} {d['fault']}{limit}{queued}")
                if latest_imu and d['imu_sample_fresh']:
                    print('IMU accel m/s2:',tuple(round(x,3) for x in latest_imu['accel']),'gyro rad/s:',tuple(round(x,3) for x in latest_imu['gyro']),f"| state {d['imu_state']} fault {d['imu_fault']} | axes confirmed {d['imu_axes_confirmed']} | encoder errors {d['i2c_errors']} gaps {d['timing_gaps']}")
                elif latest_imu:print('IMU UNAVAILABLE/STALE | state',d['imu_state'],'fault',d['imu_fault'])
                if d.get('profile')!=1101:print('WRONG FIRMWARE: expected profile 1101. Upload the new sketch; original V11 is profile 11.')
                address=d.get('encoder_address');address_text='none' if address is None else f'0x{address:02X}'
                print('ENCODER I2C0 SDA10/SCL11 | address',address_text,'| link',d.get('encoder_link_state','OLD_FIRMWARE'),'| read errors',d['i2c_errors'],'| timing gaps',d['timing_gaps'])
                if latest_imu:print('ENCODER motor RPM',num(d['motor_rpm'],1),'| signed accumulated ticks',latest_imu['enc_ticks'],'| observed coverage',f"{d['feedback_coverage']:.1%}")
                next_display=now+.5;journal.flush()
    except KeyboardInterrupt:
        commands.put('QUIT')
    finally:
        commands.put('QUIT');worker.join(timeout=1.0)
        while not events.empty():record(events.get_nowait())
        journal.close();target=base.with_suffix('.json')
        target.write_text(json.dumps(dict(schema='apex.manual_laptop.v11_encoder_recovery',hardware_acceptance=False,records=records),indent=2)+'\n',encoding='utf-8')
        print('Saved:',target)
        print('Console closed. If STOP was not confirmed, ESP outputs can remain active; disconnect motor power.')

if __name__=='__main__':main()
