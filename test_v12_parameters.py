import json
import math
from pathlib import Path
import unittest
import tempfile
from tools.v12_parameters import estimate_resistance,estimate_back_emf,inventory
from v12_parameter_recorder import parse_line,Summary

def sample(**changes):
    r=dict(type='sample',profile=12,boot=1,sequence=1,report_us=100000,
        actuator_outputs_enabled=False,wheel_speed_valid=True,imu_valid=True,
        speed_mps=0.,speed_kmh=0.,motor_rpm=0.,motor_rad_s=0.,
        ax=0.,ay=0.,az=9.80665,gx=0.,gy=0.,gz=0.,encoder_errors=0)
    r.update(changes);return r

class V12Tests(unittest.TestCase):
    def test_register_keeps_missing_values_explicit_and_original_pins(self):
        r=inventory(Path(__file__).parent/'config/v12_parameters.json')
        self.assertFalse(r['ready_for_powered_v12_control']);self.assertFalse(r['actuator_outputs_enabled'])
        self.assertIn('resistance_ohm',r['missing_or_unverified']);self.assertIn('mass_kg',r['missing_or_unverified'])
        self.assertEqual(r['gpio_map'],dict(encoder_sda=10,encoder_scl=11,imu_sda=8,imu_scl=9,imu_int=7,esc=4,servo=5))
    def test_two_wire_estimate_retains_rotor_variation(self):
        r=estimate_resistance([.4,.5,.6],.2)
        self.assertAlmostEqual(r['median_ohm'],.3);self.assertAlmostEqual(r['minimum_ohm'],.2)
        self.assertIn('PROVISIONAL',r['status'])
    def test_complete_register_does_not_release_collector_as_driving_controller(self):
        data=json.loads((Path(__file__).parent/'config/v12_parameters.json').read_text())
        for p in data['parameters'].values():p.update(value=1.,verified=True)
        data['qualification']={k:True for k in data['qualification']}
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'parameters.json';p.write_text(json.dumps(data));r=inventory(p)
        self.assertTrue(r['parameters_complete']);self.assertFalse(r['ready_for_powered_v12_control'])
    def test_verified_flag_cannot_hide_a_missing_parameter(self):
        data=json.loads((Path(__file__).parent/'config/v12_parameters.json').read_text())
        data['parameters']['resistance_ohm']['verified']=True
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/'parameters.json';p.write_text(json.dumps(data));r=inventory(p)
        self.assertIn('resistance_ohm',r['missing_or_unverified'])
    def test_bad_resistance_measurements_are_rejected(self):
        for readings,lead in [([.1,.2,.3],.3),([.3,.4],.1),([.3,.4,.5],float('nan'))]:
            with self.assertRaises(ValueError):estimate_resistance(readings,lead)
    def test_back_emf_uses_radians_and_copper_drop(self):
        r=estimate_back_emf(3.2,1.,.2,60/(2*math.pi)*1000)
        self.assertAlmostEqual(r['ke_v_per_rad_s'],.003)
        self.assertIn('PROVISIONAL',r['status'])
    def test_impossible_back_emf_is_rejected(self):
        for args in [(1.,10.,.2,1000),(3.,1.,.2,0),(3.,-1.,.2,1000)]:
            with self.assertRaises(ValueError):estimate_back_emf(*args)
    def test_wrong_firmware_and_output_modes_rejected(self):
        for r in [sample(profile=11),sample(actuator_outputs_enabled=True),sample(speed_mps=float('nan')),sample(imu_valid=True,ax=None)]:
            self.assertIsNone(parse_line(json.dumps(r)))
    def test_unavailable_is_not_zero_and_valid_stationary_is_retained(self):
        r=parse_line(json.dumps(sample(wheel_speed_valid=False,speed_mps=None,speed_kmh=None,motor_rpm=None,motor_rad_s=None)))
        self.assertIsNotNone(r);s=Summary();s.observe(r);s.observe(sample(sequence=2,report_us=200000))
        self.assertEqual(s.valid_speed,1);self.assertEqual(s.samples,2);self.assertEqual(s.result()['serial_commands_written'],0)
    def test_new_error_events_are_distinct_from_start_history(self):
        s=Summary();s.observe(sample(encoder_errors=10));s.observe(sample(sequence=2,report_us=200000,encoder_errors=12))
        self.assertEqual(s.result()['initial_counters']['1']['encoder_errors'],10)
        self.assertEqual(s.result()['new_counter_events']['encoder_errors'],2)
        s.observe(sample(sequence=2,report_us=200000,encoder_errors=12));self.assertEqual(s.duplicates,1)

if __name__=='__main__':unittest.main()
