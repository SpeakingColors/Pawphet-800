#include "PluginEditor.h"
#include "BinaryData.h"
#include "ui/FxPresets.h"
#include "ui/Pages.h"

namespace pawphet
{
using namespace ui;

struct PawphetEditor::Content : juce::Component, private juce::Timer
{
    PawphetProcessor& proc; PawphetEditor& ed; juce::Image skin, skinFx, skinMod; int page = 0; std::vector<juce::Component*> fxComps;
    std::unique_ptr<FxPage> fxPage; std::unique_ptr<ModPage> modPage; std::vector<std::pair<Knob*, const layout::Knob*>> knobDefs;
    juce::OwnedArray<Knob> knobsC; juce::OwnedArray<LedButton> leds; juce::OwnedArray<Cell> cells;
    std::unique_ptr<ScopeScreen> scope; std::unique_ptr<FilterScreen> filt; std::unique_ptr<EnvScreen> env; std::unique_ptr<MeterPanel> meter;
    std::unique_ptr<Overlay> dialog; catui::RenderGate gate { *this };
    juce::String entry; juce::String toastText; double toastUntil = 0;
    juce::String tipText; juce::Rectangle<int> tipFor; juce::Component* tipComp = nullptr; bool tipShown = false;
    std::unique_ptr<juce::MidiKeyboardComponent> kb; bool standalone = false;
    juce::Component* ledDisplay = nullptr;
    static constexpr int px = layout::panelX;

    Content (PawphetProcessor& p, PawphetEditor& e, bool sa) : proc (p), ed (e), standalone (sa)
    {
        skin = juce::ImageCache::getFromMemory (BinaryData::skin_png, BinaryData::skin_pngSize);
        skinFx = juce::ImageCache::getFromMemory (BinaryData::skin_fx_png, BinaryData::skin_fx_pngSize);
        skinMod = juce::ImageCache::getFromMemory (BinaryData::skin_mod_png, BinaryData::skin_mod_pngSize);
        auto lfoMode = [this] { return (int) proc.getParamEngineValue ("lfoMode"); };
        auto lfo2Mode = [this] { return (int) proc.getParamEngineValue ("lfo2Mode"); };
        for (const auto& d : layout::knobs)
        {
            auto* k = new Knob (*proc.apvts.getParameter (d.id), d, ! std::strcmp (d.id, "lfo2Rate") ? std::function<int()> (lfo2Mode) : std::function<int()> (lfoMode));
            k->setTopLeftPosition (k->getX() + px, k->getY()); knobsC.add (k); addAndMakeVisible (k); knobDefs.push_back ({ k, &d }); if (d.page != 0) fxComps.push_back (k);
        }
        for (const auto& d : layout::btns)
        {
            const juce::String id (d.id); std::function<bool()> get; std::function<void()> tog;
            if (id == "record") { get = [this] { return proc.recordSteps.load(); }; tog = [this] { proc.recordSteps = ! proc.recordSteps.load(); toast (proc.recordSteps ? "Recording: play notes, one per step" : juce::String (proc.stepsRecorded.load()) + " steps recorded"); }; }
            else { auto* prm = proc.apvts.getParameter (id); get = [prm] { return prm->getValue() > .5f; }; tog = [prm] { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getValue() > .5f ? 0.f : 1.f); prm->endChangeGesture(); }; }
            auto* b = new LedButton (d, get, tog); b->setTopLeftPosition (b->getX() + px, b->getY()); leds.add (b); addAndMakeVisible (b);
        }
        buildVoiceControls(); buildLfo(); buildArp(); buildProgram(); buildHeader();
        const size_t fxStart = cells.size();
        scope = std::make_unique<ScopeScreen> (proc); scope->setBounds (px + 396, 100, 624, 270); addAndMakeVisible (*scope); buildPoly();
        filt = std::make_unique<FilterScreen> (proc); filt->setBounds (px + 1032, 100, 334, 126); addAndMakeVisible (*filt);
        env = std::make_unique<EnvScreen> (proc); env->setBounds (px + 1032, 386, 334, 84); addAndMakeVisible (*env);
        meter = std::make_unique<MeterPanel> (proc); meter->setBounds (px + 1380, 116, 64, 484); addAndMakeVisible (*meter);
        if (standalone)
        {
            kb = std::make_unique<juce::MidiKeyboardComponent> (proc.keyState, juce::MidiKeyboardComponent::horizontalKeyboard);
            kb->setAvailableRange (24, 108); kb->setKeyWidth (1460.f / 49.f); kb->setBounds (px, 724, 1460, 70); addAndMakeVisible (*kb);
        }
        buildPages (fxStart);
        addMouseListener (this, true);
        gate.onFrame = [this] { frame(); }; gate.start (30);
    }
    ~Content() override { gate.stop(); stopTimer(); }

    // ---------- helpers ----------
    Cell* cell (juce::Rectangle<int> r, std::function<juce::String()> t, std::function<bool()> on, std::function<void()> click, const juce::String& tip = {}, float fh = 8.f, bool plate = true)
    {
        auto* c = new Cell(); c->setBounds (r.translated (px, 0)); c->text = std::move (t); c->isOn = std::move (on); c->onClick = std::move (click); c->fontH = fh; c->plate = plate;
        if (tip.isNotEmpty()) setTip (*c, tip);
        cells.add (c); addAndMakeVisible (c); return c;
    }
    double get (const char* id) const { return proc.getParamEngineValue (id); }
    void set (const char* id, double v) { if (auto* p = proc.apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 ((float) ProcSet (id, v))); p->endChangeGesture(); } }
    static double ProcSet (const char* id, double engine) { return fromEngine (id, engine); }
    void toast (const juce::String& t) { toastText = t; toastUntil = juce::Time::getMillisecondCounterHiRes() + 2200; repaint (px + 396, 8, 700, 20); }

    // ---------- builders ----------
    void buildVoiceControls()
    {
        static const char* vm[] = { "POLY", "MONO", "LEGATO", "UNISON", "STACK", "CHORD" };
        for (int i = 0; i < 6; ++i)
            cell ({ 30 + (i % 3) * 50, 306 + (i / 3) * 19, 46, 16 }, [i] { return juce::String (vm[i]); }, [this, i] { return (int) get ("vmode") == i; }, [this, i] { setVM (i); }, layout::voiceModeTips[i], 8.f);
        const int xs[] = { 2, 4, 8, 16, 32 };
        for (int i = 0; i < 5; ++i)
        {
            const int n = xs[i];
            auto* c = cell ({ 30 + i * 30, 343, 27, 16 }, [n] { return juce::String (n) + "x"; }, [this, n] { const int v = (int) get ("vmode"); return (v == 3 || v == 4) && (int) std::round (get ("uniVoices")) == n; },
                [this, n] { if ((int) get ("vmode") != 4) setVM (4); set ("uniVoices", n); set ("layers", n <= 2 ? 2 : n <= 4 ? 3 : 4); toast (stackMsg()); },
                "Stack " + juce::String (n) + "x. " + juce::String (n) + " voices on every note. Quick setting for the Voices knob, which also works for Unison.", 8.f);
            c->offCol = col::ice; (void) c;
        }
    }
    juce::String stackMsg() const
    {
        const int v = (int) get ("vmode"); const int u = std::max (1, (int) std::round (get ("uniVoices"))); const int poly = (int) get ("poly");
        return v == 4 ? "STACK " + juce::String (u) + "x: " + juce::String (u) + " voices per note, " + juce::String (std::max (1, poly / u)) + "-note polyphony (" + juce::String (poly) + " voices)" : "UNISON " + juce::String (u) + "x";
    }
    void setVM (int i)
    {
        if (i == 5) { proc.chordRequest = true; toast ("Chord memory: hold a chord, it is captured when you click CHORD"); }
        set ("vmode", i);
        if (i == 3 && get ("uniVoices") < 2) set ("uniVoices", 6);
        if (i == 4 && get ("uniVoices") < 2) set ("uniVoices", 4);
        if ((i == 3 || i == 4) && get ("layers") < 2) set ("layers", 3);
        if (i == 3 || i == 4) { if (get ("uniDetune") < 0.4) set ("uniDetune", 0.4); if (get ("uniSpread") < 0.85) set ("uniSpread", 0.85); }
        static const char* vm[] = { "POLY", "MONO", "LEGATO", "UNISON", "STACK", "CHORD" };
        toast (i == 4 ? stackMsg() : juce::String ("Voice mode: ") + vm[i]);
    }
    void buildLfo()
    {
        static const char* shn[] = { "SINE", "TRIANGLE", "SAW", "RAMP", "SQUARE", "RANDOM" };
        for (int i = 0; i < 6; ++i)
        {
            auto* c = new ShapeCell (i, [this] { return (int) get ("lfoShape"); }); c->setBounds (px + 216 + i * 26, 218, 24, 24); c->onClick = [this, i] { set ("lfoShape", i); };
            setTip (*c, juce::String ("LFO shape: ") + shn[i] + "."); cells.add (c); addAndMakeVisible (c);
        }
        cell ({ 216, 246, 130, 10 }, [this] { return juce::String::fromUTF8 ("SHAPE \xC2\xB7 ") + juce::String (shn[juce::jlimit (0, 5, (int) get ("lfoShape"))]); }, [] { return false; }, {}, {}, 8.f, false)->just = juce::Justification::left;
        static const char* lm[] = { "FREE", "SYNC", "RETRIG" };
        cell ({ 214, 322, 60, 10 }, [] { return juce::String ("MODE"); }, [] { return false; }, {}, {}, 8.f, false)->offCol = col::amber;
        for (int i = 0; i < 3; ++i)
        {
            auto* c = cell ({ 214 + i * 46 + (i == 2 ? 6 : 0), 336, i == 2 ? 50 : 40, 16 }, [i] { return juce::String (lm[i]); }, [this, i] { return (int) get ("lfoMode") == i; }, [this, i] { set ("lfoMode", i); }, i == 0 ? "LFO runs free in Hz." : i == 1 ? "LFO follows the tempo; the rate knob picks a division." : "LFO restarts with every note.", 9.f, false);
            c->onCol = col::amber; c->offCol = col::ice.withAlpha (.55f);
        }
    }
    void buildArp()
    {
        static const char* am[] = { "UP", "DOWN", "UP\xC2\xB7" "DOWN", "RANDOM" }; static const char* ar[] = { "1/4", "1/8", "1/16", "1/32" }; static const double ag[] = { .25, .5, .62, .8, 1.0 };
        auto lab = [this] (juce::Rectangle<int> r, const juce::String& t) { cell (r, [t] { return t; }, [] { return false; }, {}, {}, 8.f, false)->offCol = col::lav; };
        auto cyc = [this] (juce::Rectangle<int> r, std::function<juce::String()> t, std::function<void()> f, const juce::String& tip) { auto* c = cell (r, std::move (t), [] { return false; }, std::move (f), tip, 9.5f, false); c->offCol = col::ice; };
        lab ({ 30, 602, 28, 14 }, "ARP");
        cyc ({ 58, 602, 58, 14 }, [this] { return juce::String::fromUTF8 (am[juce::jlimit (0, 3, (int) get ("arpMode"))]); }, [this] { set ("arpMode", ((int) get ("arpMode") + 1) % 4); }, "Arp mode: click to cycle up, down, up and down, random.");
        lab ({ 118, 602, 32, 14 }, "RATE");
        cyc ({ 150, 602, 36, 14 }, [this] { return juce::String (ar[juce::jlimit (0, 3, (int) get ("arpRate"))]); }, [this] { set ("arpRate", ((int) get ("arpRate") + 1) % 4); }, "Arp rate: click to cycle 1/4, 1/8, 1/16, 1/32.");
        lab ({ 190, 602, 28, 14 }, "OCT");
        cyc ({ 218, 602, 18, 14 }, [this] { return juce::String ((int) get ("arpOct")); }, [this] { set ("arpOct", (int) get ("arpOct") % 3 + 1); }, "Arp octaves: click to cycle 1 to 3.");
        lab ({ 240, 602, 34, 14 }, "GATE");
        cyc ({ 274, 602, 40, 14 }, [this] { return pct (get ("arpGate")); }, [this] { int i = 0; for (int k = 0; k < 5; ++k) if (std::abs (ag[k] - get ("arpGate")) < 0.01) i = k; set ("arpGate", ag[(i + 1) % 5]); }, "Arp gate length: click to cycle 25, 50, 62, 80, 100 percent.");
    }
    void buildProgram()
    {
        // LED display: top half next, bottom half previous
        auto* d = new LedDisplay ([this] { return entry.isNotEmpty() ? entry.paddedLeft ('-', 3) : juce::String (globalNum (proc.cur.bank, proc.cur.num)).paddedLeft ('0', 3); });
        d->setBounds (px + 30, 410, 128, 58); setTip (*d, "Program. Tap the top half for the next sound, the bottom half for the previous one. Or type a number on the keypad.");
        d->onTap = [this] (bool top) { step (top ? 1 : -1); }; addAndMakeVisible (d); ledDisplay = d; cells.add (d);
        cell ({ 142, 411, 9, 11 }, [] { return juce::String::fromUTF8 ("\xE2\x96\xB2"); }, [] { return false; }, [this] { step (1); }, {}, 8.f, false); cell ({ 142, 455, 9, 11 }, [] { return juce::String::fromUTF8 ("\xE2\x96\xBC"); }, [] { return false; }, [this] { step (-1); }, {}, 8.f, false);
        static const char* keys[] = { "1","2","3","4","5","6","7","8","9","REC","0","BANK" };
        for (int i = 0; i < 12; ++i)
        {
            const juce::String k (keys[i]);
            auto* c = cell ({ 176 + (i % 3) * 66, 404 + (i / 3) * 19, 60, 17 }, [k] { return k; }, [] { return false; }, [this, k] { keypad (k); },
                "Keypad. Type a program number to load it: every bank holds 128, so 001 to 128 is bank A, 129 to 256 is bank B (213 is B085), up to 1280. In the user banks K to N the number is the slot. BANK steps through A to N. REC saves the current sound to the typed slot of a user bank.", 9.f);
            c->offCol = k.length() > 1 ? col::rose : col::lav;
        }
    }
    void step (int dir)
    {
        // ALL SOUNDS (default): step through every bank in order, A001 ... A128, B001 ...; one bank only when a bank was picked in the browser
        std::vector<std::pair<int, int>> v;
        for (int b = 0; b < kBanks; ++b)
            if (BrowserDialog::lastAll || b == proc.cur.bank)
                for (auto& e : proc.store.list (b)) v.push_back ({ b, e.num });
        if (v.empty()) return;
        std::sort (v.begin(), v.end());
        int i = -1; for (size_t k = 0; k < v.size(); ++k) if (v[k].first == proc.cur.bank && v[k].second == proc.cur.num) i = (int) k;
        if (i < 0) { const auto key = std::make_pair (proc.cur.bank, proc.cur.num); auto it = std::lower_bound (v.begin(), v.end(), key); i = (int) (it - v.begin()) - (dir > 0 ? 1 : 0); }
        i = ((i + dir) % (int) v.size() + (int) v.size()) % (int) v.size();
        proc.loadPreset (v[(size_t) i].first, v[(size_t) i].second); entry.clear(); repaint();
    }
    void keypad (const juce::String& k)
    {
        if (k == "BANK")
        {
            const int b = (proc.cur.bank + 1) % kBanks; auto v = proc.store.list (b); entry.clear();
            if (v.empty()) { proc.cur.bank = b; proc.cur.num = 1; proc.cur.name = "EMPTY"; proc.cur.cat = {}; toast ("Bank " + juce::String::charToString (bankLetters[b]) + " is empty. Save a sound with SAVE."); }
            else proc.loadPreset (b, v.front().num);
            repaint(); return;
        }
        if (k == "REC")
        {
            if (! isUserBank (proc.cur.bank)) { toast ("Banks A to J are factory: press BANK until you reach K to N"); return; }
            const int num = entry.isNotEmpty() ? entry.getIntValue() : proc.cur.num; proc.saveUserPreset (proc.cur.bank, juce::jlimit (1, kSlots, num), proc.cur.name.isEmpty() ? "User " + juce::String (num) : proc.cur.name, proc.cur.cat);
            entry.clear(); toast ("Saved"); repaint(); return;
        }
        const int mx = proc.cur.bank < kFactoryBanks ? 4 : 3;
        entry += k; if (entry.length() > mx) entry = entry.substring (entry.length() - mx);
        stopTimer();
        if (entry.length() == mx || (entry.length() == 3 && entry.getIntValue() * 10 > kFactoryBanks * kSlots)) goEntry();
        else entryPending = juce::Time::getMillisecondCounterHiRes() + 900;
        repaint();
    }
    double entryPending = 0;
    void goEntry()
    {
        entryPending = 0; const int n = entry.getIntValue(); entry.clear();
        const bool gl = proc.cur.bank < kFactoryBanks && n >= 1 && n <= kFactoryBanks * kSlots;
        const int b = gl ? (n - 1) / kSlots : proc.cur.bank, sl = gl ? (n - 1) % kSlots + 1 : n;
        if (sl < 1 || sl > kSlots || ! proc.loadPreset (b, sl)) toast ("Program " + juce::String (n).paddedLeft ('0', 3) + " (" + juce::String::charToString (bankLetters[b]) + juce::String (sl).paddedLeft ('0', 3) + ") is empty");
        else toast ("Loaded " + juce::String (n).paddedLeft ('0', 3) + "  " + proc.cur.name);
        repaint();
    }
    void buildPoly()
    {
        auto* lab = cell ({ 716 - 0, 143, 36, 10 }, [] { return juce::String ("POLY"); }, [] { return false; }, {}, {}, 8.f, false); lab->offCol = col::teal; lab->just = juce::Justification::left;
        static const int pv[] = { 8, 16, 32, 64, 128, 256 };
        for (int i = 0; i < 6; ++i)
        {
            const int v = pv[i]; auto* c = cell ({ 760 + i * 29 + (i >= 4 ? (i - 3) * 3 : 0), 140, i >= 4 ? 32 : 26, 15 }, [v] { return juce::String (v); }, [this, v] { return (int) get ("poly") == v; }, [this, v] { set ("poly", v); toast ("Polyphony: " + juce::String (v) + " voices"); },
                "Polyphony. How many voices can sound at once, 8 to 256. A Stack uses several voices per note, so big stacks and long pads need more.", 9.f);
            c->onCol = col::teal; c->offCol = juce::Colour (0xff5d6b68);
        }
    }
    void buildHeader()
    {
        // preset bar
        cell ({ 556, 20, 24, 38 }, [] { return juce::String::fromUTF8 ("\xE2\x97\x80"); }, [] { return false; }, [this] { step (-1); }, "Previous sound", 12.f, false);
        auto* bar = new PresetBar (proc); bar->setBounds (px + 582, 20, 372, 38); bar->onClick = [this] { openBrowser(); }; setTip (*bar, "Click to browse and search all sounds: favorites, banks, recent, categories. Click the star to add this sound to the favorites."); addAndMakeVisible (bar); cells.add (bar);
        cell ({ 956, 20, 24, 38 }, [] { return juce::String::fromUTF8 ("\xE2\x96\xB6"); }, [] { return false; }, [this] { step (1); }, "Next sound", 12.f, false);
        cell ({ 990, 24, 62, 30 }, [] { return juce::String ("ECO 2x"); }, [this] { return (int) get ("os") == 2; }, [this] { set ("os", 2); toast ("ECO 2x: lighter on the CPU"); }, "ECO 2x oversampling. Lighter on the CPU.", 10.f)->onCol = col::teal;
        cell ({ 1056, 24, 62, 30 }, [] { return juce::String ("HQ 4x"); }, [this] { return (int) get ("os") == 4; }, [this] { set ("os", 4); toast ("HQ 4x: cleanest sound"); }, "HQ 4x oversampling. Cleanest top end, a bit more CPU.", 10.f)->onCol = col::teal;
        cell ({ 1132, 24, 34, 30 }, [] { return juce::String::fromUTF8 ("\xE2\x9A\x99"); }, [] { return false; }, [this] { openDialog (new SettingsDialog (proc, [this] { repaint(); })); }, "Settings, about and support.", 14.f);
        cell ({ 1174, 24, 62, 30 }, [] { return juce::String ("SAVE"); }, [] { return false; }, [this] { openDialog (new SaveDialog (proc, [this] { repaint(); })); }, "Save this sound into a user bank (K to N).", 10.f)->offCol = col::pink;
    }
    void setPage (int p)
    {
        page = p; if (fxPage) fxPage->hideWindow();
        const bool lex = proc.getParamEngineValue ("lexMix") > 0.02;
        for (auto* c : getChildren())
        {
            if (c == fxPage.get()) { c->setVisible (p == 1); continue; }
            if (c == modPage.get()) { c->setVisible (p == 2); continue; }
            bool isKnob = false;
            for (auto& kd : knobDefs) if (kd.first == c)
            {
                isKnob = true; const auto r = c->getBounds().translated (-px, 0); const bool outside = r.getCentreX() > 1366;   // OUT section knobs show on every page
                c->setVisible ((kd.second->page == p || (kd.second->page == 0 && outside)) && (std::strcmp (kd.second->grp, "lex") || lex)); break;
            }
            if (isKnob || c->getProperties().contains ("always")) continue;
            const auto r = c->getBounds().translated (-px, 0);
            if (r.getCentreX() > 14 && r.getCentreX() < 1366 && r.getCentreY() > 100 && r.getCentreY() < 690) c->setVisible (p == 0);
        }
        lexShown = lex; repaint();
    }
    bool lexShown = false;
    void buildPages (size_t)
    {
        auto* tS = cell ({ 804, 70, 70, 20 }, [] { return juce::String ("SOUND"); }, [this] { return page == 0; }, [this] { setPage (0); }, "Sound page: oscillators, filter, envelopes, voices.", 8.f);
        auto* tM = cell ({ 880, 70, 70, 20 }, [] { return juce::String ("MOD"); }, [this] { return page == 2; }, [this] { setPage (2); }, "Mod page: LFO 2, mod envelope, pitch and mod wheels, aftertouch and the 8-slot mod matrix.", 8.f);
        auto* tF = cell ({ 956, 70, 70, 20 }, [] { return juce::String ("FX"); }, [this] { return page == 1; }, [this] { setPage (1); }, "FX page: drive, EQ, opto, chorus, delay, reverb, OTT, multiband compressor and the limiter.", 8.f);
        tS->onCol = col::orange; tM->onCol = col::lav; tF->onCol = col::pink;
        auto mkCtx = [this]
        {
            return PageCtx { proc, [this] (const char* id) { return proc.getParamEngineValue (id); }, [this] (const char* id, double v) { set (id, v); },
                             [this] (const juce::String& t) { toast (t); }, [] (juce::Component& c, const juce::String& t) { setTip (c, t); } };
        };
        fxPage = std::make_unique<FxPage> (mkCtx()); fxPage->setBounds (px, 0, 1460, 720); addChildComponent (*fxPage);
        modPage = std::make_unique<ModPage> (mkCtx()); modPage->setBounds (px, 0, 1460, 720); addChildComponent (*modPage);
        setPage (0);
    }
    void openBrowser() { openDialog (new BrowserDialog (proc, [this] { repaint(); })); }
    void openDialog (Overlay* d)
    {
        dialog.reset (d); d->setBounds (0, 0, getWidth(), 720);
        juce::Component::SafePointer<Content> safe (this);
        d->onClose = [safe] { juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->dialog.reset(); safe->repaint(); } }); };
        addAndMakeVisible (d); d->grabKeyboardFocus();
    }

    // ---------- frame ----------
    void frame()
    {
        for (auto* c : cells) c->poll();
        for (auto* l : leds) l->poll();
        scope->repaint(); filt->repaint(); env->repaint(); meter->tick (1.0 / 30.0);
        if (toastUntil > 0 && juce::Time::getMillisecondCounterHiRes() > toastUntil) { toastUntil = 0; repaint (px + 396, 8, 700, 20); }
        for (auto* k : knobsC) k->repaint();
        if (page == 1) { fxPage->poll(); if ((proc.getParamEngineValue ("lexMix") > 0.02) != lexShown) setPage (1); }
        if (page == 2) modPage->poll();
        if (entryPending > 0 && juce::Time::getMillisecondCounterHiRes() > entryPending) goEntry();
    }
    bool keyPressed (const juce::KeyPress& k) override { return page == 1 && fxPage->keyPressed (k); }

    // ---------- tooltips ----------
    void mouseMove (const juce::MouseEvent& e) override
    {
        auto* c = e.eventComponent; while (c && c != this && ! c->getProperties().contains ("tip")) c = c->getParentComponent();
        if (c == this || c == nullptr || ! proc.showTips || dialog) { hideTip(); tipComp = nullptr; return; }
        if (c != tipComp) { hideTip(); tipComp = c; startTimer (1000); }
    }
    void mouseDown (const juce::MouseEvent&) override { hideTip(); stopTimer(); }
    void mouseExit (const juce::MouseEvent&) override { hideTip(); stopTimer(); tipComp = nullptr; }
    void timerCallback() override
    {
        stopTimer(); if (! tipComp) return;
        tipText = tipComp->getProperties()["tip"].toString(); tipShown = true;
        auto r = getLocalArea (tipComp, tipComp->getLocalBounds()); const int w = 270, h = 20 + 14 * (tipText.length() / 38 + 2);
        int x = r.getRight() + 8, y = r.getY(); if (x + w > getWidth()) x = r.getX() - w - 8; tipFor = { juce::jmax (4, x), juce::jlimit (4, 716 - h, y), w, h }; repaint();
    }
    void hideTip() { if (tipShown) { tipShown = false; repaint (tipFor.expanded (4)); } }

    void mouseDoubleClick (const juce::MouseEvent& e) override { if (e.eventComponent == this && (e.x < px || e.x > px + 1460)) ed.setSize (1200, standalone ? 600 : 540); }

    // ---------- painting ----------
    void paint (juce::Graphics& g) override
    {
        { const auto& im = page == 1 ? skinFx : page == 2 ? skinMod : skin; g.drawImage (im, 0, 0, 1600, 720, 0, 0, im.getWidth(), im.getHeight()); }
        if (standalone) { g.setColour (juce::Colour (0xff0b0a0e)); g.fillRect (px, 720, 1460, 80); }
        if (toastUntil > 0) { g.setColour (col::ice); g.setFont (bold (10.f)); g.drawText (toastText, px + 396, 8, 700, 14, juce::Justification::left, false); }
    }
    void paintOverChildren (juce::Graphics& g) override
    {
        if (tipShown && ! dialog)
        {
            g.setColour (juce::Colour (0xf015131a)); g.fillRoundedRectangle (tipFor.toFloat(), 6); g.setColour (col::pink.withAlpha (.7f)); g.drawRoundedRectangle (tipFor.toFloat().reduced (.5f), 6, 1.f);
            g.setColour (col::ice); g.setFont (juce::FontOptions (11.5f)); g.drawFittedText (tipText, tipFor.reduced (9, 6), juce::Justification::topLeft, 12);
        }
    }

    // ---------- small custom cells ----------
    struct ShapeCell : Cell
    {
        int idx; std::function<int()> cur;
        ShapeCell (int i, std::function<int()> c) : idx (i), cur (std::move (c)) { isOn = [this] { return cur() == idx; }; text = [] { return juce::String(); }; }
        void paint (juce::Graphics& g) override
        {
            const bool on = cur() == idx; auto r = getLocalBounds().toFloat();
            g.setColour (on ? juce::Colour (0xff2a1a08) : juce::Colour (0xff0b0a0e)); g.fillRoundedRectangle (r, 4);
            g.setColour (on ? col::orange : juce::Colours::white.withAlpha (.12f)); g.drawRoundedRectangle (r.reduced (.5f), 4, 1.f);
            juce::Path p; const float x0 = 4, x1 = 20, my = 12, a = 6;
            for (int i = 0; i <= 32; ++i)
            {
                const float u = i / 32.f, x = x0 + (x1 - x0) * u; float y = 0;
                switch (idx) { case 0: y = std::sin (u * 6.2832f); break; case 1: y = u < .5f ? u * 4 - 1 : 3 - u * 4; break; case 2: y = 1 - 2 * u; break; case 3: y = 2 * u - 1; break; case 4: y = u < .5f ? 1.f : -1.f; break;
                          default: y = std::sin (u * 25.f) * std::cos (u * 7.f); break; }
                if (i == 0) p.startNewSubPath (x, my - y * a); else p.lineTo (x, my - y * a);
            }
            g.setColour (on ? col::orange : col::ice.withAlpha (.5f)); g.strokePath (p, juce::PathStrokeType (1.4f));
        }
    };
    struct LedDisplay : Cell
    {
        std::function<juce::String()> txt; std::function<void (bool)> onTap;
        explicit LedDisplay (std::function<juce::String()> t) : txt (std::move (t)) { text = txt; isOn = [] { return false; }; }
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat(); g.setColour (juce::Colour (0xff160306)); g.fillRoundedRectangle (r, 6); g.setColour (juce::Colour (0xff2b0a10)); g.drawRoundedRectangle (r.reduced (.5f), 6, 1.f);
            g.setFont (juce::FontOptions (46.f, juce::Font::bold)); const auto s = txt(); g.setColour (col::pink.withAlpha (.35f)); g.drawText (s, getLocalBounds().translated (0, 1), juce::Justification::centred, false);
            g.setColour (juce::Colour (0xffff5a4a)); g.drawText (s, getLocalBounds(), juce::Justification::centred, false);
        }
        void mouseUp (const juce::MouseEvent& e) override { if (onTap) onTap (e.y < getHeight() / 2); }
    };
    struct PresetBar : Cell
    {
        PawphetProcessor& p; explicit PresetBar (PawphetProcessor& pr) : p (pr) { text = [this] { return p.cur.name + p.cur.cat + juce::String (p.cur.num) + juce::String (p.cur.bank) + (p.store.isFav (p.cur.bank, p.cur.num) ? "*" : ""); }; isOn = [] { return false; }; }
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat(); g.setColour (juce::Colour (0xff0b0a0e)); g.fillRoundedRectangle (r, 6); g.setColour (juce::Colour (0xff2b2830)); g.drawRoundedRectangle (r.reduced (.5f), 6, 1.f);
            g.setColour (col::lav); g.setFont (bold (10.f)); g.drawText ("BANK " + juce::String::charToString (bankLetters[p.cur.bank]), 12, 0, 60, getHeight(), juce::Justification::left, false);
            g.setColour (col::pink); g.setFont (bold (12.f)); g.drawText (juce::String (globalNum (p.cur.bank, p.cur.num)).paddedLeft ('0', 3), 66, 0, 44, getHeight(), juce::Justification::left, false);
            g.setColour (col::ice); g.setFont (bold (14.f)); g.drawText (p.cur.name.toUpperCase(), 112, 0, 170, getHeight(), juce::Justification::left, false);
            g.setColour (col::teal); g.setFont (bold (9.f)); g.drawText (p.cur.cat, 270, 0, 66, getHeight(), juce::Justification::right, false);
            const bool fav = p.store.isFav (p.cur.bank, p.cur.num) && p.cur.name != "EMPTY";
            g.setColour (fav ? col::yellow : juce::Colour (0xffB3ACCF)); g.setFont (juce::FontOptions (15.f)); g.drawText (juce::String::fromUTF8 (fav ? "\xE2\x98\x85" : "\xE2\x98\x86"), getWidth() - 32, 0, 26, getHeight(), juce::Justification::centred, false);
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! contains (e.getPosition())) return;
            if (e.x > getWidth() - 34) { if (p.cur.name != "EMPTY") p.store.toggleFav (p.cur.bank, p.cur.num); repaint(); return; }
            if (onClick) onClick();
        }
    };
};

PawphetEditor::PawphetEditor (PawphetProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    const bool standalone = juce::JUCEApplicationBase::isStandaloneApp();
    designH = standalone ? 800 : 720;
    content = std::make_unique<Content> (p, *this, standalone); addAndMakeVisible (*content);
    constrainer.setFixedAspectRatio (1600.0 / designH); constrainer.setMinimumSize (640, (int) (640.0 * designH / 1600)); constrainer.setMaximumSize (3200, (int) (3200.0 * designH / 1600));
    setConstrainer (&constrainer); setResizable (true, false);
    border = std::make_unique<juce::ResizableBorderComponent> (this, &constrainer); border->setBorderThickness (juce::BorderSize<int> (6)); addAndMakeVisible (*border);
    const int w = juce::jlimit (640, 3200, p.editorW.load());
    setSize (w, (int) std::round (w * designH / 1600.0));
}
PawphetEditor::~PawphetEditor() { setLookAndFeel (nullptr); }
void PawphetEditor::showPage (int p) { content->setPage (p); content->frame(); }
void PawphetEditor::showBrowser() { content->openBrowser(); content->frame(); }
juce::Image PawphetEditor::snapshot() { return content->createComponentSnapshot ({ 0, 0, 1600, designH }, true, 1.0f); }

void PawphetEditor::resized()
{
    const float s = (float) getWidth() / 1600.f;
    content->setBounds (0, 0, 1600, designH); content->setTransform (juce::AffineTransform::scale (s));
    border->setBounds (getLocalBounds());
    proc.editorW = getWidth();
}
}
