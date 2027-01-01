# Component noise and power-rail validation — 160 MKII 200/208

## Implementation

The original 200 VCA, 208 RMS network (C15 22µF SSL tantalum, R35 909k),
passive values, audio component charge equations and accepted 8x physical
solver timing are unchanged. No output hiss, EQ, hum overlay or distortion
polynomial. The nominal SPICE temperature is 27°C (300.15 K).

- Johnson: each internal resistor, physical spreading resistance and
  capacitor ESR/loss/DA resistance produces independent Norton current
  with one-sided PSD 4kT/R. The external source and 600-ohm measurement
  load remain in the electrical topology but do not generate hardware
  internal noise. Unpopulated trim placeholders do not generate noise.
- Excess: each board resistor/pot and discrete module resistor receives
  its own multirate stochastic relaxation spectrum, multiplied by its
  instantaneous terminal-voltage difference divided by its resistance.
  For noise index NI in dB relative to 1 µV/V per decade, the one-sided
  current PSD is (V/R * 10^(NI/20) * 1e-6)^2 / (ln(10)*f).
  The 160 BOM and schematic identify 1% and 5% resistances and the pots;
  they do not identify per-device excess-noise measurements. Representative
  sensitivity values: -35 dB precision, -20 dB ordinary film, -15 dB pots,
  -25 dB module resistors. Unknown die resistances and capacitor loss
  resistances retain Johnson noise rather than falsely assuming a film type.
  Voltage dependence and per-decade normalization are validated independently.
- Diode and BJT noise: independent PN injection shot sources use one-sided
  2q times carrier flows; BJT transport and BE/BC recombination noise
  are injected into their own terminals, not the control or output signal.
  Avalanche current contributes ordinary shot noise; excess avalanche
  multiplication and correlated transistor noise are not extracted. JFET
  gate shot and channel thermal 4kT*(2/3)*gm are included. A BJT/JFET flicker
  coefficient is not silently invented where the period model cards lack KF/AF.
- Supply: the original full-wave bridge and C2/C3=470µF reservoir values
  provide the ±24 V rails. The reduced numerical supply uses live regulator
  and output-stage branch current to discharge the capacitors and replenish
  their charge through a rectified transformer-secondary equivalent at 60 Hz.
  18 Vrms per half winding, .7 V forward drop, 2 Ω winding resistance and
  2 mA regulator overhead are explicit engineering estimates. DC operating
  voltage is load dependent. The ±15 V rail ripple uses TI's 86 dB typical
  bypassed regulator rejection and the shared reference is correlated with
  opposite polarity. The TI 5 V, 5µF bypass fixture gives 2.5µVrms typical
  over 100 Hz–10 kHz; the conservative 15 V equivalent is 7.5µVrms with
  20nV/√Hz additional negative tracker noise estimate. The schematic C5
  is 22µF and the exact original process / reference spectrum is unknown.
  This is a physically connected reduced supply, not a full integrated
  transistor-level LM723 board or a claim to characterize transformer
  leakage fields, ground impedance, or enclosure-induced 60 Hz coupling.
- All stochastic values are sampled once per 352.8 kHz internal circuit
  step and held over all Newton retries; all noise traverses the existing
  analog circuit and anti-alias decimator. Each runtime channel/instance
  is independently seeded, with explicit seed for reproducible probes.

## Evidence and provenance

- Original dbx 160/161 owners manual (160 schematic and specifications):
  https://adn.harmanpro.com/product_documents/documents/604_1324058562/160-161%20Owners%20Manual_original.pdf
- Initial factory test and BOM revision PL260182:
  https://adn.harmanpro.com/product_documents/documents/595_1324058194/160-161%20Calibration%20Procedure_original.pdf
- TI LM723: https://www.ti.com/lit/ds/symlink/lm723.pdf
- Vishay current-noise definition:
  https://www.vishay.com/docs/20103/geninfo.pdf
- Typical ranges, resistor technology noise index:
  https://eepower.com/uploads/articles/EEPower-Resistor-Guide.pdf
- Independent original dbx unit measurements, Studio Sound February 1976:
  https://vintageking.com/media/article-archives/pdf/dbx-160.pdf
- RMS sideband IMD methodology:
  https://www.audioprecision.com/fileadmin-ap/technical-library/Audio-Precision-AppNote-Automotive-Audio-Amplifier-Testing.pdf

## Accuracy gate

NOISE_VALIDATION.json records measurements from the actual native solver and
continuous linearized noise integration at the same DC bias. For all stochastic
sources, gate the observed runtime RMS against the calculated noise voltage
within 5%, and the three per-decade excess-noise normalization tests within 5%.
This is a physics/implementation gate, not a 5% hardware-match claim.
Comparing -79-ish dBu to -78 dBm typical is a ~1 dB difference (roughly 11%
in voltage, not 1%). The factory alignment document separately requires < -80
dBm OUTPUT noise with the input shorted. Those are different reference
conditions. A 1976 independent unit had a different noise floor again, so
do not force one typical number with an output gain factor.

The accepted timing is deliberately unchanged. Noise-disabled current 8x
measurements retain the IMD and distortion gaps: 50/7000 Hz 4:1 two-tone,
0 dBu equivalent sine peak, 0.03057% RMS sidebands uncompressed and 1.11456%
at 9.98 dB GR, vs about .1% and 1.2% in the 1976 review. The corresponding
peak AM metrics (different normalization) are .03615% and 1.57547%. At
100Hz, +14 dBu input, 120:1, output +4.066 dBu, K2=.00632%, K3=.57805%;
at 1kHz +3.923 dBu output, K2=.00321%, K3=.06218%. Factory K2=.075% and
K3=.5% typical with inverse-frequency dependence but unspecified reference
frequency; these are not a same-unit tolerance envelope. Do not detune the
factory symmetry trim or change C15 just to force a typical number.

Continuous MNA differential input impedance is 42.99 kΩ at 1kHz vs nominal
50kΩ (the schematic's two 20k resistors, two 2.2k resistors and RF shunts).
Actual calculated unloaded differential output impedance is 21.94Ω vs 25Ω
typical (22Ω printed R89); no arbitrary series resistance fitted. The
physical topology and unknown actual per-unit component tolerances are
more authoritative than forcing rounded headline figures. Hardware phase
and exact transistor flicker/thermal-correlated effects remain unverified.

The runtime is still an offline engineering circuit. No claim of
real-time performance on the user's machine or an overall 95% match.
