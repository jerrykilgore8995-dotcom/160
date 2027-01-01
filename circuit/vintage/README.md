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
- Native resistors include seeded independent Johnson-current noise when
  running the plugin pipeline. Noise is held during numerical substeps.
  No unverified resistor excess-noise materials or semiconductor noise levels
  are invented. Noise is disabled by default in the deterministic probe.
- Output OA6 is the compensated LM301 die candidate with complementary BC341
  and BC361, original feedback/bootstrap and actual 600-ohm load. Steady rails
  replace the LM723 and startup/mute circuit. Reference board bias comes from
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
