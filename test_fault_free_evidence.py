import unittest
from tools.export_fault_free_evidence import select_records


def row(t, source=None, **changes):
    r = dict(type='integrated', profile=11, boot=1, report_us=t,
             source_us=t-1000 if source is None else source,
             fault='NONE', imu_state=4, imu_fault=0, imu_sample_fresh=True,
             imu_axes_confirmed=False, i2c_errors=0, imu_errors=0,
             parser_errors=0, tx_drops=0, timing_gaps=0, speed_mps=.4,
             feedback_coverage=1., armed=True, state='FORWARD_SPEED_CONTROL',
             acceleration_intent=1, pulse_us=1570, target_mps=.4,
             requested_accel_mps2=0, measured_accel_mps2=0,
             control_accel_mps2=0, servo_us=1500, steering_rad=0)
    r.update(changes)
    return r


class FaultFreeTests(unittest.TestCase):
    def test_initial_stability_and_valid_zero(self):
        rows, _ = select_records([row(10000), row(1010000, speed_mps=0)], 'actual.jsonl')
        self.assertEqual(len(rows),1)
        self.assertEqual(rows[0]['speed_mps'],0)

    def test_active_fault_and_nonzero_error_counter_are_excluded(self):
        for bad in [dict(fault='ENCODER_STALE'),dict(i2c_errors=1),dict(imu_fault=1),dict(imu_sample_fresh=False),dict(speed_mps=None)]:
            rows, _ = select_records([row(10000),row(2010000,**bad)],'x')
            self.assertEqual(rows,[])

    def test_old_timing_history_is_preserved_and_new_gap_excluded(self):
        rows, _ = select_records([row(10000,timing_gaps=1),row(1010000,timing_gaps=1),row(1110000,timing_gaps=2)],'x')
        self.assertEqual(len(rows),1)
        self.assertEqual(rows[0]['timing_gaps_since_boot'],1)

    def test_duplicate_and_stale_sources_are_excluded(self):
        rows, _ = select_records([row(10000),row(1010000,source=1000000),row(1110000,source=1000000),row(2110000,source=1000000)],'x')
        self.assertEqual(len(rows),1)

    def test_version_and_gap_boundaries_are_not_hidden(self):
        rows, _ = select_records([row(10000,profile=10),row(1010000,profile=10),row(1410000,profile=10)],'old.jsonl')
        self.assertEqual([r['profile'] for r in rows],[10,10])
        self.assertNotEqual(rows[0]['segment'],rows[1]['segment'])


if __name__ == '__main__':
    unittest.main()
