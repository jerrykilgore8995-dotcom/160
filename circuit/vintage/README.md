# 160 MKII — original 200/208 engineering branch

This branch ports the existing December 31 pass-9 original-module circuit into
the existing MKII native VST3 processing pipeline; the legacy branch and plugin
UI are untouched. The old THAT2181 / THAT4301 path and old output-EQ correction
are not selected by the vintage runtime. See BASELINE.md for provenance and
prior results, and MEASUREMENTS.json for tests of this port.

## Physical configuration

- X200 is the model 200 discrete transistor/JFET module, with its input load,
  control and symmetry trim and current-to-voltage stage.
- X208 is the model 208 transistor array and two compensated LM301 die candidates,
  with 23.2k input, 909k release/reference resistor, original diode and trim, and
  C15 = 22uF tantalum. Initial C15 sensitivity profile: 21.89uF main, 0.11uF
  absorption, 1.818M absorption resistance, 1 ohm ESR, 1G leakage. These are
  provisional part parameters; not an extracted vintage capacitor model.
  The current C15 uses the SSL V19 tantalum network described below.
- Threshold, ratio and makeup drive the actual board potentiometer segments.
  Factory trim and logarithmic VCA/RMS laws give the initial mapping. Makeup
  accounts for pot Thevenin loading. There is no attack/release envelope LUT.
- CAP_FILM and CAP_ELEC use actual nonlinear charge equations plus ESR, leakage
  and dielectric loss. PET and aluminum coefficients are reused surrogate
  fits from the prior passive bench, not claimed to be original manufacturer
  measurements. Other tantalum coupling caps originally retained linear charge + ESR; C21 and C35 now use the SSL V19 bounded nonlinear tantalum model and C12 the SSL V19 WIMA MKP model (see upgrade below).
- Runtime noise is generated at the actual circuit nodes, including Johnson
  noise, bias-dependent resistor excess noise, bipolar/diode shot noise,
  JFET gate shot and channel thermal noise, and reduced power-supply dynamics.
  The factory BOM identifies resistor tolerances, not the noise index of
  each original specimen; the documented material profiles are estimates.
  See NOISE_VALIDATION.md for source parameters, measured residuals and limits.
  Deterministic probes leave stochastic noise disabled unless requested.
- Output OA6 is the compensated LM301 die candidate with complementary BC341
  and BC361, original feedback/bootstrap and actual 600-ohm load. The runtime
  uses a reduced full-wave supply/regulated-rail model; startup/mute and
  the complete LM723/negative pass-device circuit are not in the live deck.
  Reference board bias comes from
  the prior pass-9 physical mains simulation; it is a numerical initialization,
  not a newly measured operating point. The meter's electrical load remains.
- The initial flattened native circuit had 578 unknowns; the expanded passive
  circuit has 638 unknowns, 98 BJTs, 40 diodes, 12 JFETs, 292 resistors and
  102 capacitors (including macro subcircuit elements).
  RC4558 and TL082 remain engineering macro-models. Some Gummel-Poon parameters
  are not stamped by the native solver; generator reports them.

## Measured locally (initial 200/208 integration, before SSL audio-cap upgrade)

1 kHz, isolated 208, -20 dB relative to .55 Vrms initial level, C15 above,
63%-of-measured-step attack and central release regression:

| Input step | Detector attack | Detector release | Factory attack nominal |
|---|---:|---:|---:|
| 10 dB | 14.9533 ms | 86.6747 dB/s | 15 ms |
| 20 dB | 6.4561 ms | 113.153 dB/s | 5 ms |
| 30 dB | 2.8395 ms | 121.584 dB/s | 3 ms |

Ideal 22uF comparison for 20 dB: 6.4223 ms, 112.7614 dB/s. The discrepancy is
not removed by C15 ESR/absorption. Factory attack nominal and standalone
detector test are related but not identical procedures. No fabricated fit.

Native 44.1k, 0.2 s 1 kHz trials: output last 0.1 s RMS at ratio 1:1
and 4:1 respectively: .0864889/.0224874 for .1259 peak, .34336/.032308 for
.5 peak. Corresponding gain reductions ~11.70 and 20.53 dB by audio level;
effective 4:1 slope across those voltages is about 3.8:1. All five trials
had zero failed solves. The loaded makeup pot maps +6 dB to 5.9998 dB measured. Offline 8-block MKII pipeline (with noise) passed
with zero failures. 512-sample timing with nonlinear passive models and no
noise: ~72-276ms on this runner, rather than the 11.61ms deadline. Do not
release as a live real-time plugin.

## Recreate tests (Linux)

From repository root, with Python, NumPy, C++20, libngspice and SuiteSparse:
```sh
python3 mkii/native/vintage/compile_pass9.py circuit/vintage/native_pass9_fixed_rail.cir circuit/vintage/bias_reference.raw staging/generated/Deck.hpp
g++ -std=c++20 -O3 -DMKII_USE_UMFPACK -I staging/generated mkii/native/vintage/probe_rate.cpp -lumfpack -o staging/probe
staging/probe 44100 8820 .1259 4 .2 0
g++ -std=c++20 -O2 -pthread -DMKII_USE_UMFPACK -I staging/generated mkii/native/vintage/pipeline_probe.cpp -lumfpack -o staging/pipeline
staging/pipeline
(cd circuit/vintage && python3 passive_expansion_validation.py)
(cd circuit/vintage && python3 rms_pass9_timing.py 20 -20)
```

The Windows CI builds an expressly offline engineering VST3 using the MKII
host code and new runtime, not a release. Full paired SPICE/native parity,
full-hardware timing/THD/IMD/noise/phase comparison, part provenance and
performance remain unverified. Do not claim overall 95% or 100%.


## SSL V19 audio-cap upgrade

Ported the actual user SSL Bus Compressor v19 source at
[jerrykilgore8995-dotcom/Testing- f04d8984](https://github.com/jerrykilgore8995-dotcom/Testing-/tree/f04d8984e0588a32a717cb932e4c7ae7033c2dac/E26E27/src).
The source is `dielectric.hpp` (TantalumLaw, DielectricMemory) and
`engine.hpp` (Cap::configure, mkpSidechainCap); the reference scaling policy
comes from `tests/primary_passive_reference.py`.

- C12 330nF: SSL WIMA MKP2-family polypropylene linear charge, frequency-
  dependent series loss, 200G leakage, 0.05% DA distributed across 1ms,
  100ms and 100s. This replaces the earlier PET charge surrogate with the
  actual SSL film treatment; the original 160 film dielectric is not verified.
- C21 4.7uF and C35 22uF: exact SSL bounded tantalum Q(V) and its analytic
  dQ/dV, exact reverse-leakage current law, 150M forward leakage, three
  DA cells (0.3%, 0.7%, 2.2% of core C at 1ms, 100ms, 100s), and a
  series dispersive R||C loss with 0.5ms time constant. Scale the SSL
  6.8uF/1.2-ohm ESR inversely to capacitance (1.736/0.371 ohm); the same
  SSL calibration algorithm gives 4.7/22uF effective series C and 0.04
  dissipation factor at 120Hz, 2.2V characterization bias. The fit bias
  is not imposed on the MKII circuit. Source anode direction is assumed
  to be IV/COLDINT, consistent with the positive DC bias in the saved
  operating point; reverse behavior is evaluated at instantaneous voltage.
- C11 and C15 remain unchanged (including the 22uF timing cap); this pass
  modifies the three requested audio caps only. No extra output coloration
  or digital equalization. Native compiled circuit now has 587 unknowns.
- `ssl_cap_profiles.py` generates `ssl_passives.inc`; `--check` verifies
  checked-in parameters. Full netlist and native solver use the same
  resistor/charge/behavioral components; no duplicate post-processing.
- `ssl_cap_validation.py` checked 427 independent complex impedance points
  at 20Hz–20kHz, including 0,+2.2,-0.5V Ta biases, plus leakage DC checks.
  Maximum AC deviation from the SSL analytical model <0.000001%.
- Full native before/after, 44.1kHz / 600 ohms, 20/100/1000Hz, +4/+18dBu
  and 4:1 gain control: all 10 renders had zero failed solves. Maximum
  gain change 0.0024dB. At 1kHz/+4dBu no GR, THD 0.00286497% before
  and 0.00286519% after. The nonlinear caps are in circuit, but topology
  places small audio voltage across them. No artificially amplified THD.
  The actual MKII pipeline with Johnson noise again completed 8 blocks
  without failed solves. These are numerical tests, not proof of real-time
  performance or hardware equivalence; the DA slow states start from the
  saved bias, and long-term soakage isn't a complete board validation.
- Complete measurements: `SSL_CAP_VALIDATION.json`; reproducible native
  audio fixture `mkii/native/vintage/cap_audio_probe.cpp`.

The SSL profiles themselves are representative family estimates rather than
manufacturer-extracted vintage tantalum curves. See the source notes for
provenance.


## Expanded passive treatment — board-level ceramic, WIMA and tantalum

The physical parts are now directly connected in the SPICE circuit and native
MNA deck; there are no output-only coloration filters. Existing module-internal
200/208 components are not changed, nor are values for unspecified C13, C17,
C18 and C34. The preceding audio-cap tests are retained as historical baseline.

| Board positions | Nominal | Model |
|---|---:|---|
| C9, C10, C19, C20, C24, C32 | 1nF | SSL V19 WIMA MKP2 |
| C11, C12 | 330nF | SSL V19 WIMA MKP2 |
| C15, C27, C28, C35 | 22uF | SSL V19 tantalum |
| C21 | 4.7uF | SSL V19 tantalum |
| C14 | 22pF | N750 disc ceramic |
| C25, C26 | 10pF | N750 disc ceramic |
| C22 | 150pF | Y5P disc ceramic |
| C23, C33 | 100pF | Y5P disc ceramic |

C24/C33 are included because their board-level nominal values match the
requested dielectric substitutions. C15 positive terminal is ground; C27
positive terminal BOOTP; C28 positive terminal EN. The exact SSL V19 Ta
bounded charge, reverse leakage, calibrated dispersive loss and three long
DA states are retained; 22uF ESR is 0.370909 ohm. The 909k timing resistor
and all factory network connections are unchanged.

The SSL source left small compensation ceramics ideal, so new explicit
ceramic profiles use published representative Vishay D series disc limits
(https://www.vishay.com/docs/28549/dseries.pdf). N750 is chosen for 10/22pF
rather than C0G/NP0, with nominal 27C reference, -750ppm/C and class-I
1MHz loss formula. Y5P is chosen for 100/150pF with 10Gohm leakage and a
Debye RC branch normalized to nominal C at 1kHz and approximately 2.5%
dissipation factor at that frequency. Y5P bounded differential-capacitance
law (0.10 asymptotic C reduction, 50V characteristic voltage) and 1-ohm
high-frequency ESR are explicitly sensitivity estimates, not vintage
specimen measurements. No hysteresis fit or temperature sweep is claimed.
The solver uses the same charge derivative and circuit states as SPICE.

Independent complex impedance validation: 2048 points across 26 DC bias
conditions, including 20Hz–1MHz for ceramic capacitors and reverse-biased
tantalum. Maximum deviation from the corresponding analytic physical
network is below 0.000001%; leakage checks and full deck parsing passed.
These verify implementation, not the exact historic dielectric specimens.

Isolated original 208 detector, 1kHz, 22uF SSL tantalum C15:

| Input step | 63% attack | Central release slope |
|---|---:|---:|
| 10dB | 15.1655ms | 85.2372dB/s |
| 20dB | 6.5922ms | 111.3327dB/s |
| 30dB | 2.9366ms | 119.3881dB/s |

The 20dB step still differs from nominal 5ms; these isolated detector
measurements are not a full compressor timing parity test. The new
default timing fixture selects SSL tantalum; TIMING_PROFILE=tantalum
recreates the legacy C15 comparison, TIMING_PROFILE=ideal the ideal C15.

Measurements are in PASSIVE_EXPANSION_VALIDATION.json. All new network
parameters and node seeds are deterministic and shared between SPICE and
the native compiler. This remains an offline engineering build rather
than validated real-time hardware parity.

Seven native audio renders at 44.1kHz (20Hz through 10kHz, +4/+18dBu,
unity or 4:1) completed with zero failed solves. 1kHz/+4dBu no compression
THD 0.002865%; under 4:1 at 11.68dB indicated GR, THD 0.044606%.
1kHz/+18dBu unity THD 0.009146%. The 10kHz unity gain is -1.5985dB;
no hardware or paired SPICE high-frequency equivalence claimed. The
actual MKII offline pipeline with resistor noise also passed with zero
failed solves. The native circuit remains too slow for the real-time
buffer deadline. Parallel-render wall times are not a CPU benchmark.

## Host-rate numerical response correction

The connected circuit and all passive and semiconductor values are unchanged.
The prior single host-grid BDF2 derivative has the symbol
`D(z)=(1.5-2z^-1+0.5z^-2)/T`; near Nyquist its large real part physically
misrepresents lossless charge derivatives as dissipative conductances.
This is why the old native output lost 6.69dB at 20kHz (relative to 1kHz).
No post-emulation EQ is used.

The default vintage processing path now reconstructs the input with an
8-phase Kaiser-windowed sinc, takes eight implicit physical circuit steps per
host sample, and low-pass filters the internal output before decimation.
At 44.1kHz the internal circuit rate is 352.8kHz; user audio remains 44.1kHz.
The reconstruction radius is 48 host samples, output radius 80, Kaiser
beta 10.5, decimator cutoff 21.025kHz. The existing host pipeline reserve
accounts for the exact 128 host samples of filter delay by publishing aligned
output indices and aligned gain-reduction readings. This does not add
latency to the existing reported pipeline reserve (whose API remains as before).
The separate raw `Solver` is retained for numerical reference fixtures.

A continuous small-signal reference was obtained by extracting uneliminated
conductance and charge Jacobians at the settled zero-signal native operating
point and solving the complex MNA system G+j*w*C. It evaluates the same
physical deck without time-stepping, but does not independently validate
every native semiconductor approximation against ngspice or hardware.
The large-signal test is at +4dBu, 1:1, differential 600-ohm output. Phase
is measured after removing only the exact reconstruction/decimation delay.

| Frequency | Prior 1x relative to 1kHz | Corrected 8x host path | Continuous analog reference |
|---|---:|---:|---:|
| 20Hz | -0.264dB | -0.263dB | -0.266dB |
| 100Hz | -0.018dB | -0.018dB | -0.018dB |
| 1kHz | 0dB | 0dB | 0dB |
| 5kHz | -0.019dB | +0.079dB | +0.079dB |
| 10kHz | -1.348dB | +0.147dB | +0.151dB |
| 15kHz | -4.391dB | +0.051dB | +0.082dB |
| 20kHz | -6.691dB | -0.226dB | -0.118dB |

20kHz native phase -38.809 degrees vs continuous -37.316 degrees;
16x fine-step reference -0.137dB relative to 1kHz. At the actual noisy
pipeline's 512-sample latency fixture, measured gain at 20kHz -0.475826dB
absolute vs -0.250206dB at 1kHz. Zero failed solves or underruns in that
offline test. The corrected native pass meets the 1977 factory alignment
response criterion (within 1dB at 30Hz-20kHz at tested frequency points)
and the 1976 hardware review's 0.5dB envelope at the tested points.

The much finer integration has substantially higher cost. It is NOT a
real-time-qualified release or a claim of a 512-frame processing deadline.
The small-signal complex MNA reference and finite-transient 16x reference
are independent of the host reconstruction/decimation path.

## 208 20dB mid-step investigation (no unconditional timing fit)

The factory manual gives nominal 15/5/3ms at 10/20/30dB, no specified carrier
frequency or detailed timing fixture. The original 208/209 replacement
supplier publishes a 35ms small-increment time constant and 120dB/s
large-step release, consistent with the selected 22uF tantalum and 909k
reference path (factory BOM calls out 22uF +/-0.5uF). With the ideal
square-law RMS dynamic, the 63% dB step time is

`t = -tau * ln(1 - (10^(0.63*step/10)-1)/(10^(step/10)-1))`.

For tau=35ms the 10/20/30dB results are 15.777/6.678/2.793ms respectively.
The actual physical 208 SPICE circuit at 0.5dB gives 34.307ms (close to
the small-increment limit), and at 1dB gives 33.125ms.
A 35-case transistor/passive sensitivity sweep confirms that changing
CA3083 beta, leakage, high-current rolloff, series resistance, stray
capacitance, QOUT model or the C15 profile does not yield a physically
qualified 5ms result. The speculative NF=.95 case weakens the steady
20dB tracking to 18.28dB, and only reaches 6.316ms. The ideal C15 case
gives 6.422ms. Measured Q11+Q12 collector currents sum to about 0.725mA
in the first 1ms of the 20dB increase and fall to 0.093mA at 6.5ms;
QOUT is near 16.4uA. No distinct mid-step path is present in the schematic.

Corrected complete 44.1kHz host-path output timing after the rate bridge:

| Step | Prior complete circuit | Corrected full path |
|---|---:|---:|
| 10dB | 15.507ms | 15.510ms |
| 20dB | 6.697ms | 6.698ms |
| 30dB | 2.999ms | 3.000ms |

Large-step release 116.894dB/s vs 116.893dB/s before. All three tests
zero failed solves. The 20dB nominal remains unmatched; the circuit's
published small-signal law predicts the observed time, not 5ms. Setting
the time constant to 26.2ms solely to force the 20dB point would ruin the
10 and 30dB timings and the release. No arbitrary detector-rate LUT,
threshold-local correction, or unsupported device law was added.
All detailed test results are in `RATE_AND_TIMING_VALIDATION.json`;
fixtures `rate_response_probe.cpp`, `continuous_ac_probe.cpp/.py`,
`pipeline_response_probe.cpp`, `rate_timing_probe.cpp`,
`circuit/vintage/timing_sensitivity.py`, `rms_small_step.py`.

## Port and noise refinement

Selected within-tolerance input shunts and output feedback resistor values
fit the original hardware bridge and output impedance. The 200 NPN proxy
now has a datasheet-derived base-spreading resistor, including its Johnson
noise, without changing detector timing. See `PORT_NOISE_REFINEMENT.md`
and `PORT_NOISE_REFINEMENT.json` for the measured results, references,
factory-alignment distinction and limitations.

## Real-time MKII Windows VST3

The synchronous reduced 200/208 engine and existing MKII GUI are now
built by `.github/workflows/mkii-vintage-realtime.yml`. The full physical
solver remains the engineering reference. See `REALTIME_REDUCTION.md`,
`REALTIME_REFERENCE.json`, and `REALTIME_VALIDATION.json` for the
reduced-model derivation, actual matched test matrix and CPU measurements.
