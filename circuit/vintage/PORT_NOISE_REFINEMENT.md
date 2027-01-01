# 160 MKII: noise and physical port refinement

This pass retains the existing 200/208 topology, SSL tantalum/WIMA/ceramic models,
R35/C15 timing, detector trim and host rate. It implements three physical changes
in the *connected* deck, rather than output coloration, EQ, added hiss, or a timing
correction table.

## Original hardware references and selected components

- dbx 160 owner manual, p. 13: 50k nominal differential input, 25-ohm typical
  output, -78 dBm typical unweighted equivalent input noise.
  https://adn.harmanpro.com/product_documents/documents/604_1324058562/160-161%20Owners%20Manual_original.pdf
- Studio Sound, February 1976, Hugh Ford review, pp.40 and 42:
  differential input bridge at 1592 Hz found 43.9k in parallel with .86nF;
  output measured 26.3 ohm (frequency not explicitly stated).
  https://www.worldradiohistory.com/Archive-All-Audio/Archive-Studio-Sound/70s/Studio-Sound-1976-02.pdf
- Four 1n input RF film capacitors (C9/C10/C19/C20) retain the existing WIMA
  MKP model at a representative 955pF realization (-4.5%). Both legs are
  symmetric. No change to the detector capacitor. Prior bridge model
  44.235k || .905nF; new 44.249k || .8643nF. Nominal 50k alone is an
  inappropriate substitute for the independently measured complex port.
- Output: R33 10k ->10.2k (5%); R83 10k ->9.91k (1%); R92 22.1k ->22.3k
  (1%); R89 22 ->23 ohm (5%). R84 unchanged. These are representative
  in-tolerance parts, not actual measurements of those resistors in the
  review sample. The ground-compensation feedback changes impedance through
  the physical topology. No extra series resistor.
- D200N existing BC109C transistor proxy omitted base-spreading resistance.
  Philips BC109 family typical 1.2 dB NF, source 2k, Ic=.2mA, Vce=5V,
  1kHz reference (https://static.datasheets.com/doc/3654006-philips-bc109-ds.pdf).
  At 298K, Vt=.02569V, the existing card estimates Ib=.560uA at Ic=.2mA
  including ISE/NE recombination. Low-frequency uncorrelated shot/thermal
  approximation Rb ~ Rs*(10^(NF/10)-1) - Vt/(2*Ic)
  - Ib*Rs^2/(2*Vt) = 529 ohm, rounded to 530. This is an effective proxy
  inference at one bias, not a measured internal 200 can device value;
  it could overestimate actual ohmic Rb if part of NF is flicker.
  The connected base resistance both alters physical terminal voltages and
  generates Johnson noise through the same nodal implementation. The model
  uses the 530-ohm value and does not add another output noise source.
  At +/-20dB gain the linearized transfer difference from the preceding
  port-only trial is about .01dB.

## Direct validation

See PORT_NOISE_REFINEMENT.json. The new input port fits both the real and
reactive hardware bridge terms within 1%; output impedance 25.406 ohm at
1kHz (1.62% above factory typical), 25.318 ohm at 1592Hz (3.73% below the
review's 26.3 ohm). Port check de-embeds 200 ohms of source resistance and
the 600-ohm test load, and evaluates admittance from the circuit Jacobian.

Actual seeded 44.1kHz runtime noise -78.425dBu equivalent input; 95.22%
voltage agreement to the printed -78dBm typical (prior 88.24%).
At unity-knob setting, 89.09uV output, or -78.79dBu, measured 20Hz-20kHz
for 8820 host samples; continuous predicted 89.066uV, within 0.03%.
The factory **alignment** procedure separately requires quieter than
-80dBm output (input shorted); this candidate does not meet that limit.
The 1976 reviewed unit at zero gain was -85dBm EIN and the gain extremes
were -60dBm and -93.8dBm EIN. Our +/-20dB sweep preserves the qualitative
gain dependency, not that particular sample's exact noise. Do not treat
typical EIN agreement as a guarantee of factory acceptance or every unit's
noise. The same 200 substitute transistor model has not been extracted from
a sealed original module. All other previously documented noise-source
and rail-estimation approximations remain.

44.1kHz actual runtime output relative 20kHz/1kHz: -0.193dB, -36.854 deg
phase difference, zero failed solves and underruns. Absolute 1kHz gain
-0.368dB, changed by about -.118dB due to the output differential feedback.
No digital make-up normalization was inserted. No independent hardware
phase curve was available to determine the accuracy of that metric.

10/20/30dB full host path attack: 15.50914 / 6.69709 / 2.99939ms.
All differ from the accepted reference by less than 0.001ms.
Long-step central release 116.828dB/s (prior 116.894); no timing tuning.
All zero failed circuit solves. IMD at 10dB GR 1.1134% RSS (prior 1.1146%,
review approximately 1.2%). Uncompressed IMD 0.03025% RSS (review about
0.1%, not close). K2/K3 at 100Hz limiting +14dBu input: .02622/.57586%;
at 1kHz .02422/.06259%. Factory typical harmonics reference does not
specify the exact carrier for K3 and its magnitude is frequency dependent.
Do not manipulate accepted timing to force that unspecified typical number.

CI now checks the complex port fit against actual hardware and the prior
accepted host-envelope timing and nominal EIN. This pass is still a
physical offline engineering build; Windows VST3 and real-time CPU
performance have not been confirmed by this local run.
