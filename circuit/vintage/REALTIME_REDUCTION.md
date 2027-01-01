# 160 MKII — original 200/208 reduced real-time engine

Reference: commit 16de5335c295b0de85635bcf309ccb98b6ee841a. The physical
650-variable transistor solver, original schematic, SSL passive model,
accepted timing network and full reference test workflow remain in this
branch. The Windows real-time build uses the existing MKII JUCE editor,
parameters, automation, meter and VST3 identity; the separate native DLL
now selects a synchronous reduced engine. The original offline runtime
remains buildable. No THAT/4301 engine is called.

## Model and workflow

- Linear dynamics are extracted from the actual continuous physical MNA
  G+sC about a settled bias, separating the input, RMS path and output
  transfer. Stable rational mode fitting uses 6/6/8 poles, including
  conjugate pairs, with complex relative errors below 0.003% at 231
  independently sampled points between 20Hz and 20kHz. The modes are
  evaluated with the same BDF2 recurrence at 352.8kHz rather than using
  a generic biquad EQ. See fit_reduced.py and ReducedLinear.hpp.
- The 208 square-law integration uses the physical circuit's log-output
  traces (10/20/30dB step) and a fitted 35.03ms power state (now
  35.52ms following the factory-style C15 selection), finite
  high-current charging, bounded small-signal ripple, signed comparator
  transition, and measured off-state control leakage. No arbitrary
  attack/release LUT. R35 remains 909k; the selected C15 is +1.4%
  within its original tolerance. See RELEASE_CALIBRATION.md. The
  approximation has its own measured timing error, reported below.
- The small amplitude-dependent quadratic/cubic static and derivative
  residuals are calibrated from actual 200 and driver traces and
  measured same-window harmonic response. The control ripple supplies
  the main compressed third harmonic; below-threshold comparator leakage
  supplies important sideband IMD. Model includes the measured settled
  output bias. It is a compact system-identification approximation, not
  per-transistor instantaneous current solving during playback.
- Original 8x Kaiser-sinc rate converter retains its 128-host-sample
  group delay, now reported as actual plugin latency rather than the
  engineering worker queue's extra reserve. AVX2/FMA contiguous duplicated
  ring convolution uses double precision; scalar fallback remains.
- Noise: the dominant Johnson and junction current PSDs projected through
  the physical MNA are approximately white in the audio band; integrated
  noise power versus VCA gain is fitted to -20/0/+20dB source group
  measurements. Independent source powers are summed, resistor excess
  noise retains multirate 1/f voltage-dependent behavior, regulator
  noise and ten measured 120Hz ripple harmonics are included. Equivalent
  noise is sampled at host rate, after decimation, for speed. It does not
  independently solve or emit every transistor's instantaneous noise.
- RealtimePipeline is synchronous, allocation-free in processing, stereo
  voices are independent, controls and meters match the existing host ABI.
  No sleeps, worker deadline recovery or delayed-dry substitution.
  The AVX2 x86-64-v3 build targets the user's Ryzen 8745HS-class CPU.

## Validation / limits

See REALTIME_REFERENCE.json and REALTIME_VALIDATION.json. The same 44.1kHz
reference and reduced probes compare frequency response/phase, K2/K3
combined unity THD, K2-K20 limiting THD, 50/7000Hz IMD, attack/release,
gain-dependent noise and held-out transient multitone waveforms.
The final report retains individual harmonic discrepancies, including
near-floor K3 differences that exceed 5% relative despite very small
absolute amplitude. Unity THD is K2/K3 combined because the established
rate_response probe measures those components; limiting THD includes
all harmonics K2 through K20 below Nyquist. Above 10kHz some harmonics
fall outside the 44.1kHz host band. This is not a universal 5% proof for
every possible parameter combination, overload/clipping curve, CV
feedthrough, supply field or physical impedance; CPU timings also
depend on OS scheduling. The original full circuit is the authority.

Windows workflow mkii-vintage-realtime.yml builds the VST3 and DLL,
loads that actual plugin, snapshots its retained faceplate and measures
mono/stereo 44.1kHz, 512-frame VST3 callback durations. The native
benchmark reports both average and maximum durations and deadline
misses; no unconditional guarantee on a specific untested DAW machine.

Long-silence stress: scoped x86 SSE FTZ/DAZ prevents the filter/feedback
states from becoming subnormal during silence, and restores the host's
original MXCSR on return. The updated test includes 384 consecutive
silent 512-frame blocks. Repeated stress trials are retained in
REALTIME_VALIDATION.json, including occasional deadline overruns;
the benchmark is not a hard real-time guarantee.
