#pragma once
#include <array>

namespace mkii::presets {
struct Preset {
    const char* category;
    const char* name;
    float ratio, threshold, makeup, lowGR, highGR, nominalGR;
    const char* source;
};
inline constexpr float mix = 100.0f;
inline constexpr std::array<Preset,30> bank{{
    {"Drums", "Kick - Punch", 4.000f, 0.616f, 3.000f, 3.000f, 6.000f, 4.500f, "VU/G/SOS"},
    {"Drums", "Kick - Tight and Thick", 6.000f, 0.157f, 6.000f, 12.000f, 15.000f, 15.000f, "A"},
    {"Drums", "Snare - Natural", 4.000f, 0.775f, 1.500f, 2.000f, 5.000f, 3.000f, "G/K"},
    {"Drums", "Snare - Crack", 8.000f, 0.429f, 4.000f, 6.000f, 10.000f, 8.000f, "VU"},
    {"Drums", "Toms - Tight", 4.000f, 0.570f, 3.000f, 4.000f, 6.000f, 5.000f, "A/VU"},
    {"Drums", "Hi-Hat - Control", 2.000f, 0.775f, 1.000f, 1.000f, 3.000f, 2.000f, "K"},
    {"Drums", "Overheads - Gentle", 2.000f, 0.870f, 0.000f, 1.000f, 3.000f, 1.500f, "A/S"},
    {"Drums", "Drum Bus - Glue", 2.000f, 0.616f, 1.500f, 2.000f, 4.000f, 3.000f, "A/VU"},
    {"Drums", "Room - Crush", 10.000f, 0.267f, 6.000f, 10.000f, 15.000f, 12.000f, "A/165"},
    {"Bass", "Bass DI - Even", 4.000f, 0.489f, 3.000f, 4.000f, 8.000f, 6.000f, "VU"},
    {"Bass", "Bass - Pick Limiter", 120.000f, 0.772f, 2.000f, 3.000f, 5.000f, 4.000f, "G/P"},
    {"Bass", "Bass - Fingerstyle", 3.000f, 0.616f, 2.000f, 3.000f, 5.000f, 4.000f, "165/G"},
    {"Bass", "Bass - Long Sustain", 4.000f, 0.229f, 6.000f, 10.000f, 12.000f, 11.000f, "A/XT"},
    {"Bass", "Synth Bass - Level", 4.000f, 0.267f, 5.000f, 10.000f, 12.000f, 10.000f, "A"},
    {"Guitars", "Rhythm - High Gain", 2.000f, 0.976f, 0.000f, 0.000f, 2.000f, 1.000f, "K/S/G"},
    {"Guitars", "Rhythm - Hot Peaks", 5.000f, 0.921f, 0.000f, 1.000f, 3.000f, 2.000f, "A/G"},
    {"Guitars", "Lead - Natural", 3.000f, 0.732f, 2.000f, 2.000f, 4.000f, 3.000f, "165/G"},
    {"Guitars", "Lead - Sustain", 4.000f, 0.528f, 3.500f, 4.000f, 8.000f, 5.500f, "A/165"},
    {"Guitars", "Clean Electric - Even", 2.500f, 0.837f, 1.000f, 1.000f, 3.000f, 2.000f, "K/G"},
    {"Acoustic", "Acoustic - Strumming", 3.000f, 0.436f, 3.000f, 5.000f, 7.000f, 6.000f, "G/K"},
    {"Acoustic", "Acoustic - Fingerpicking", 2.000f, 0.691f, 1.500f, 1.000f, 3.000f, 2.500f, "K"},
    {"Vocals", "Lead Vocal - Smooth", 3.000f, 0.565f, 2.500f, 3.000f, 6.000f, 4.500f, "165/G"},
    {"Vocals", "Lead Vocal - Level", 4.000f, 0.360f, 4.000f, 6.000f, 10.000f, 8.000f, "A/XT"},
    {"Vocals", "Rock Vocal - Control", 5.000f, 0.691f, 2.000f, 2.000f, 5.000f, 4.000f, "K/A"},
    {"Vocals", "Backing Vocals - Even", 4.000f, 0.570f, 2.500f, 4.000f, 6.000f, 5.000f, "A/XT/G"},
    {"Keys and Brass", "Piano - Level", 2.000f, 0.616f, 2.000f, 2.000f, 4.000f, 3.000f, "165/S"},
    {"Keys and Brass", "Lead Synth - Control", 5.000f, 0.742f, 2.000f, 2.000f, 5.000f, 3.500f, "K/A"},
    {"Keys and Brass", "Horns - Even", 4.000f, 0.665f, 2.000f, 3.000f, 5.000f, 4.000f, "XT/165/G"},
    {"Bus and Limiting", "Mix Bus - Gentle", 1.500f, 0.732f, 0.500f, 1.000f, 2.000f, 1.500f, "165/S/G"},
    {"Bus and Limiting", "Peak Limiting - RMS", 20.000f, 0.854f, 0.000f, 2.000f, 4.000f, 3.000f, "A/XT/P"},
}};
}
