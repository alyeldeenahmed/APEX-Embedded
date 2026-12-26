"""Offline parameter inventory and explicitly provisional estimates. No hardware I/O."""
import argparse
import json
import math
from pathlib import Path
import statistics

ROOT=Path(__file__).resolve().parents[1]

def finite_positive(value,name):
    if not math.isfinite(value) or value<=0:raise ValueError(name+' must be finite and positive')
    return value

def estimate_resistance(readings,lead_ohm):
    if not math.isfinite(lead_ohm) or lead_ohm<0:raise ValueError('Lead resistance must be finite and nonnegative')
    corrected=[finite_positive(x-lead_ohm,'Corrected resistance') for x in readings]
    if len(corrected)<3:raise ValueError('Record at least three different rotor positions')
    return dict(status='PROVISIONAL_TWO_WIRE_ESTIMATE',median_ohm=statistics.median(corrected),
                minimum_ohm=min(corrected),maximum_ohm=max(corrected),rotor_positions=len(corrected),
                note='Brush/contact and lead uncertainty remain. Not automatic calibration approval.')

def estimate_back_emf(voltage,current,resistance,rpm):
    for value,name in [(voltage,'Measured motor voltage'),(resistance,'Resistance'),(rpm,'Motor RPM')]:finite_positive(value,name)
    if not math.isfinite(current) or current<0:raise ValueError('Motor current must be finite and nonnegative')
    omega=rpm*2*math.pi/60
    emf=voltage-current*resistance
    finite_positive(emf,'Back EMF after resistance drop')
    return dict(status='PROVISIONAL_STEADY_FORWARD_ESTIMATE',omega_rad_s=omega,
                ke_v_per_rad_s=emf/omega,kt_ideal_si_nm_a=emf/omega,
                note='Steady, time-matched MOTOR-terminal voltage/current/RPM required. Ideal SI Kt=Ke; brush drop, friction and uncertainty are not resolved. No battery-voltage substitution or automatic approval.')

def inventory(path):
    data=json.loads(path.read_text())
    missing=[k for k,v in data['parameters'].items() if not v['verified'] or
             not isinstance(v.get('value'),(int,float)) or isinstance(v.get('value'),bool) or
             not math.isfinite(v['value']) or v['value']<=0 or
             (k=='drivetrain_efficiency' and v['value']>1)]
    gates=[k for k,v in data['qualification'].items() if not v]
    return dict(stage=data['stage'],actuator_outputs_enabled=data['actuator_outputs_enabled'],
                gpio_map=data['gpio_map'],parameters=data['parameters'],missing_or_unverified=missing,
                open_qualification=gates,parameters_complete=not missing and not gates,
                ready_for_powered_v12_control=False,
                release_note='Phase 1 is a collector/model foundation. Completing the register does not implement or release powered V12 control.')

def main():
    p=argparse.ArgumentParser(description=__doc__);sub=p.add_subparsers(dest='mode',required=True)
    x=sub.add_parser('status');x.add_argument('--config',type=Path,default=ROOT/'config/v12_parameters.json')
    x=sub.add_parser('resistance');x.add_argument('--lead-ohm',type=float,required=True);x.add_argument('--readings-ohm',type=float,nargs='+',required=True)
    x=sub.add_parser('back-emf');x.add_argument('--motor-voltage',type=float,required=True);x.add_argument('--motor-current',type=float,required=True);x.add_argument('--resistance-ohm',type=float,required=True);x.add_argument('--rpm',type=float,required=True)
    a=p.parse_args()
    try:
        result=inventory(a.config) if a.mode=='status' else (estimate_resistance(a.readings_ohm,a.lead_ohm) if a.mode=='resistance' else estimate_back_emf(a.motor_voltage,a.motor_current,a.resistance_ohm,a.rpm))
    except (ValueError,KeyError) as e:p.error(str(e))
    print(json.dumps(result,indent=2));return 0

if __name__=='__main__':raise SystemExit(main())
