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
- Threshold, ratio and makeup drive the actual board potentiometer segments.
  Factory trim and logarithmic VCA/RMS laws give the initial mapping. Makeup
  accounts for pot Thevenin loading. There is no attack/release envelope LUT.
- CAP_FILM and CAP_ELEC use actual nonlinear charge equations plus ESR, leakage
  and dielectric loss. PET and aluminum coefficients are reused surrogate
  fits from the prior passive bench, not claimed to be original manufacturer
  measurements. Other tantalum coupling caps retain linear charge + ESR.
- Native resistors include seeded independent Johnson-current noise when
  running the plugin pipeline. Noise is held during numerical substeps.
  No unverified resistor excess-noise materials or semiconductor noise levels
  are invented. Noise is disabled by default in the deterministic probe.
- Output OA6 is the compensated LM301 die candidate with complementary BC341
  and BC361, original feedback/bootstrap and actual 600-ohm load. Steady rails
  replace the LM723 and startup/mute circuit. Reference board bias comes from
  the prior pass-9 physical mains simulation; it is a numerical initialization,
  not a newly measured operating point. The meter's electrical load remains.
- The flattened native circuit has 578 unknowns, 98 BJTs, 40 diodes, 12 JFETs,
  220 resistors and 54 capacitors (including macro subcircuit elements).
  RC4558 and TL082 remain engineering macro-models. Some Gummel-Poon parameters
  are not stamped by the native solver; generator reports them.

## Measured locally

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
(cd circuit/vintage && python3 rms_pass9_timing.py 20 -20)
```

The Windows CI builds an expressly offline engineering VST3 using the MKII
host code and new runtime, not a release. Full paired SPICE/native parity,
full-hardware timing/THD/IMD/noise/phase comparison, part provenance and
performance remain unverified. Do not claim overall 95% or 100%.
