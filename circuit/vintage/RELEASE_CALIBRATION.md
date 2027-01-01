# Factory-selected 160/208 release calibration

Original dbx 160/161 owner's manual, specifications: attack to 63% of
the dB level change, 15/5/3 ms at 10/20/30 dB; release rated 120 dB/s.
Both timings track program envelope. The 120 dB/s rating is a slope,
not a 95% settling time. The 160/161 schematic note identifies R35 and
C15 as matched per drawing 164001; the calibration parts list identifies
22uF +/-0.5uF selected tantalum and 909k R35.

Sources:
- https://adn.harmanpro.com/product_documents/documents/604_1324058562/160-161%20Owners%20Manual_original.pdf
- https://adn.harmanpro.com/product_documents/documents/595_1324058194/160-161%20Calibration%20Procedure_original.pdf

Physical change: keep R35=909k, choose the 22.308uF nominal equivalent
(+1.4%) of the 22uF SSL tantalum timing capacitor. Scale main charge
and all three dielectric-memory capacitances, inverse-scale ESR/loss
resistance; retain the family leakage, nonlinear charge and DA time
constants. Only C15 changes. No new current source, gain reduction
ramp, slew limiter or GR-depth LUT. R35 supplies current into the
208 logarithmic detector; input-dependent transistor currents opposing
this current are retained. The maximum recovery slope depends on
charge current divided by capacitance and logarithmic volts/dB.
Finite residual input reduces net release current, particularly at
small gain-reduction steps, as expected.

ReducedCore retains its existing square-law feedback, floor, and finite
charge-current limit. Its fitted 35.0323548ms state time constant is
scaled by the measured physical capacitance ratio 1.014, giving
35.5228077672ms. The 8x physical reference spot tests at 1/10/40dB
corroborate the 44.1kHz physical sweep, and actual runtime uses 8x
RateBridge. Compare to the frozen original full reference for regressions.
This is a simulation/nominal factory-spec calibration, not a bench
measurement of an individual vintage unit.

RELEASE_CALIBRATION.json contains before and after 1/3/5/10/20/30/40dB
sweeps, 63% recovery time, fitted slope over the 10–70% recovery
interval, input and threshold, zero/finite tail, 8x reference spot
tests and attack regression results. Tests use a +12dBu 1kHz carrier,
120:1, calibrate the threshold for each drive-derived GR depth, and
track the actual VCA control signal (true zero input has no audio
envelope to measure). Finite-tail stimulus is approximately 2dB
below the effective threshold-equivalent level. The real-time
validation now includes the dedicated release rate sweep.

From repo root, reproduce:
  bash mkii/native/vintage/run_release_calibration.sh staging/release-rt reduced
  bash mkii/native/vintage/run_release_calibration.sh staging/release-mna reference
  bash mkii/native/vintage/run_release_calibration.sh staging/release-mna8 reference8

The 8x full reference sweep is an offline, substantially more costly test.
