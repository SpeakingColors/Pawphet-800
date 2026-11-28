// Plugin parameters: one automatable parameter per engine parameter (same ids as the engine and the mockup).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "pawphet/Params.h"
#include "PresetsGen.h"
#include "ui/Layout.h"

namespace pawphet
{
enum class Kind { Float, Int, Bool, Choice };
struct Spec { const char* id; const char* name; Kind kind; double mn, mx, def; };

inline double initValue (const char* id, double fallback)
{
    for (const auto& kv : initSound) if (! std::strcmp (kv.id, id)) return kv.v;
    return fallback;
}

inline const juce::StringArray& polyChoices() { static const juce::StringArray c { "8", "16", "32", "64", "128", "256" }; return c; }
inline const juce::StringArray& osChoices()   { static const juce::StringArray c { "ECO 2x", "HQ 4x" }; return c; }

// engine value from a stored parameter value, and back (poly and os are choices)
inline double toEngine (const char* id, double v)
{
    if (! std::strcmp (id, "poly")) return polyChoices()[(int) v].getIntValue();
    if (! std::strcmp (id, "os")) return (int) v == 0 ? 2 : 4;
    return v;
}
inline double fromEngine (const char* id, double v)
{
    if (! std::strcmp (id, "poly")) return (double) polyChoices().indexOf (juce::String ((int) v));
    if (! std::strcmp (id, "os")) return v >= 3 ? 1.0 : 0.0;
    return v;
}

inline Spec specFor (const ParamInfo& pi)
{
    using namespace layout;
    const char* id = pi.id; const double d = initValue (id, pi.def);
    for (const auto& k : knobs) if (! std::strcmp (k.id, id)) return { id, k.label, k.isInt ? Kind::Int : Kind::Float, k.mn, k.mx, d };
    struct B { const char* id; const char* name; };
    static const B bools[] = { {"pmDestA","Poly Mod to Osc A"}, {"pmDestF","Poly Mod to Filter"}, {"lfoFreq","LFO to Pitch"}, {"lfoPW","LFO to Pulse Width"}, {"lfoFilt","LFO to Filter"},
        {"aSaw","Osc A Saw"}, {"aTri","Osc A Triangle"}, {"aPulse","Osc A Pulse"}, {"sync","Hard Sync"}, {"bSaw","Osc B Saw"}, {"bTri","Osc B Triangle"}, {"bPulse","Osc B Pulse"},
        {"bKbd","Osc B Keyboard"}, {"arp","Arpeggiator"}, {"seq","Sequencer"}, {"hold","Hold"}, {"layerOct","Octave Layer"}, {"layerSub","Sub Layer"} };
    for (const auto& b : bools) if (! std::strcmp (b.id, id)) return { id, b.name, Kind::Bool, 0, 1, d };
    if (! std::strcmp (id, "dlyDiv"))   return { id, "Delay Time", Kind::Int, 0, 5, d };
    if (! std::strcmp (id, "vmode"))    return { id, "Voice Mode", Kind::Int, 0, 5, d };
    if (! std::strcmp (id, "lfoShape")) return { id, "LFO Shape", Kind::Int, 0, 5, d };
    if (! std::strcmp (id, "lfoMode"))  return { id, "LFO Mode", Kind::Int, 0, 2, d };
    if (! std::strcmp (id, "arpMode"))  return { id, "Arp Mode", Kind::Int, 0, 3, d };
    if (! std::strcmp (id, "arpRate"))  return { id, "Arp Rate", Kind::Int, 0, 3, d };
    if (! std::strcmp (id, "arpOct"))   return { id, "Arp Octaves", Kind::Int, 1, 3, d };
    if (! std::strcmp (id, "arpGate"))  return { id, "Arp Gate", Kind::Float, 0.25, 1.0, d };
    if (! std::strcmp (id, "tune"))     return { id, "Master Tune", Kind::Int, -100, 100, 0 };
    if (! std::strcmp (id, "velSens"))  return { id, "Velocity Sensitivity", Kind::Float, 0, 1, 0.55 };
    if (! std::strcmp (id, "trim"))     return { id, "Preset Trim", Kind::Float, -24, 24, 0 };
    if (! std::strcmp (id, "poly"))     return { id, "Polyphony", Kind::Choice, 0, 5, 2 };
    if (! std::strcmp (id, "os"))       return { id, "Quality", Kind::Choice, 0, 1, 1 };
    return { id, id, Kind::Float, 0, 1, d };
}

inline bool isPluginParam (const char* id) { return std::strcmp (id, "bpm") != 0; }   // tempo comes from the host

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    int n; const auto* t = paramTable (n);
    for (int i = 0; i < n; ++i)
    {
        if (! isPluginParam (t[i].id)) continue;
        const Spec s = specFor (t[i]); const ParameterID pid { s.id, 1 };
        const bool hidden = ! std::strcmp (s.id, "trim");
        auto attrs = AudioParameterFloatAttributes().withAutomatable (! hidden);
        switch (s.kind)
        {
            case Kind::Bool:   l.add (std::make_unique<AudioParameterBool> (pid, s.name, s.def != 0)); break;
            case Kind::Int:    l.add (std::make_unique<AudioParameterFloat> (pid, s.name, NormalisableRange<float> ((float) s.mn, (float) s.mx, 1.0f), (float) s.def, attrs)); break;
            case Kind::Choice: l.add (std::make_unique<AudioParameterChoice> (pid, s.name, s.id == std::string ("poly") ? polyChoices() : osChoices(), (int) s.def)); break;
            default:           l.add (std::make_unique<AudioParameterFloat> (pid, s.name, NormalisableRange<float> ((float) s.mn, (float) s.mx), (float) s.def, attrs)); break;
        }
    }
    return l;
}
}
