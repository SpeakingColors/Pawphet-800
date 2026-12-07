// Offline check of the real processor (parameters -> engine -> audio, presets, state). Run: Pawphet800Check
#include "PluginEditor.h"
#include "../src/PluginProcessor.h"
#include <cstdio>
using namespace pawphet;
static int fails = 0;
#define CHECK(c, msg) do { if (c) std::printf ("PASS  %s\n", msg); else { std::printf ("FAIL  %s\n", msg); ++fails; } } while (0)

static float peak (PawphetProcessor& p, int blocks, int note, bool on)
{
    float pk = 0; juce::AudioBuffer<float> b (2, 256);
    for (int i = 0; i < blocks; ++i)
    {
        juce::MidiBuffer m; if (i == 0 && on) m.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
        p.processBlock (b, m); pk = std::max (pk, b.getMagnitude (0, 256));
        for (int c = 0; c < 2; ++c) for (int s = 0; s < 256; ++s) if (! std::isfinite (b.getSample (c, s))) { std::printf ("NaN!\n"); ++fails; }
    }
    return pk;
}
int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    PawphetProcessor p; p.setPlayConfigDetails (0, 2, 44100, 256); p.prepareToPlay (44100, 256);
    CHECK (p.store.list (0).size() >= 50, "factory bank A has the factory sounds");
    CHECK (p.loadPreset (0, 1), "load bank A 001");
    const float pk1 = peak (p, 60, 60, true);
    CHECK (pk1 > 0.02f && pk1 < 1.0f, "note on makes sound, not clipping");
    peak (p, 400, 60, false);
    juce::MidiBuffer off; off.addEvent (juce::MidiMessage::noteOff (1, 60), 0); juce::AudioBuffer<float> b (2, 256); p.processBlock (b, off);
    peak (p, 2400, 60, false); const float tail = peak (p, 100, 60, false); CHECK (tail < 0.01f, "sound dies after release");
    int bad = 0, hot = 0, total = 0;
    for (int bk = 0; bk < kFactoryBanks; ++bk)
        for (auto& e : p.store.list (bk))
        {
            p.loadPreset (bk, e.num); const float x = peak (p, 60, 57, true); peak (p, 10, 57, false); juce::MidiBuffer o2; o2.addEvent (juce::MidiMessage::allNotesOff (1), 0); p.processBlock (b, o2); peak (p, 30, 0, false); ++total;
            if (! (x > 0.0005f)) { ++bad; std::printf ("  silent preset %c%03d %s\n", bankLetters[bk], e.num, p.cur.name.toRawUTF8()); }
            if (x > 0.99f) { ++hot; std::printf ("  hot preset %c%03d %s %.3f\n", bankLetters[bk], e.num, p.cur.name.toRawUTF8(), x); }
        }
    std::printf ("  %d factory presets played\n", total);
    CHECK (total >= 1100 && bad == 0, "every factory preset in banks A to J makes sound");
    CHECK (hot == 0, "no factory preset goes over full scale (limiter at -0.3 dBFS)");
    CHECK (globalNum (1, 85) == 213 && globalNum (9, 128) == 1280, "program numbers count across banks (213 = B085)");
    // parameter reaches the engine: cutoff down must lower the level
    p.loadPreset (0, 1); p.setParamEngineValue ("cutoff", 0.9); p.setParamEngineValue ("aSaw", 1); const float hi = peak (p, 80, 64, true); peak (p, 10, 64, false); p.processBlock (b, off);
    juce::MidiBuffer o3; o3.addEvent (juce::MidiMessage::allNotesOff (1), 0); p.processBlock (b, o3); peak (p, 2000, 0, false);
    p.setParamEngineValue ("cutoff", 0.05); const float lo = peak (p, 80, 64, true);
    CHECK (lo < hi, "cutoff parameter changes the sound");
    // state round trip
    p.setParamEngineValue ("res", 0.77); p.setParamEngineValue ("vmode", 4); juce::MemoryBlock mb; p.getStateInformation (mb);
    PawphetProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
    CHECK (std::abs (q.getParamEngineValue ("res") - 0.77) < 0.01 && (int) q.getParamEngineValue ("vmode") == 4, "state saves and loads");
    // user preset save and reload
    p.saveUserPreset (13, 128, "Check Sound", "USER"); CHECK (p.store.find (13, 128) != nullptr, "user preset saved to bank N");
    p.setParamEngineValue ("res", 0.1); CHECK (p.loadPreset (13, 128) && std::abs (p.getParamEngineValue ("res") - 0.77) < 0.01, "user preset reloads its values");
    // new FX parameters reach the engine
    p.loadPreset (0, 1); const float dry = peak (p, 80, 60, true); peak (p, 10, 60, false); { juce::MidiBuffer o4; o4.addEvent (juce::MidiMessage::allNotesOff (1), 0); p.processBlock (b, o4); } peak (p, 2000, 0, false);
    p.setParamEngineValue ("e1on", 1); p.setParamEngineValue ("e1ty", 4); p.setParamEngineValue ("e1f", 200); const float eqd = peak (p, 80, 60, true);
    CHECK (eqd < dry, "EQ band (LPF at 200 Hz) changes the sound");
    p.setParamEngineValue ("e1on", 0);
    // favorites
    { const bool was = p.store.isFav (0, 3); p.store.toggleFav (0, 3); CHECK (p.store.isFav (0, 3) != was, "favorite toggles"); p.store.toggleFav (0, 3); }
    // export and import (sound and bank files)
    {
        auto bankTxt = p.store.bankJson (2); int first = 0;
        const auto msg = p.store.importText (bankTxt, 12, first, true);
        std::printf ("      %s\n", msg.toRawUTF8());
        const auto* a = p.store.find (2, 128); const auto* b = p.store.find (12, 128);
        bool same = a && b && a->name == b->name; if (same) { auto ea = PresetStore::expand (*a), eb = PresetStore::expand (*b); same = ea == eb; }
        CHECK (same && p.store.list (12).size() == p.store.list (2).size(), "bank export and import round trip");
        CHECK (p.store.clashes (bankTxt, 12) == 128, "import sees clashing slots");
        auto e = p.snapshot (1, "Round Trip", "LEAD"); const auto snd = PresetStore::soundJson (e);
        const auto msg2 = p.store.importText ("PAWPHET-800 SOUND " + snd, 13, first, true);
        std::printf ("      %s\n", msg2.toRawUTF8());
        const auto* c = p.store.find (13, first); bool same2 = c && c->name == "Round Trip"; if (same2) { auto x = PresetStore::expand (*c), y = PresetStore::expand (e); same2 = x.size() == y.size(); for (size_t i = 0; same2 && i < x.size(); ++i) same2 = x[i].first == y[i].first && std::abs (x[i].second - y[i].second) < 1e-5 * (1 + std::abs (y[i].second)); }
        CHECK (same2, "sound export and import round trip");
        CHECK (p.store.importText ("not json", 13, first, true).startsWith ("Not a"), "bad text is refused");
        CHECK (p.store.importText (snd, 1, first, true).startsWith ("Pick"), "factory banks cannot be overwritten");
        for (int bk : { 12, 13 }) { for (auto& x : p.store.list (bk)) if (! (bk == 13 && x.num == 128)) p.store.removeSound (bk, x.num); }
    }
    // poly and quality choices
    p.setParamEngineValue ("poly", 256); CHECK ((int) p.getParamEngineValue ("poly") == 256, "polyphony 256 maps through the choice");
    p.setParamEngineValue ("os", 2); CHECK ((int) p.getParamEngineValue ("os") == 2, "ECO 2x maps through the choice");
    // editor snapshots of the three pages (compare with the mockup): PAWPHET_SNAP=/dir
    if (auto* dir = std::getenv ("PAWPHET_SNAP"))
    {
        p.loadPreset (0, 1); p.setParamEngineValue ("os", 4);
        std::unique_ptr<PawphetEditor> ed (dynamic_cast<PawphetEditor*> (p.createEditor()));
        ed->setSize (1600, 720);
        for (int pg = 0; pg < 3; ++pg)
        {
            ed->showPage (pg); auto img = ed->snapshot(); juce::File f (juce::String (dir) + "/editor_" + juce::String (pg) + ".png"); f.deleteFile();
            juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
        }
        { p.loadPreset (2, 128); for (int i = 0; i < 4; ++i) ed->showPage (1); auto img = ed->snapshot(); juce::File f (juce::String (dir) + "/editor_fx_custom.png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os); p.loadPreset (0, 1); }
        ed->showPage (0); ed->showBrowser(); auto img = ed->snapshot(); juce::File f (juce::String (dir) + "/editor_browser.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    std::printf (fails ? "FAILED %d\n" : "ALL PASSED\n", fails); return fails ? 1 : 0;
}
