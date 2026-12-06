// Presets: banks A to J are factory (generated from the mockup), K to N are the user's, stored as JSON files in
// <app data>/Studio 87/Pawphet-800/presets. Favorites and history live there too. Nothing is ever sent anywhere.
// Program numbers count across banks: 001 to 128 is bank A, 129 to 256 is bank B, and so on up to 1280 (end of J).
#pragma once
#include <juce_core/juce_core.h>
#include <map>
#include "Parameters.h"

namespace pawphet
{
constexpr int kBanks = 14, kFactoryBanks = 10, kSlots = 128;
inline int slotsIn (int) { return kSlots; }
inline bool isUserBank (int b) { return b >= kFactoryBanks && b < kBanks; }
inline int globalNum (int bank, int num) { return bank < kFactoryBanks ? bank * kSlots + num : num; }

struct PresetEntry
{
    int num = 1; juce::String name, cat, genre;
    std::vector<std::pair<juce::String, double>> p;   // only keys that differ from INIT for factory sounds; every key for user sounds
};
inline const juce::String bankLetters = "ABCDEFGHIJKLMN";
inline const char* bankName (int b)
{
    static const char* n[] = { "CLASSIC", "FM & BELLS", "TRANCE & HANDS UP", "HARD DANCE", "BASS", "SYNTHWAVE & CYBER", "CHIP & GAME", "FX & SPACE", "BASS 2 & DNB", "MONO LEADS", "USER", "USER", "USER", "USER" };
    return b >= 0 && b < kBanks ? n[b] : "";
}

class PresetStore
{
public:
    PresetStore()
    {
        root = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Studio 87").getChildFile ("Pawphet-800").getChildFile ("presets");
        for (int b = 0; b < factoryBankCount && b < kFactoryBanks; ++b)
            for (int i = 0; i < factoryBanks[b].n; ++i)
            {
                const auto& f = factoryBanks[b].p[i];
                PresetEntry e; e.num = i + 1; e.name = f.name; e.cat = f.cat; e.genre = f.genre;
                for (int k = 0; k < f.n; ++k) e.p.push_back ({ f.kv[k].id, f.kv[k].v });
                banks[b].push_back (e);
            }
        migrateOldUserBanks();
        for (int b = kFactoryBanks; b < kBanks; ++b) load (b);
        loadHistory(); loadFavs();
    }

    std::vector<PresetEntry> list (int bank) const { if (bank < 0 || bank >= kBanks) return {}; auto v = banks[bank]; std::sort (v.begin(), v.end(), [] (auto& a, auto& b) { return a.num < b.num; }); return v; }
    const PresetEntry* find (int bank, int num) const { if (bank < 0 || bank >= kBanks) return nullptr; for (auto& e : banks[bank]) if (e.num == num) return &e; return nullptr; }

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
        if (! isUserBank (bank)) return;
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
        root.createDirectory(); root.getChildFile ("history2.json").replaceWithText (juce::JSON::toString (juce::var (a)));
    }

    // favorites: "bank:num" like the mockup
    std::vector<std::pair<int, int>> favs;
    bool isFav (int b, int n) const { for (auto& f : favs) if (f.first == b && f.second == n) return true; return false; }
    void toggleFav (int b, int n)
    {
        auto it = std::find (favs.begin(), favs.end(), std::make_pair (b, n));
        if (it == favs.end()) favs.push_back ({ b, n }); else favs.erase (it);
        juce::Array<juce::var> a; for (auto& f : favs) a.add (juce::String (f.first) + ":" + juce::String (f.second));
        root.createDirectory(); root.getChildFile ("favorites.json").replaceWithText (juce::JSON::toString (juce::var (a)));
    }

private:
    juce::File root; std::vector<PresetEntry> banks[kBanks];
    juce::File fileFor (int b) const { return root.getChildFile ("user_" + juce::String::charToString (bankLetters[b]) + ".json"); }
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
    std::vector<PresetEntry> readFile (const juce::File& f) const
    {
        std::vector<PresetEntry> out; if (! f.existsAsFile()) return out;
        auto v = juce::JSON::parse (f); if (! v.isArray()) return out;
        for (auto& x : *v.getArray())
        {
            if (! x.isObject()) continue;
            PresetEntry e; e.num = (int) x["num"]; e.name = x["name"].toString().substring (0, 24); e.cat = x["cat"].toString(); e.genre = x["genre"].toString();
            if (e.num < 1 || e.num > kSlots) continue;
            if (auto* o = x["p"].getDynamicObject())
                for (auto& pr : o->getProperties())
                {
                    int idx = paramIndex (pr.name.toString().toRawUTF8());   // unknown keys are ignored
                    if (idx >= 0 && (pr.value.isDouble() || pr.value.isInt() || pr.value.isInt64())) e.p.push_back ({ pr.name.toString(), (double) pr.value });
                }
            out.push_back (e);
        }
        return out;
    }
    void load (int b) { for (auto& e : readFile (fileFor (b))) banks[b].push_back (e); }
    // v0.1.x kept user sounds in bank_B.json to bank_G.json; the first four move to K to N once (the old files stay untouched)
    void migrateOldUserBanks()
    {
        const juce::String oldL = "BCDE";
        for (int i = 0; i < 4; ++i)
        {
            const auto nf = fileFor (kFactoryBanks + i), of = root.getChildFile ("bank_" + juce::String::charToString (oldL[i]) + ".json");
            if (nf.existsAsFile() || ! of.existsAsFile()) continue;
            auto v = readFile (of); if (v.empty()) continue;
            banks[kFactoryBanks + i] = v; write (kFactoryBanks + i); banks[kFactoryBanks + i].clear();
        }
    }
    void loadHistory()
    {
        auto v = juce::JSON::parse (root.getChildFile ("history2.json")); if (! v.isArray()) return;
        for (auto& x : *v.getArray()) if (x.isObject()) history.push_back ({ juce::jlimit (0, kBanks - 1, (int) x["b"]), (int) x["n"], x["name"].toString() });
    }
    void loadFavs()
    {
        auto v = juce::JSON::parse (root.getChildFile ("favorites.json")); if (! v.isArray()) return;
        for (auto& x : *v.getArray()) { const auto s = x.toString(); const int c = s.indexOfChar (':'); if (c > 0) favs.push_back ({ juce::jlimit (0, kBanks - 1, s.substring (0, c).getIntValue()), s.substring (c + 1).getIntValue() }); }
    }
};
}
