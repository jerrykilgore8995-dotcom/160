# 160 MKII — 30 researched factory starting points

These are newly authored recipes for the existing ratio-calibrated hard-knee 200/208 circuit, not a copy of a commercial preset bank. The reference is +4 dBu RMS (1.228 V RMS), -18 dBFS for a 1 kHz sine in MKII. The source material is a mixture of manufacturer applications, published engineer recommendations, and individual practitioner reports. Recommendations based on OverEasy or a 165A in Auto mode inform the ratio and operating depth only; the original 160's harder knee and timing are not changed. Targets are intended for pronounced hits or sustained passages, not an instruction to maintain continuous gain reduction.

Select one of the 30 presets, switch to Gain Change if necessary, and trim Threshold until the track's meter shows the listed range. Output gain is a conservative starting value, not a factory specification; level-match by ear. All presets set Mix to 100%; existing Power and Noise choices are preserved. About > category lists ratios and target GR, and selecting an entry shows the exact initial threshold, makeup, nominal reference GR, and research keys, without changing the settings. The currently selected target remains visible when knobs are edited; unmodified preset identity can be recovered from saved parameter state. RMS limiting does not provide a guaranteed instantaneous/true-peak ceiling.

## Evidence

- **A** — [dbx 160A owner's manual, Specific Applications](https://adn.harmanpro.com/product_documents/documents/721_1602283220/dbx160A_Manual_18-2040V-E_original.pdf), pp. 10–13 PDF. Manufacturer recommends 4:1 and 6–10 dB for mic level, 4:1 and 10–12 dB for electric/electronic bass, 5:1 for hot guitar or synth peaks, 6:1 at 15 dB for kick tightening, 2:1 for drum submix, high ratios for limiting. Most examples use OverEasy; adapt to the hard knee.
- **XT** — [dbx 160XT owner's manual](https://static1.squarespace.com/static/595eeac19f7456a96e070998/t/5dd5a198dda0127101a348fb/1574281643129/160XT%2BOwners%2BManual_original.pdf), Specific Applications, pp. 18–19 printed. 4:1 for vocal and bass smoothing; horns benefit similarly; high ratios reserved for peaks. [160X owner's manual](https://tcfurlong.com/wp-content/uploads/dbx-160X-Rental-Manual.pdf) documents its true RMS/program-dependent behavior and selectable knee.
- **165** — [dbx 165A manual](https://device.report/m/eac6618bb3f15c831aef5c434f08e9bde1beace17f385bb7213930154bd7a2df.pdf), Operation & Applications. Below 4:1 for dynamic instruments and vocals; above 6:1 for pronounced leveling; moderate stereo mix compression. Auto mode explicitly shares 160-family timing.
- **Original 160** — [160/161 owner's manual](https://adn.harmanpro.com/product_documents/documents/604_1324058562/160-161%20Owners%20Manual_original.pdf). Low ratio 1:1–4:1 for compression, 10:1–infinity for limiting; makeup compensates average level loss.
- **VU** — [Inner Pieces 160 family guide](https://innerpieces.art/blogs/the-bench/dbx-160-which-version-to-buy), editorial/practitioner advice (not manufacturer measurements): kick 4:1/3–6 dB, snare 6–10:1/6–10 dB, DI bass 4:1/4–8 dB, drum bus 2–3:1/2–4 dB, vocals 3–4:1/4–6 dB.
- **G** — Gearspace practitioner reports, with context preserved: [160VU tracking applications](https://gearspace.com/threads/dbx-160vu-overrated.319/) describes 4:1 vocal tracking after opto, clean guitar, trumpets, backing vocals and kick/snare; [hard & heavy guitar discussion](https://gearspace.com/threads/dbx-160-used-on-most-80s-hard-heavy-songs-for-guitar.1229852/) describes a few dB on kick at 4:1 and moderate live control; [acoustic guitar discussion](https://gearspace.com/threads/bringing-warmth-to-acoustic-guitar.1427647/) reports 5–7 dB peak knockdown with dbx 160 before optical leveling; [160VU emulation comparison](https://gearspace.com/threads/dbx-160-vu-mix-context-comparisons.1462579/) documents 4:1 kick at 1–3 dB, 4:1 snare up to 5 dB, limiting bass at 3–5 dB (plugin comparison, not hardware); [tracking with a 160A](https://gearspace.com/threads/best-vocal-tracking-compressor-period.430772/page-15) reports 2–4:1 and 2–6 dB in OverEasy; [aggressive bass](https://gearspace.com/threads/aggressive-bass-tone.973601/) recommends 3:1 and 3–5 dB tracking with a 160/1176/LA type; [tracking use](https://gearspace.com/threads/simple-tracking-compressor-for-neve-1073-dpx-maybe-dbx-160a.1461486/) reports modest reductions with x/a/xt on snare, kick, vocals and acoustic; [kick blend](https://gearspace.com/threads/input-really-needed-on-this.20070/) reports 3–7 dB on kick with 160 or 160X; [mix bus](https://gearspace.com/threads/what-are-you-using-on-the-mix-bus-comp-eq-fx.1383152/) supports conservative ratios and reductions, not a dbx-specific numerical recommendation.
- **GroupDIY** — [dbx 160VU clone](https://groupdiy.com/threads/dbx-160vu-clone.30006/) calls the 160VU a favorite for kick and bass; [CLX-VU build thread](https://groupdiy.com/threads/clx-vu-build-thread-dbx-160vu-update-rev-3.43548/page-2) describes useful bass control in a rock mix. Qualitative support only, not quantitative settings.
- **K** — [Daddy Kev / MusicRadar compression guide](https://www.musicradar.com/news/guide-to-compression-daddy-kev). Independent engineer guide, general compression (not dbx-specific), gives acoustic 2–6:1/1–4 dB, electric 1.5–3:1/0–2 dB, synth 2–8:1/2–5 dB, snare 2–3:1/1–3 dB, hat 2–6:1/1–5 dB, pop vocals 2–8:1/2–5 dB. Settings for separately adjustable attack/release are not carried over.
- **S/SOS** — [Sound On Sound, Compression & Limiting](https://www.soundonsound.com/techniques/compression-limiting), notes distorted guitar self-compresses, and advocates source-dependent compression; [Mix Tips: Kick & Bass](https://www.soundonsound.com/techniques/mix-tips-kick-bass), kick 3–4:1, dbx/1176 for bass; [Mix Compression guide](https://www.soundonsound.com/techniques/sos-guide-mix-compression), gentle mix use dependent on material.
- **P** — [ProSoundWeb, Essentials of Compression](https://www.prosoundweb.com/the-essentials-of-compression-using-compressors/2/). Useful moderate GR baseline and 6:1 to limiting ratios for bass/kick.

## Preset table

The per-row research keys identify the anchor, not a claim that every preset's exact settings appear verbatim in a source. Values not explicitly given by a source (especially makeup and thresholds, and instrument-specific subdivisions) are adaptations. All thresholds were bench checked on the existing calibrated native core rather than chosen arbitrarily. The ideal hard-knee formula is only the starting guess; the actual MKII meter was measured with a 400 ms tone at 44.1 kHz and 512 samples/block. The nominal target is the measured reference point within the musical range.

| Category | Preset | Ratio | Target GR (dB) | Reference GR (dB) | Threshold (Vrms) | Makeup (dB) | Measured GR (dB) | Evidence |
|---|---|---:|---:|---:|---:|---:|---:|---|
| Drums | Kick - Punch | 4:1 | 3–6 | 4.5 | 0.616 | +3 | 4.508 | VU/G/SOS |
| Drums | Kick - Tight and Thick | 6:1 | 12–15 | 15 | 0.157 | +6 | 14.986 | A |
| Drums | Snare - Natural | 4:1 | 2–5 | 3 | 0.775 | +1.5 | 3.000 | G/K |
| Drums | Snare - Crack | 8:1 | 6–10 | 8 | 0.429 | +4 | 8.032 | VU |
| Drums | Toms - Tight | 4:1 | 4–6 | 5 | 0.570 | +3 | 5.018 | A/VU |
| Drums | Hi-Hat - Control | 2:1 | 1–3 | 2 | 0.775 | +1 | 2.000 | K |
| Drums | Overheads - Gentle | 2:1 | 1–3 | 1.5 | 0.870 | +0 | 1.493 | A/S |
| Drums | Drum Bus - Glue | 2:1 | 2–4 | 3 | 0.616 | +1.5 | 3.005 | A/VU |
| Drums | Room - Crush | 10:1 | 10–15 | 12 | 0.267 | +6 | 11.999 | A/165 |
| Bass | Bass DI - Even | 4:1 | 4–8 | 6 | 0.489 | +3 | 6.025 | VU |
| Bass | Bass - Pick Limiter | 120:1 | 3–5 | 4 | 0.772 | +2 | 4.000 | G/P |
| Bass | Bass - Fingerstyle | 3:1 | 3–5 | 4 | 0.616 | +2 | 4.007 | 165/G |
| Bass | Bass - Long Sustain | 4:1 | 10–12 | 11 | 0.229 | +6 | 11.008 | A/XT |
| Bass | Synth Bass - Level | 4:1 | 10–12 | 10 | 0.267 | +5 | 9.999 | A |
| Guitars | Rhythm - High Gain | 2:1 | 0–2 | 1 | 0.976 | +0 | 0.990 | K/S/G |
| Guitars | Rhythm - Hot Peaks | 5:1 | 1–3 | 2 | 0.921 | +0 | 1.990 | A/G |
| Guitars | Lead - Natural | 3:1 | 2–4 | 3 | 0.732 | +2 | 3.000 | 165/G |
| Guitars | Lead - Sustain | 4:1 | 4–8 | 5.5 | 0.528 | +3.5 | 5.520 | A/165 |
| Guitars | Clean Electric - Even | 2.5:1 | 1–3 | 2 | 0.837 | +1 | 1.995 | K/G |
| Acoustic | Acoustic - Strumming | 3:1 | 5–7 | 6 | 0.436 | +3 | 6.025 | G/K |
| Acoustic | Acoustic - Fingerpicking | 2:1 | 1–3 | 2.5 | 0.691 | +1.5 | 2.502 | K |
| Vocals | Lead Vocal - Smooth | 3:1 | 3–6 | 4.5 | 0.565 | +2.5 | 4.512 | 165/G |
| Vocals | Lead Vocal - Level | 4:1 | 6–10 | 8 | 0.360 | +4 | 8.036 | A/XT |
| Vocals | Rock Vocal - Control | 5:1 | 2–5 | 4 | 0.691 | +2 | 4.003 | K/A |
| Vocals | Backing Vocals - Even | 4:1 | 4–6 | 5 | 0.570 | +2.5 | 5.018 | A/XT/G |
| Keys and Brass | Piano - Level | 2:1 | 2–4 | 3 | 0.616 | +2 | 3.005 | 165/S |
| Keys and Brass | Lead Synth - Control | 5:1 | 2–5 | 3.5 | 0.742 | +2 | 3.505 | K/A |
| Keys and Brass | Horns - Even | 4:1 | 3–5 | 4 | 0.665 | +2 | 4.005 | XT/165/G |
| Bus and Limiting | Mix Bus - Gentle | 1.5:1 | 1–2 | 1.5 | 0.732 | +0.5 | 1.500 | 165/S/G |
| Bus and Limiting | Peak Limiting - RMS | 20:1 | 2–4 | 3 | 0.854 | +0 | 2.992 | A/XT/P |

Maximum observed absolute GR deviation: 0.036 dB across all 30 presets. No solver or callback errors. This is a steady sine calibration, not a prediction that every music track will reach the same GR. The actual gain reduction depends on input level and the preserved original detector/attack/release.
