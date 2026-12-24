"""Export selected fault-free diagnostic readings without editing raw captures.

Selection is deliberately narrower than successful JSON decoding. Cumulative
timing-gap history is preserved; an old gap is not relabelled as zero.
No hardware access is performed.
"""
import argparse
import csv
from datetime import datetime
import hashlib
import json
import math
from pathlib import Path

ZERO_COUNTERS = ('i2c_errors', 'imu_errors', 'parser_errors', 'tx_drops')
EVENT_COUNTERS = ZERO_COUNTERS + ('timing_gaps',)
FIELDS = ('source_file', 'profile', 'boot', 'segment', 'elapsed_s', 'report_us',
          'source_us', 'armed', 'state', 'fault', 'intent', 'speed_mps',
          'speed_kmh', 'target_mps', 'requested_accel_mps2',
          'measured_accel_mps2', 'control_accel_mps2', 'pulse_us', 'servo_us',
          'steering_rad', 'feedback_coverage', 'imu_state', 'imu_fault',
          'imu_sample_fresh', 'imu_axes_confirmed', 'i2c_errors', 'imu_errors',
          'parser_errors', 'tx_drops', 'timing_gaps_since_boot')


def finite(value):
    return value is not None and isinstance(value, (float, int)) and math.isfinite(value)


def select_records(records, source_name):
    selected = []
    previous = None
    quiet_since = None
    first_report = None
    last_source = None
    last_selected_report = None
    segment = 0
    total = 0
    baseline_timing_gaps = None
    for r in records:
        if r.get('type') != 'integrated':
            continue
        total += 1
        now = r['report_us']
        if first_report is None:
            first_report = now
            baseline_timing_gaps = r.get('timing_gaps', 0)
        reset = previous is None or r['boot'] != previous['boot'] or now <= previous['report_us']
        if reset:
            quiet_since = now
            last_source = None
            last_selected_report = None
        changed = previous is not None and not reset and any(
            r.get(k, 0) != previous.get(k, 0) for k in EVENT_COUNTERS)
        if changed or r.get('fault') != 'NONE':
            quiet_since = now
        previous = r
        valid = (
            r.get('profile') in (9, 10, 11) and
            r.get('fault') == 'NONE' and r.get('imu_state') == 4 and
            r.get('imu_fault') == 0 and r.get('imu_sample_fresh') is True and
            all(r.get(k, 0) == 0 for k in ZERO_COUNTERS) and
            finite(r.get('speed_mps')) and r.get('source_us', 0) > 0 and
            0 <= now-r['source_us'] <= 250000 and
            .8 <= r.get('feedback_coverage', 0) <= 1.001 and
            quiet_since is not None and now-quiet_since >= 1000000 and
            (last_source is None or r['source_us'] > last_source)
        )
        if not valid:
            continue
        if last_selected_report is None or now-last_selected_report > 150000:
            segment += 1
        out = dict(source_file=source_name, profile=r['profile'], boot=r['boot'],
                   segment=segment, elapsed_s=(now-first_report)/1e6,
                   report_us=now, source_us=r['source_us'], armed=r['armed'],
                   state=r['state'], fault=r['fault'], intent=r['acceleration_intent'],
                   speed_mps=r['speed_mps'], speed_kmh=r['speed_mps']*3.6,
                   imu_state=r['imu_state'], imu_fault=r['imu_fault'],
                   imu_sample_fresh=r['imu_sample_fresh'],
                   imu_axes_confirmed=r['imu_axes_confirmed'],
                   timing_gaps_since_boot=r.get('timing_gaps', 0))
        for k in ('target_mps', 'requested_accel_mps2', 'measured_accel_mps2',
                  'control_accel_mps2', 'pulse_us', 'servo_us', 'steering_rad',
                  'feedback_coverage', *ZERO_COUNTERS):
            value = r.get(k)
            out[k] = value if value is None or not isinstance(value, float) or math.isfinite(value) else None
        selected.append(out)
        last_source = r['source_us']
        last_selected_report = now
    return selected, dict(total_diagnostic_records=total, retained_records=len(selected),
                          excluded_records=total-len(selected),
                          timing_gaps_at_capture_start=baseline_timing_gaps)


def load_capture(path):
    rows = []
    malformed = 0
    with Path(path).open(encoding='utf-8') as f:
        for line in f:
            if not line.strip():
                continue
            try:
                rows.append(json.loads(line))
            except ValueError:
                malformed += 1
    return rows, malformed


def export(paths, output):
    output = Path(output)
    output.mkdir(parents=True, exist_ok=True)
    all_selected = []
    manifest = []
    for path in paths:
        path = Path(path)
        rows, malformed = load_capture(path)
        selected, counts = select_records(rows, path.name)
        all_selected.extend(selected)
        manifest.append(dict(file=path.name, sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                             malformed_lines=malformed, profiles=sorted(set(
                                 r['profile'] for r in rows if r.get('type') == 'integrated')),
                             **counts))
    with (output/'fault_free_diagnostics.csv').open('w', newline='', encoding='utf-8') as f:
        writer = csv.DictWriter(f, fieldnames=FIELDS)
        writer.writeheader()
        writer.writerows(all_selected)
    rules = dict(
        schema='apex.selected_fault_free_readings.v1',
        raw_captures_modified=False,
        filter='Active fault NONE; IMU ready/fresh; finite valid speed; source age <=250ms; coverage 80..100.1%; zero I2C/IMU/parser/TX counters; one second without warning/counter change; advancing source time.',
        timing_history='The cumulative timing-gap count can be nonzero before the selected interval. It is preserved in the CSV. Any change starts a new one-second exclusion. These are fault-free selected readings, not a claim that an entire raw run had no faults.',
        plotting='Do not connect points across source_file/boot/segment boundaries. No interpolation or fabricated replacement readings.',
        units='Speed: nominal encoder-derived wheel m/s and km/h. Acceleration: filtered encoder-derived m/s2. Steering: commanded equivalent road-wheel rad. PWM: reported software us.',
        version_policy='Preserve the profile recorded in each capture. Profiles 9 and 10 are not V11 hardware validation.',
        sources=manifest,
        retained_records=len(all_selected),
        moving_definition='armed and abs(speed_mps)>0.05',
        moving_records=sum(r['armed'] and abs(r['speed_mps'])>.05 for r in all_selected))
    (output/'selection_manifest.json').write_text(json.dumps(rules, indent=2)+'\n', encoding='utf-8')
    return all_selected, rules


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--input', action='append', type=Path, required=True,
                    help='Actual JSONL capture; repeat for multiple files')
    ap.add_argument('--output', type=Path, required=True)
    args = ap.parse_args()
    rows, _ = export(args.input, args.output)
    print('Exported', len(rows), 'selected readings. Raw recordings unchanged.')


if __name__ == '__main__':
    main()
