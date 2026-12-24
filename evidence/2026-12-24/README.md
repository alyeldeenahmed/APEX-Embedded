# Evidence for the full embedded report

`original_v11_source_manifest.json` identifies the restored, byte-identical original V11 firmware. `python_tests.txt` and `local_verification.json` record current local checks. Full C++ checks and all ten ESP profiles are independently run by GitHub Actions on the published source revision.

`github_ci_result.json` permanently records the fresh passing run 51642325900 and tested software commit. All six C++ suites, packet/receipt checks and ten ESP builds passed. That tested source had normalized line endings; the final archive-preserving source restores CRLF without code changes and is checked by its own workflow.

`measurements/fault_free_diagnostics.csv` contains only qualifying actual readings selected by `tools/export_fault_free_evidence.py`. Read `selection_manifest.json` for source hashes and exclusions. These are selected clean intervals, not a claim of fault-free whole runs. Historical cumulative timing-gap counts remain visible. No new gap or warning is allowed within the preceding one-second quiet period. Do not join different segments, files or boots in plots.

The recorded profile is authoritative: profiles 9/10 provide moving observations; the retained V11 records are stationary only. They do not certify V11 driving or loaded acceleration performance. `imu_selection.json` defines the separate strict clean-IMU filter. All IMU values remain raw scaled SI with gravity and gyro bias retained.

No raw captures were modified. Source file names and SHA-256 hashes are provided without local personal paths. Raw captures are kept privately by the project owner. Numerical summaries are in `report_summary.json`; tables/plots show only these selected readings.
