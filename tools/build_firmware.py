"""Compile only: never upload or open a serial port."""
import json
from pathlib import Path
import subprocess
import argparse

ROOT = Path(__file__).resolve().parents[1]
config = json.loads((ROOT / "firmware/build-config.json").read_text())
parser=argparse.ArgumentParser(description=__doc__)
mode=parser.add_mutually_exclusive_group()
mode.add_argument('--encoder-recovery',action='store_true',help='V11.1 full integrated laptop firmware with original GPIOs and reworked encoder I2C')
mode.add_argument('--v12-parameters',action='store_true',help='V12 read-only parameter collection, original V11 pins, no actuator outputs')
mode.add_argument('--laptop-manual',action='store_true',help='Explicit manual-stop-only laptop test profile 11, no automatic disarm')
mode.add_argument('--integrated',action='store_true',help='Profile 9 closed-loop motor, steering, IMU, encoder and binary Pi transport')
mode.add_argument('--encoder-bench',action='store_true',help='Read-only MT6701 I2C hand-turn test, no actuator output')
mode.add_argument('--imu',action='store_true',help='Binary telemetry with MPU-6050')
mode.add_argument('--bench',action='store_true',help='Standalone CSV IMU test, no binary packets')
mode.add_argument('--vehicle',action='store_true',help='Integrated IMU, encoder, command endpoint; outputs disabled by default')
parser.add_argument('--address',choices=['0x68','0x69'],default='0x68')
parser.add_argument('--telemetry-hz',type=int,choices=[100,200],default=100)
parser.add_argument('--wheel-diagnostics-v2',action='store_true',help='Opt-in proposed timing v2; peer acceptance required')
parser.add_argument('--enable-outputs',action='store_true',help='Vehicle PWM profile; calibration and explicit ARM still required')
args=parser.parse_args()
if (args.integrated or args.laptop_manual or args.v12_parameters or args.encoder_recovery) and args.telemetry_hz!=100: parser.error('This profile does not support a 200 Hz override')
if args.wheel_diagnostics_v2 and not args.vehicle: parser.error('Diagnostics require --vehicle')
if args.enable_outputs and not args.vehicle: parser.error('Physical outputs require --vehicle')
flags=f'-DAPEX_IMU_ADDRESS={args.address} -DAPEX_TELEMETRY_HZ={args.telemetry_hz}'
if args.imu or args.bench or args.vehicle: flags+=' -DAPEX_USE_MPU6050=1'
flags+=f' -DAPEX_VEHICLE={int(args.vehicle)}'
flags+=f' -DAPEX_ENABLE_OUTPUTS={int(args.enable_outputs)}'
if args.bench: flags+=' -DAPEX_IMU_BENCH=1'
if args.wheel_diagnostics_v2: flags+=' -DAPEX_WHEEL_DIAGNOSTICS_V2=1'
if args.integrated or args.laptop_manual or args.v12_parameters or args.encoder_recovery: flags=f'-DAPEX_IMU_ADDRESS={args.address}'
extra=['--build-property','build.extra_flags='+flags]
output='vehicle' if args.vehicle else ('imu-bench' if args.bench else ('imu' if args.imu else 'simulation'))
if args.encoder_bench: output='encoder-i2c-bench'
if args.integrated: output='integrated-car'
if args.laptop_manual: output='laptop-manual'
if args.v12_parameters: output='v12-parameters'
if args.encoder_recovery: output='laptop-encoder-recovery'
if args.enable_outputs: output+='-outputs'
if args.wheel_diagnostics_v2: output+='-wheel-v2'
if args.telemetry_hz!=100: output+=f'-{args.telemetry_hz}hz'
sketch='firmware/telemetry_demo'
for selected,folder in [(args.laptop_manual,'laptop_manual'),(args.integrated,'integrated_car'),
                        (args.encoder_bench,'mt6701_i2c_bench'),(args.v12_parameters,'v12_parameter_bench'),
                        (args.encoder_recovery,'laptop_encoder_recovery')]:
    if selected:sketch='firmware/'+folder
subprocess.run(["arduino-cli", "compile", "--fqbn", config["fqbn"], *extra,
                "--warnings", "all", "--output-dir", str(ROOT / 'build' / output),
                str(ROOT / sketch)], check=True)
