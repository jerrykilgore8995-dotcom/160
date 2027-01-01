# 160 MKII ratio calibration trial — original 22uF timing network

Base released vintage version: 0351552a0305948edf63660f424f35e6913ecd93.
This branch is a separate engineering candidate, not a released Windows VST3.

## Root cause and physical calibration
The ideal pot voltage fraction (1 - 1/R) neglected loading of R69 (5.49k)
by R71 (523k) and R72 (909k); the resulting small signal loading factor is
0.9837323. The connected model measures ~5.992 mV/dB on LEVEL and
~2.937 mV/dB at CTRL for a unit ratio fraction. Measured compression
fraction is approximately 0.9848 of nominal before real-time reduction.
The reduced log/gain projection is 0.98185 nominal (measured 0.98162).

The single-resistor 194-ohm R48 experiment diagnosed the path but violates
the schematic's 1% tolerance. It is NOT the committed candidate.
Use R30 = 201.4 ohm (+0.7%), R48 = 198.6 ohm (-0.7%), R43 = 9042.563
ohm (18.0851% of 50k). R41 remains 7.5k. The front-panel ratio is a calibrated
numeric label: invert the measured control transfer and actual loaded pot
network to obtain the mechanical wiper position. The maximum setting
approaches the physical end stop, rather than asking a nonideal circuit
for an ideal 0.99167 wiper fraction. The projected reduced gain slope is
168.0503583678346 instead of 165 (1.8487% increase); no timing RC changes.
C15, including all original tantalum loss/ESR branches, is unchanged.
Regenerated netlist matches tested 650-variable deck byte-for-byte.

## Measurements (1 kHz, 30 mV threshold, 10/20/30 dB above nominal knee)
| Ratio | Original physical | Calibrated physical (44.1k solver) | Calibrated reduced (44.1k host, 8x internal) |
|---:|---:|---:|---:|
| 2 | 1.9705 | 2.0004 | 1.9996 |
| 3 | 2.9125 | 3.0010 | 2.9987 |
| 4 | 3.8272 | 4.0016 | 3.9974 |
| 6 | 5.5789 | 6.0026 | 5.9941 |
| 10 | 8.8014 | 10.0044 | 9.9803 |
| 20 | 15.5273 | 20.0066 | 19.9165 |
| 120 | 42.7458 | 119.7122 | 116.8493 |

At 352.8 kHz (full 8x physical solver) two-point 20 dB rise checks:
4:1 = 4.00248:1; 120:1 = 120.8061:1, no failed solves.
At 100 Hz, threshold 10 mV, factory test relative to +4 dBu:
4:1 with 40 dB rise: physical 10.0102 dB; reduced trial 10.0189 dB;
previous reduced 10.5633 dB. Maximum setting, 50 dB rise:
physical 0.4572 dB; reduced trial 0.6770 dB; previous reduced 1.5741 dB.
The original manual's maximum ratio check permits about 2 dB variation.

Attack 63% of the same 10/20/30 dB input steps, reduced ABI:
15.5427/6.6514/2.8814 ms baseline; 15.5446/6.6515/2.8817 ms candidate.
Matched-depth to-silence release, 3-40 dB GR: ~121.19 dB/s baseline,
~123.43 dB/s candidate. Timing capacitor untouched. 2.86% above 120 dB/s
nominal release target. 1 dB release is 121.50 vs 123.78 dB/s.
0 solver failures and callback errors in measured sweeps.
No claim of full THD/IMD/phase/noise/CPU regression or a Windows VST3
release on this branch: candidate testing used a compiled Linux native ABI
and a physical MNA probe. Original Windows builds remain untouched.

Factory reference: https://www.opweb.de/pdf/dbx--161--service--ID11749.pdf
Schematic: https://adn.harmanpro.com/product_documents/documents/604_1324058562/160-161%20Owners%20Manual_original.pdf
