// Musical scales as 12-bit pitch-class masks (bit 0 = the key's root).
#pragma once
#include <cstdint>
#include <cmath>
#include <initializer_list>

namespace tune {

using NoteMask = uint16_t;
constexpr NoteMask kAllNotes = 0x0FFF;

struct Scale { const char* name; NoteMask intervals; };

constexpr NoteMask mask(std::initializer_list<int> steps) {
    NoteMask m = 0;
    for (int s : steps) m = (NoteMask) (m | (1u << s));
    return m;
}

// The last entry, Custom, takes its notes from the per-note switches instead.
inline const Scale kScales[] = {
    { "Chromatic",        kAllNotes },
    { "Major",            mask({ 0, 2, 4, 5, 7, 9, 11 }) },
    { "Minor",            mask({ 0, 2, 3, 5, 7, 8, 10 }) },
    { "Harmonic Minor",   mask({ 0, 2, 3, 5, 7, 8, 11 }) },
    { "Melodic Minor",    mask({ 0, 2, 3, 5, 7, 9, 11 }) },
    { "Major Pentatonic", mask({ 0, 2, 4, 7, 9 }) },
    { "Minor Pentatonic", mask({ 0, 3, 5, 7, 10 }) },
    { "Blues",            mask({ 0, 3, 5, 6, 7, 10 }) },
    { "Dorian",           mask({ 0, 2, 3, 5, 7, 9, 10 }) },
    { "Phrygian",         mask({ 0, 1, 3, 5, 7, 8, 10 }) },
    { "Lydian",           mask({ 0, 2, 4, 6, 7, 9, 11 }) },
    { "Mixolydian",       mask({ 0, 2, 4, 5, 7, 9, 10 }) },
    { "Custom",           0 },
};
constexpr int kNumScales = (int) (sizeof(kScales) / sizeof(kScales[0]));
constexpr int kCustomScale = kNumScales - 1;

inline int pitchClass(int note) { return ((note % 12) + 12) % 12; }

// Rotates a scale's intervals so bit n means "pitch class n (C = 0) is allowed".
inline NoteMask notesInKey(int key, NoteMask intervals) {
    NoteMask m = 0;
    for (int i = 0; i < 12; ++i)
        if (intervals & (1u << i)) m = (NoteMask) (m | (1u << pitchClass(key + i)));
    return m;
}

inline bool allows(NoteMask m, int note) { return (((unsigned) m >> (unsigned) pitchClass(note)) & 1u) != 0; }

// The allowed note closest to a (fractional) MIDI pitch; the mask must not be empty.
inline int nearestAllowed(float midi, NoteMask m) {
    const int centre = (int) std::lround(midi);
    int best = centre;
    float bestDist = 1e9f;
    for (int d = -7; d <= 7; ++d) {
        const int n = centre + d;
        const float dist = std::abs(midi - (float) n);
        if (allows(m, n) && dist < bestDist) { best = n; bestDist = dist; }
    }
    return best;
}

} // namespace tune
