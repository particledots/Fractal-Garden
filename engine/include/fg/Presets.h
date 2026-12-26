// The 22 factory presets (16 in 1.4.0; the six canon presets appended in 1.4.1). A preset is a whole musical starting point: the 64 steps, LENGTH, the musical controls and the two
// random seeds, so it plays the same way every time it is loaded. It never touches the pattern bank, the MIDI channel, the CC numbers,
// the bend range, Resize method or the filters. Presets 1 to 16 are our own patterns;
// the canon presets arrange Pachelbel's Canon in D, which is out of copyright.

#pragma once

#include <fg/Steps.h>

#include <cstdint>
#include <utility>
#include <vector>

namespace fg
{
    inline constexpr int kNumPresets = 22;

    struct Preset
    {
        const char* name = "";
        const char* instrument = "";          // the kind of sound it suits
        const char* hear = "";                // one line: what you hear
        int length = 16;
        StepData steps;
        std::vector<std::pair<const char*, float>> settings;    // only the controls that differ from their default, in real units
        std::uint32_t seed = 1, branchSeed = 1;
    };

    // The controls a preset owns: each is put to the preset's value, or to its default when the preset does not name it.
    const std::vector<const char*>& presetControlIds();

    Preset makePreset (int index);            // 0 to 21 (out of range is pulled in)
}
