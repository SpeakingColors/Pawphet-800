// Plugin parameters: one automatable parameter per engine parameter (same ids as the engine and the mockup).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "pawphet/Params.h"
#include "PresetsGen.h"
#include "ui/Layout.h"
#include <map>
#include <string>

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

// readable automation name for the parameters whose knob label is short ("MIX" exists in several modules)
inline juce::String niceName (const char* id, const char* label)
{
    const juce::String s (id), l (label);
    auto pre = [&] (const char* p, const char* name) { return s.startsWith (p) ? juce::String (name) + " " + l : juce::String(); };
    if (s.length() >= 3 && s[0] == 'e' && juce::CharacterFunctions::isDigit (s[1]))
    {
        static const std::map<juce::String, juce::String> n { { "on", "On" }, { "ty", "Type" }, { "f", "Freq" }, { "g", "Gain" }, { "q", "Q" }, { "dy", "Dynamic" }, { "th", "Threshold" }, { "dg", "Dyn Gain" }, { "sa", "Sat Type" }, { "am", "Sat Amount" } };
        auto it = n.find (s.substring (2)); return "EQ " + s.substring (1, 2) + " " + (it != n.end() ? it->second : s.substring (2));
    }
    if (s.length() == 3 && s[0] == 'm' && juce::CharacterFunctions::isDigit (s[1])) return "Mod " + s.substring (1, 2) + (s[2] == 's' ? " Source" : s[2] == 'd' ? " Destination" : " Amount");
    for (auto r : { pre ("drive", "Drive"), pre ("trans", "Drive"), pre ("fuzz", "Drive"), pre ("drvMix", "Drive"), pre ("cho", "Chorus"), pre ("dly", "Delay"), pre ("rev", "Reverb"),
                    pre ("lex", "Lexicat"), pre ("op", "Opto"), pre ("ott", "OTT"), pre ("dm", "Multiband"), pre ("me", "Mod Env"), pre ("lfo2", "LFO 2") })
        if (r.isNotEmpty()) return r;
    return l.isNotEmpty() ? l : s;
}

inline Spec specFor (const ParamInfo& pi)
{
    using namespace layout;
    const char* id = pi.id; const double d = initValue (id, pi.def);
    static std::map<std::string, std::string> names;   // keeps the generated names alive
    for (const auto& k : knobs) if (! std::strcmp (k.id, id)) { auto& n = names[id]; n = niceName (id, k.label).toStdString(); return { id, n.c_str(), k.isInt ? Kind::Int : Kind::Float, k.mn, k.mx, d }; }
    struct B { const char* id; const char* name; };
    static const B bools[] = { {"pmDestA","Poly Mod to Osc A"}, {"pmDestF","Poly Mod to Filter"}, {"lfoFreq","LFO to Pitch"}, {"lfoPW","LFO to Pulse Width"}, {"lfoFilt","LFO to Filter"},
        {"aSaw","Osc A Saw"}, {"aTri","Osc A Triangle"}, {"aPulse","Osc A Pulse"}, {"sync","Hard Sync"}, {"bSaw","Osc B Saw"}, {"bTri","Osc B Triangle"}, {"bPulse","Osc B Pulse"},
        {"bKbd","Osc B Keyboard"}, {"arp","Arpeggiator"}, {"seq","Sequencer"}, {"hold","Hold"}, {"layerOct","Octave Layer"}, {"layerSub","Sub Layer"},
        {"pmDestM","FM Follows Filter Env"}, {"pmExp","Expo FM"}, {"lfoFM","LFO to FM"} };
    for (const auto& b : bools) if (! std::strcmp (b.id, id)) return { id, b.name, Kind::Bool, 0, 1, d };
    if (! std::strcmp (id, "lfo2Shape")) return { id, "LFO 2 Shape", Kind::Int, 0, 5, d };
    if (! std::strcmp (id, "lfo2Mode"))  return { id, "LFO 2 Mode", Kind::Int, 0, 2, d };
    { const juce::String s (id); if (s.length() == 3 && s[0] == 'm' && juce::CharacterFunctions::isDigit (s[1]) && (s[2] == 's' || s[2] == 'd'))
        { auto& n = names[id]; n = niceName (id, "").toStdString(); return { id, n.c_str(), Kind::Int, 0, s[2] == 's' ? 10.0 : 16.0, d }; } }
    for (const auto& p : paramDefs) if (! std::strcmp (p.id, id))
    {
        auto& n = names[id]; n = niceName (id, "").toStdString();
        const bool isBool = p.isInt && p.mn == 0 && p.mx == 1;
        return { id, n.c_str(), isBool ? Kind::Bool : p.isInt ? Kind::Int : Kind::Float, p.mn, p.mx, d };
    }
    if (! std::strcmp (id, "dlyDiv"))   return { id, "Delay Time", Kind::Int, 0, 8, d };
    if (! std::strcmp (id, "dlySync"))  return { id, "Delay Free Time", Kind::Bool, 0, 1, d };
    if (! std::strcmp (id, "dlyRst"))   return { id, "Delay Clear On", Kind::Int, 0, 5, d };
    if (! std::strcmp (id, "vmode"))    return { id, "Voice Mode", Kind::Int, 0, 5, d };
    if (! std::strcmp (id, "lfoShape")) return { id, "LFO Shape", Kind::Int, 0, 5, d };
    if (! std::strcmp (id, "lfoMode"))  return { id, "LFO Mode", Kind::Int, 0, 2, d };
    if (! std::strcmp (id, "arpMode"))  return { id, "Arp Mode", Kind::Int, 0, 3, d };
    if (! std::strcmp (id, "arpRate"))  return { id, "Arp Rate", Kind::Int, 0, 3, d };
    if (! std::strcmp (id, "arpOct"))   return { id, "Arp Octaves", Kind::Int, 1, 3, d };
    if (! std::strcmp (id, "arpGate"))  return { id, "Arp Gate", Kind::Float, 0.25, 1.0, d };
    if (! std::strcmp (id, "tune"))     return { id, "Master Tune", Kind::Int, -100, 100, 0 };
    if (! std::strcmp (id, "velSens"))  return { id, "Velocity Sensitivity", Kind::Float, 0, 1, 0.55 };
    if (! std::strcmp (id, "trim"))     return { id, "Preset Trim", Kind::Float, -24, 30, 0 };
    if (! std::strcmp (id, "poly"))     return { id, "Polyphony", Kind::Choice, 0, 5, 2 };
    if (! std::strcmp (id, "os"))       return { id, "Quality", Kind::Choice, 0, 1, 1 };
    return { id, id, Kind::Float, 0, 1, d };
}

inline bool isPluginParam (const char* id)   // tempo comes from the host; wheels and aftertouch come from MIDI (performance, not part of a sound)
{ return std::strcmp (id, "bpm") && std::strcmp (id, "mw") && std::strcmp (id, "at") && std::strcmp (id, "bend"); }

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
