// Presets: banks A to J are factory (generated from the mockup), K to N are the user's, stored as JSON files in
// <app data>/Studio 87/Pawphet-800/presets. Favorites and history live there too. Nothing is ever sent anywhere.
// Program numbers count across banks: 001 to 128 is bank A, 129 to 256 is bank B, and so on up to 1280 (end of J).
#pragma once
#include <juce_core/juce_core.h>
#include <map>
#include <cmath>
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
    void removeSound (int bank, int num)
    {
        if (! isUserBank (bank)) return;
        auto& v = banks[bank]; v.erase (std::remove_if (v.begin(), v.end(), [&] (auto& x) { return x.num == num; }), v.end()); write (bank);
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

    // ---- export / import, same JSON format as the mockup (pawphet-800-sound, pawphet-800-bank) ----
    static juce::var entryVar (const PresetEntry& e, bool full)
    {
        auto* o = new juce::DynamicObject(); o->setProperty ("num", e.num); o->setProperty ("name", e.name); o->setProperty ("cat", e.cat); o->setProperty ("genre", e.genre);
        auto* pp = new juce::DynamicObject(); for (auto& kv : full ? expand (e) : e.p) pp->setProperty (kv.first, kv.second); o->setProperty ("p", juce::var (pp));
        return juce::var (o);
    }
    static juce::String soundJson (const PresetEntry& e)
    {
        auto v = entryVar (e, true); auto* o = v.getDynamicObject(); o->setProperty ("format", "pawphet-800-sound"); o->setProperty ("version", 1); o->removeProperty ("num");
        return juce::JSON::toString (v);
    }
    juce::String bankJson (int b) const
    {
        auto* o = new juce::DynamicObject(); o->setProperty ("format", "pawphet-800-bank"); o->setProperty ("version", 1);
        o->setProperty ("bank", juce::String::charToString (bankLetters[b])); o->setProperty ("name", bankName (b));
        juce::Array<juce::var> arr; for (auto& e : list (b)) arr.add (entryVar (e, true)); o->setProperty ("presets", arr);
        return juce::JSON::toString (juce::var (o));
    }
    static bool parseEntry (const juce::var& x, PresetEntry& e)
    {
        if (! x.isObject()) return false;
        e.name = x["name"].toString().substring (0, 22); if (e.name.isEmpty()) e.name = "Imported";
        e.cat = x["cat"].toString().toUpperCase().substring (0, 12); if (e.cat.isEmpty()) e.cat = "USER"; e.genre = x["genre"].toString().substring (0, 20);
        e.p.clear();
        if (auto* o = x["p"].getDynamicObject())
            for (auto& pr : o->getProperties())
                if ((paramIndex (pr.name.toString().toRawUTF8()) >= 0 || pr.name.toString() == "trim") && (pr.value.isDouble() || pr.value.isInt() || pr.value.isInt64()) && std::isfinite ((double) pr.value))
                    e.p.push_back ({ pr.name.toString(), (double) pr.value });
        return ! e.p.empty();
    }
    // returns a message for the user; firstNum is the slot to load afterwards (0 = nothing)
    juce::String importText (const juce::String& text, int b, int& firstNum, bool replace)
    {
        firstNum = 0; if (! isUserBank (b)) return "Pick a user bank K to N";
        auto v = juce::JSON::parse (text.trim().replace ("PAWPHET-800 SOUND", "").trim());
        if (! v.isObject()) return "Not a Pawphet sound or bank";
        if (v["format"].toString() == "pawphet-800-bank" || v["presets"].isArray())
        {
            int n = 0, i = 0;
            if (auto* arr = v["presets"].getArray())
                for (auto& x : *arr)
                {
                    PresetEntry e; ++i; if (! parseEntry (x, e)) continue; e.num = juce::jlimit (1, kSlots, x["num"].isVoid() ? i : (int) x["num"]);
                    if (! replace && find (b, e.num)) continue;
                    auto& bk = banks[b]; bk.erase (std::remove_if (bk.begin(), bk.end(), [&] (auto& y) { return y.num == e.num; }), bk.end()); bk.push_back (e); ++n;
                    if (! firstNum || e.num < firstNum) firstNum = e.num; if (n >= kSlots) break;
                }
            if (n == 0) return "No sounds were imported";
            write (b); return juce::String (n) + " sounds imported into bank " + juce::String::charToString (bankLetters[b]);
        }
        PresetEntry e; if (! parseEntry (v, e)) return "Not a Pawphet sound or bank";
        int num = 1; while (num <= kSlots && find (b, num)) ++num;
        if (num > kSlots) return "Bank " + juce::String::charToString (bankLetters[b]) + " is full";
        e.num = num; banks[b].push_back (e); write (b); firstNum = num;
        return "Imported into " + juce::String::charToString (bankLetters[b]) + juce::String (num).paddedLeft ('0', 3);
    }
    int clashes (const juce::String& text, int b) const
    {
        auto v = juce::JSON::parse (text.trim()); int c = 0, i = 0;
        if (auto* arr = v["presets"].getArray()) for (auto& x : *arr) { ++i; if (find (b, juce::jlimit (1, kSlots, x["num"].isVoid() ? i : (int) x["num"]))) ++c; }
        return c;
    }

    juce::File dir() const { return root; }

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
