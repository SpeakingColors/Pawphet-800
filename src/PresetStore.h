// Presets: bank A is factory (generated from the mockup), banks B to G are the user's, stored as JSON files
// in <app data>/Studio 87/Pawphet-800/presets. Nothing is ever sent anywhere.
#pragma once
#include <juce_core/juce_core.h>
#include <map>
#include "Parameters.h"

namespace pawphet
{
// 999 slots in total over 7 banks: A to F hold 143, G holds 141
inline int slotsIn (int bank) { return bank < 6 ? 143 : 141; }

struct PresetEntry
{
    int num = 1; juce::String name, cat, genre;
    std::vector<std::pair<juce::String, double>> p;   // only keys that differ from INIT for factory sounds; every key for user sounds
};
inline const juce::String bankLetters = "ABCDEFG";

class PresetStore
{
public:
    PresetStore()
    {
        root = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Studio 87").getChildFile ("Pawphet-800").getChildFile ("presets");
        for (int i = 0; i < (int) std::size (factory); ++i)
        {
            PresetEntry e; e.num = i + 1; e.name = factory[i].name; e.cat = factory[i].cat; e.genre = factory[i].genre;
            for (int k = 0; k < factory[i].n; ++k) e.p.push_back ({ factory[i].kv[k].id, factory[i].kv[k].v });
            banks[0].push_back (e);
        }
        for (int b = 1; b < 7; ++b) load (b);
        loadHistory();
    }

    std::vector<PresetEntry> list (int bank) const { auto v = banks[bank]; std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.num < b.num; }); return v; }
    const PresetEntry* find (int bank, int num) const { for (auto& e : banks[bank]) if (e.num == num) return &e; return nullptr; }

    // full parameter values of a stored sound (INIT plus its own settings)
    static std::vector<std::pair<juce::String, double>> expand (const PresetEntry& e)
    {
        std::map<juce::String, double> m;
        for (const auto& kv : initSound) m[kv.id] = kv.v;
        m["trim"] = 0;
        for (auto& kv : e.p) m[kv.first] = kv.second;
        return { m.begin(), m.end() };
    }

    void save (int bank, const PresetEntry& e)
    {
        if (bank < 1 || bank > 6) return;
        auto& v = banks[bank]; v.erase (std::remove_if (v.begin(), v.end(), [&] (auto& x) { return x.num == e.num; }), v.end());
        v.push_back (e); write (bank);
    }

    struct Hist { int bank, num; juce::String name; };
    std::vector<Hist> history;
    void pushHistory (int bank, int num, const juce::String& name)
    {
        history.erase (std::remove_if (history.begin(), history.end(), [&] (auto& h) { return h.bank == bank && h.num == num; }), history.end());
        history.insert (history.begin(), { bank, num, name }); if (history.size() > 8) history.resize (8);
        juce::Array<juce::var> a; for (auto& h : history) { auto* o = new juce::DynamicObject(); o->setProperty ("b", h.bank); o->setProperty ("n", h.num); o->setProperty ("name", h.name); a.add (juce::var (o)); }
        root.createDirectory(); root.getChildFile ("history.json").replaceWithText (juce::JSON::toString (juce::var (a)));
    }

private:
    juce::File root; std::vector<PresetEntry> banks[7];
    juce::File fileFor (int b) const { return root.getChildFile ("bank_" + juce::String::charToString (bankLetters[b]) + ".json"); }
    void write (int b) const
    {
        juce::Array<juce::var> arr;
        for (auto& e : banks[b])
        {
            auto* o = new juce::DynamicObject(); o->setProperty ("num", e.num); o->setProperty ("name", e.name); o->setProperty ("cat", e.cat); o->setProperty ("genre", e.genre);
            auto* pp = new juce::DynamicObject(); for (auto& kv : e.p) pp->setProperty (kv.first, kv.second); o->setProperty ("p", juce::var (pp)); arr.add (juce::var (o));
        }
        root.createDirectory(); fileFor (b).replaceWithText (juce::JSON::toString (juce::var (arr)));
    }
    void load (int b)
    {
        auto f = fileFor (b); if (! f.existsAsFile()) return;
        auto v = juce::JSON::parse (f); if (! v.isArray()) return;
        for (auto& x : *v.getArray())
        {
            if (! x.isObject()) continue;
            PresetEntry e; e.num = juce::jlimit (1, slotsIn (b), (int) x["num"]); e.name = x["name"].toString().substring (0, 24); e.cat = x["cat"].toString(); e.genre = x["genre"].toString();
            if (auto* o = x["p"].getDynamicObject())
                for (auto& pr : o->getProperties())
                {
                    int idx = paramIndex (pr.name.toString().toRawUTF8());   // unknown keys are ignored
                    if (idx >= 0 && (pr.value.isDouble() || pr.value.isInt() || pr.value.isInt64())) e.p.push_back ({ pr.name.toString(), (double) pr.value });
                }
            banks[b].push_back (e);
        }
    }
    void loadHistory()
    {
        auto v = juce::JSON::parse (root.getChildFile ("history.json")); if (! v.isArray()) return;
        for (auto& x : *v.getArray()) if (x.isObject()) history.push_back ({ juce::jlimit (0, 6, (int) x["b"]), (int) x["n"], x["name"].toString() });
    }
};
}
