#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "ReversoEngine.h"

namespace ids
{
#define RV_ID(name) inline const juce::String name { #name };
RV_ID (mix) RV_ID (outDb) RV_ID (predelay) RV_ID (size) RV_ID (decay) RV_ID (damp) RV_ID (diffusion)
RV_ID (modDepth) RV_ID (modRate) RV_ID (freeze) RV_ID (swBlend) RV_ID (swLen) RV_ID (swCurve) RV_ID (route)
RV_ID (revMix) RV_ID (revLen) RV_ID (revSync) RV_ID (revFb) RV_ID (revXf) RV_ID (revSwell) RV_ID (revOff)
RV_ID (lowCut) RV_ID (highCut) RV_ID (width) RV_ID (duck) RV_ID (duckRel)
#undef RV_ID
}

inline const juce::StringArray kRouteNames { "Parallel", "Reverse > Reverb", "Reverb > Reverse" };
inline const juce::StringArray kSyncNames  { "Off", "1/16", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2", "1/2D", "1/1" };

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    int v = 1; // parameter version hint

    auto lin = [] (float a, float b, float step = 0.01f) { return NormalisableRange<float> (a, b, step); };
    auto skew = [] (float a, float b, float centre, float step = 0.01f)
    { NormalisableRange<float> r (a, b, step); r.setSkewForCentre (centre); return r; };

    auto addF = [&] (const String& id, const String& name, NormalisableRange<float> r, float def, const String& unit,
                     int decimals)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (
            ParameterID { id, v }, name, r, def,
            AudioParameterFloatAttributes().withLabel (unit).withStringFromValueFunction (
                [decimals, unit] (float x, int) { return String (x, decimals) + (unit.isEmpty() ? "" : " " + unit); })));
    };

    addF (ids::mix,       "Mix",            lin (0, 100, 0.1f),        35,   "%",  0);
    addF (ids::outDb,     "Output",         lin (-24, 12, 0.1f),       0,    "dB", 1);
    addF (ids::predelay,  "Pre-delay",      skew (0, 500, 60, 1),      20,   "ms", 0);
    addF (ids::size,      "Size",           lin (0, 100, 0.1f),        55,   "",   0);
    addF (ids::decay,     "Decay",          skew (0.2f, 30, 3),        3.5f, "s",  2);
    addF (ids::damp,      "HF Damping",     skew (500, 20000, 4000, 1), 6000, "Hz", 0);
    addF (ids::diffusion, "Diffusion",      lin (0, 100, 0.1f),        75,   "%",  0);
    addF (ids::modDepth,  "Mod Depth",      lin (0, 100, 0.1f),        30,   "%",  0);
    addF (ids::modRate,   "Mod Rate",       skew (0.05f, 5, 0.5f),     0.6f, "Hz", 2);
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { ids::freeze, v }, "Freeze", false));

    addF (ids::swBlend,   "Swell Blend",    lin (0, 100, 0.1f),        0,    "%",  0);
    addF (ids::swLen,     "Swell Length",   skew (50, 1500, 400, 1),   450,  "ms", 0);
    addF (ids::swCurve,   "Swell Curve",    skew (0.3f, 6, 2),         2,    "",   2);

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ids::route, v }, "Routing", kRouteNames, 1));
    addF (ids::revMix,    "Reverse Mix",    lin (0, 100, 0.1f),        50,   "%",  0);
    addF (ids::revLen,    "Reverse Length", skew (20, 2000, 400, 1),   400,  "ms", 0);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { ids::revSync, v }, "Tempo Sync", kSyncNames, 0));
    addF (ids::revFb,     "Feedback",       lin (0, 95, 0.1f),         30,   "%",  0);
    addF (ids::revXf,     "Crossfade",      lin (1, 50, 0.1f),         15,   "%",  0);
    addF (ids::revSwell,  "Swell Shape",    lin (0, 100, 0.1f),        50,   "%",  0);
    addF (ids::revOff,    "Stereo Offset",  lin (0, 90, 0.1f),         0,    "%",  0);

    addF (ids::lowCut,    "Low Cut",        skew (20, 1000, 150, 1),   150,  "Hz", 0);
    addF (ids::highCut,   "High Cut",       skew (1000, 20000, 6000, 1), 9000, "Hz", 0);
    addF (ids::width,     "Width",          lin (0, 200, 0.1f),        100,  "%",  0);
    addF (ids::duck,      "Ducking",        lin (0, 100, 0.1f),        0,    "%",  0);
    addF (ids::duckRel,   "Duck Release",   skew (20, 2000, 300, 1),   250,  "ms", 0);

    return { p.begin(), p.end() };
}

// Cached raw pointers -> lock-free reads on the audio thread.
struct ParamCache
{
    std::atomic<float>* a[26] {};
    explicit ParamCache (juce::AudioProcessorValueTreeState& s)
    {
        const juce::String order[] = { ids::mix, ids::outDb, ids::predelay, ids::size, ids::decay, ids::damp, ids::diffusion,
                                       ids::modDepth, ids::modRate, ids::freeze, ids::swBlend, ids::swLen, ids::swCurve,
                                       ids::route, ids::revMix, ids::revLen, ids::revSync, ids::revFb, ids::revXf,
                                       ids::revSwell, ids::revOff, ids::lowCut, ids::highCut, ids::width, ids::duck, ids::duckRel };
        for (int i = 0; i < 26; ++i) a[i] = s.getRawParameterValue (order[i]);
    }
    rv::Params read() const
    {
        auto g = [this] (int i) { return (double) a[i]->load (std::memory_order_relaxed); };
        rv::Params p;
        p.mix = g (0); p.outDb = g (1); p.predelayMs = g (2); p.size = g (3); p.decay = g (4); p.damp = g (5);
        p.diffusion = g (6); p.modDepth = g (7); p.modRate = g (8); p.freeze = g (9) > 0.5;
        p.swBlend = g (10); p.swLenMs = g (11); p.swCurve = g (12); p.route = (int) g (13);
        p.revMix = g (14); p.revLenMs = g (15); p.revSync = (int) g (16); p.revFb = g (17); p.revXf = g (18);
        p.revSwell = g (19); p.revOff = g (20); p.lowCut = g (21); p.highCut = g (22); p.width = g (23);
        p.duck = g (24); p.duckRelMs = g (25);
        return p;
    }
};
