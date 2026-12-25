#include <fg/Presets.h>

#include <algorithm>
#include <cstdlib>
#include <sstream>
#include <string>

namespace fg
{

namespace
{
    std::vector<std::string> words (const char* text)
    {
        std::istringstream in (text);
        std::vector<std::string> out;
        for (std::string w; in >> w;)
            out.push_back (w);
        return out;
    }

    // The pattern in short form. Notes are scale steps above the key note one octave above the Base note ("." is a step switched off).
    // Gates, ratchets (an index, 0 = x1) and slews repeat round if they are shorter than the pattern.
    void fill (Preset& p, int scale, const char* notes, const char* gates, const char* ratchets, const char* slews)
    {
        const auto n = words (notes), g = words (gates), r = words (ratchets), s = words (slews);
        p.length = std::clamp ((int) n.size(), 1, kNumSteps);
        const int octave = scaleSize (scale);
        for (int i = 0; i < kNumSteps; ++i)
        {
            const auto k = (std::size_t) (i % p.length);
            Step& step = p.steps.steps[(std::size_t) i];
            step = Step {};
            step.on = n[k] != ".";
            if (step.on)
                step.note = (std::uint8_t) degreeToStored (octave + std::atoi (n[k].c_str()), scale);
            step.gate = (std::uint8_t) std::atoi (g[k % g.size()].c_str());
            step.ratchet = (std::uint8_t) std::atoi (r[k % r.size()].c_str());
            step.slew = (std::uint8_t) std::atoi (s[k % s.size()].c_str());
            step.clamp();
        }
    }
}

const std::vector<const char*>& presetControlIds()
{
    static const std::vector<const char*> ids {
        id::branch, id::path, id::mutate, id::microRatchet, id::microSlew, id::microMod, id::perfRatchet, id::perfSlew, id::perfMutate,
        id::root, id::knobMode, id::scale, id::key, id::order, id::stepRate, id::ratio, id::modMode, id::pendRepeat,
        id::chanceForward, id::chanceBackward, id::chancePendulum, id::chancePingPong, id::chanceRandom, id::chanceDrunk,
        id::chanceRunMin, id::chanceRunMax, id::baseNote, id::rangeOctaves, id::pitchSnap };
    return ids;
}

Preset makePreset (int index)
{
    index = std::clamp (index, 0, kNumPresets - 1);
    Preset p;
    p.seed = 0x1001u + (std::uint32_t) index * 2u;
    p.branchSeed = 0x2001u + (std::uint32_t) index * 2u;
    switch (index)
    {
        case 0:
            p.name = "Slow Garden"; p.instrument = "Soft pad";
            p.hear = "Long overlapping-feeling notes that branch and return";
            fill (p, 3, "0 . 2 . 4 . . 1 3 . 5 . . 2 . .", "100", "0", "0");
            p.settings = { { "scale", 3.000000f }, { "stepRate", 1.000000f }, { "branch", 0.428571f }, { "path", 0.300000f }, { "rangeOctaves", 2.000000f } };
            break;
        case 1:
            p.name = "Glass Rain"; p.instrument = "Bells or mallets";
            p.hear = "Scattered bright drops in random order";
            fill (p, 16, "7 . 4 9 . 2 . 8 5 . 11 . 3 . 6 .", "30 45 25 60", "0", "0");
            p.settings = { { "scale", 16.000000f }, { "stepRate", 4.000000f }, { "order", 9.000000f } };
            break;
        case 2:
            p.name = "Tide Canon"; p.instrument = "Warm pluck or flute";
            p.hear = "A slow line that rolls forwards and back";
            fill (p, 1, "0 2 4 6 4 7 9 7 4 2 1 -1", "90", "0", "0");
            p.settings = { { "scale", 1.000000f }, { "stepRate", 2.000000f }, { "order", 2.000000f }, { "pendRepeat", 0.000000f } };
            break;
        case 3:
            p.name = "Night Drone"; p.instrument = "Drone or bowed pad";
            p.hear = "Very low held notes that drift";
            fill (p, 17, "0 0 3 0 -1 0 2 1", "100", "0", "0");
            p.settings = { { "scale", 17.000000f }, { "stepRate", 0.000000f }, { "baseNote", 36.000000f }, { "rangeOctaves", 1.000000f }, { "mutate", 0.120000f } };
            break;
        case 4:
            p.name = "Fern Unfolding"; p.instrument = "Marimba or harp";
            p.hear = "A short phrase that grows five variations";
            fill (p, 0, "0 2 4 7 . 4 2 .", "60 40", "0", "0");
            p.settings = { { "scale", 0.000000f }, { "stepRate", 4.000000f }, { "branch", 0.714286f }, { "path", 0.400000f } };
            break;
        case 5:
            p.name = "Moss Walk"; p.instrument = "Kalimba or koto";
            p.hear = "A wandering walk through a Japanese scale";
            fill (p, 19, "0 1 2 4 3 5 7 . 6 4 5 3 2 . 1 .", "55 80", "0", "0");
            p.settings = { { "scale", 19.000000f }, { "stepRate", 2.000000f }, { "order", 8.000000f } };
            break;
        case 6:
            p.name = "Satellite"; p.instrument = "Glassy synth";
            p.hear = "Triplets that close in and open out";
            fill (p, 23, "0 4 1 5 2 6 3 7 9 5 8 4 7 2", "45", "0", "0");
            p.settings = { { "scale", 23.000000f }, { "stepRate", 5.000000f }, { "order", 6.000000f } };
            break;
        case 7:
            p.name = "Bell Tower"; p.instrument = "Bells with long decay";
            p.hear = "Pages of peals in shifting order";
            fill (p, 21, "0 . . 3 . . 5 . 7 . 5 . 3 . . . 2 . . 4 . . 6 . 8 . 6 . 4 . . .", "40", "0", "0");
            p.settings = { { "scale", 21.000000f }, { "stepRate", 2.000000f }, { "order", 7.000000f }, { "rangeOctaves", 2.000000f } };
            break;
        case 8:
            p.name = "Slow Orbit"; p.instrument = "Electric piano";
            p.hear = "Seven steps that fold inwards against the bar";
            fill (p, 20, "0 3 1 4 2 6 5", "75", "0", "0");
            p.settings = { { "scale", 20.000000f }, { "stepRate", 2.000000f }, { "order", 4.000000f }, { "branch", 0.285714f }, { "path", 0.600000f } };
            break;
        case 9:
            p.name = "Wandering"; p.instrument = "Any soft synth";
            p.hear = "A melody that slowly rewrites itself";
            fill (p, 5, "0 . 4 2 . 7 . 4 5 . 2 . 3 1 . .", "65", "0", "0");
            p.settings = { { "scale", 5.000000f }, { "stepRate", 4.000000f }, { "mutate", 0.300000f } };
            break;
        case 10:
            p.name = "Moth Wings"; p.instrument = "Short percussive synth";
            p.hear = "Sudden flurries over a minor line";
            fill (p, 2, "0 3 . 5 7 . 4 . 2 6 . 1 8 . 3 .", "50", "0", "0");
            p.settings = { { "scale", 2.000000f }, { "stepRate", 4.000000f }, { "order", 9.000000f }, { "perfRatchet", 0.200000f }, { "knobMode", 2.000000f } };
            break;
        case 11:
            p.name = "Ornament Choir"; p.instrument = "Choir or string pad";
            p.hear = "Slow notes decorated with little turns";
            fill (p, 9, "0 2 4 2 5 4 1 3", "95", "0", "0");
            p.settings = { { "scale", 9.000000f }, { "stepRate", 2.000000f }, { "perfMutate", 0.600000f }, { "knobMode", 2.000000f } };
            break;
        case 12:
            p.name = "Root System"; p.instrument = "Round bass";
            p.hear = "A steady low groove with pushes";
            fill (p, 17, "0 . 0 3 . 0 . 2 0 . 5 . 4 3 . 1", "50 30 60 40", "0", "0");
            p.settings = { { "scale", 17.000000f }, { "stepRate", 6.000000f }, { "baseNote", 36.000000f }, { "rangeOctaves", 1.000000f } };
            break;
        case 13:
            p.name = "Clockwork"; p.instrument = "Drum synth or click";
            p.hear = "Ticking rhythm with rolls";
            fill (p, 24, "0 . 7 0 3 . 0 7 0 . 9 0 . 3 7 .", "25", "0 0 0 0 0 0 1 0 0 0 2 0 0 0 0 0", "0");
            p.settings = { { "scale", 24.000000f }, { "stepRate", 6.000000f }, { "rangeOctaves", 2.000000f } };
            break;
        case 14:
            p.name = "Ember Slide"; p.instrument = "Mono synth with glide";
            p.hear = "A sliding, tied line";
            fill (p, 11, "0 1 0 4 0 7 5 4 0 1 3 1 0 -2 0 2", "100 50 100 60", "0", "0 60 0 0 0 50 0 0 0 40 0 0 0 70 0 0");
            p.settings = { { "scale", 11.000000f }, { "stepRate", 6.000000f }, { "rangeOctaves", 2.000000f } };
            break;
        case 15:
            p.name = "Chance Meadow"; p.instrument = "Any pluck";
            p.hear = "Runs that keep choosing a new direction";
            fill (p, 4, "0 2 1 4 3 6 5 7 9 8 6 4 . 2 . 1", "60", "0", "0");
            p.settings = { { "scale", 4.000000f }, { "stepRate", 4.000000f }, { "order", 10.000000f }, { "chanceRunMin", 2.000000f }, { "chanceRunMax", 5.000000f }, { "branch", 0.142857f }, { "path", 0.000000f } };
            break;
        default:
            break;
    }
    return p;
}

} // namespace fg
