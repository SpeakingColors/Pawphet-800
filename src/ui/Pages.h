// Native FX and MOD pages, drawn to match the approved mockup (mockup/Pawphet-800_mockup.html). Knobs come from
// Layout.h like on the sound page; this file adds the module preset bars, choice chips, the live displays, the
// EQ editor with its floating band window, the wheels and the mod matrix. Coordinates are design space (panel x = 0).
#pragma once
#include "Widgets.h"
#include "FxPresets.h"
#include "../PluginProcessor.h"
#include "pawphet/Fx.h"

namespace pawphet::ui
{
struct PageCtx
{
    PawphetProcessor& proc;
    std::function<double (const char*)> get;
    std::function<void (const char*, double)> set;
    std::function<void (const juce::String&)> toast;
    std::function<void (juce::Component&, const juce::String&)> tip;
};

inline void darkBox (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (juce::Colour (0xff07050a)); g.fillRoundedRectangle (r, 6);
    g.setColour (juce::Colour (0xff1e1a24)); g.drawRoundedRectangle (r.reduced (.5f), 6, 1.f);
}

// ---------- chip: small button with a lit state (mockup mkBtn / chipCss) ----------
struct Chip : juce::Component
{
    std::function<juce::String()> text; std::function<bool()> on; std::function<void()> click; std::function<bool()> enabled; juce::Colour c { col::pink };
    float fh = 8.5f; bool lastOn = false; juce::String lastT;
    void poll() { const bool o = on ? on() : false; const auto t = text ? text() : juce::String(); if (o != lastOn || t != lastT) { lastOn = o; lastT = t; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        const bool o = on ? on() : false, en = enabled ? enabled() : true; auto r = getLocalBounds().toFloat().reduced (.5f);
        g.setOpacity (en ? 1.f : .3f);
        if (getProperties().contains ("noplate") || getProperties().contains ("box") || getProperties().contains ("text")) { g.setColour (o ? c : (getProperties().contains ("noplate") ? c : col::ice)); if (getProperties().contains ("text") && ! o) g.setColour (juce::Colour (0xffC9C2E4)); g.setFont (bold (fh)); g.drawText (text ? text() : juce::String(), getLocalBounds(), juce::Justification::centred, false); return; }
        g.setColour (o ? c.withAlpha (.13f) : juce::Colours::transparentBlack); g.fillRoundedRectangle (r, 6);
        g.setColour (o ? c : juce::Colour (0xff3a2a40)); g.drawRoundedRectangle (r, 6, 1.f);
        g.setColour (o ? c : col::ice); g.setFont (bold (fh)); g.drawText (text ? text() : juce::String(), getLocalBounds(), juce::Justification::centred, false);
    }
    void mouseUp (const juce::MouseEvent& e) override { if (contains (e.getPosition()) && click && (! enabled || enabled())) { click(); repaint(); } }
};

// ---------- FX page ----------
class FxPage : public juce::Component
{
public:
    explicit FxPage (PageCtx c) : ctx (std::move (c))
    {
        setInterceptsMouseClicks (false, true);
        modIdx.fill (0); loadUser(); juce::Desktop::getInstance().addGlobalMouseListener (this);
        // rack preset bar
        rackBar = add ({ 300, 112, 330, 28 }, [this] { return rackText(); }, {}, [this] { rackMenu(); }, col::ice, 12.f);
        rackBar->getProperties().set ("noplate", true);
        add ({ 150, 112, 140, 28 }, [] { return juce::String::fromUTF8 ("\xE2\x97\x82"); }, {}, [this] { applyRack (rack - 1); }, col::pink, 14.f)->getProperties().set ("noplate", true);
        add ({ 640, 112, 140, 28 }, [] { return juce::String::fromUTF8 ("\xE2\x96\xB8"); }, {}, [this] { applyRack (rack + 1); }, col::pink, 14.f)->getProperties().set ("noplate", true);
        ctx.tip (*rackBar, "FX rack preset. Click for the list and to save, rename or delete your own racks. Arrows step through them. Shows Custom (unsaved) when you changed something.");
        // module preset bars: { module, x, y, w, colour }
        struct MB { int m; int x, y, w; juce::uint32 c; };
        const MB mbs[] = { { 0, 24, 182, 200, 0xffFF7BB1 }, { 1, 258, 182, 340, 0xff02EBBA }, { 2, 882, 182, 210, 0xffFFA600 }, { 3, 1126, 182, 230, 0xff6CC9F5 },
                           { 4, 24, 426, 360, 0xffFF9000 }, { 5, 420, 426, 266, 0xffFF1383 }, { 6, 972, 426, 100, 0xffFEE400 }, { 7, 1106, 426, 250, 0xff00F5A0 } };
        for (const auto& b : mbs)
        {
            const int m = b.m; const juce::Colour cc (b.c);
            add ({ b.x, b.y, 22, 20 }, [] { return juce::String::fromUTF8 ("\xE2\x97\x82"); }, {}, [this, m] { applyMod (m, modIdx[(size_t) m] - 1); }, cc, 12.f)->getProperties().set ("noplate", true);
            const bool narrow = b.w < 130;
            auto* nm = add ({ b.x + 24, b.y, b.w - 48, 20 }, [this, m, narrow] { return modName (m, narrow); }, {}, {}, col::ice, 9.5f);
            nm->click = [this, m, nm] { modMenu (m, nm); };
            nm->getProperties().set ("box", true);
            ctx.tip (*nm, "Module preset. Click for the list and to save, rename or delete your own (marked with a star). Arrows step through them. Shows Custom (unsaved) when you changed something.");
            add ({ b.x + b.w - 22, b.y, 22, 20 }, [] { return juce::String::fromUTF8 ("\xE2\x96\xB8"); }, {}, [this, m] { applyMod (m, modIdx[(size_t) m] + 1); }, cc, 12.f)->getProperties().set ("noplate", true);
        }
        // opto mode
        chips ({ 884, 208 }, 99, 22, 8, { "COMPRESS", "LIMIT" }, "opMode", col::amber, "Opto mode. COMPRESS is gentle (about 3:1). LIMIT is firm (about 10:1).");
        // delay time and type
        chips ({ 26, 452 }, 38, 22, 3, { "1/16", "1/8", "1/8 D", "1/4", "1/4 D", "1/2", "1 BAR", "2 BAR", "4 BAR" }, "dlyDiv", col::orange, "Delay time: note lengths and bars of the host tempo.");
        chips ({ 26, 504 }, 40, 22, 3, { "SYNC", "FREE" }, "dlySync", col::amber, "Delay timing. SYNC: note lengths and bars of the tempo. FREE: the TIME knob in milliseconds.");
        chips ({ 118, 504 }, 41, 22, 3, { "KEEP", "NOTE", "BEAT", "BAR", "2 BAR", "4 BAR" }, "dlyRst", col::pink, "Clear echoes on. KEEP: echoes ring on. NOTE: a new note clears the old echoes, so the echoes follow each note. BEAT, BAR, 2 BAR, 4 BAR: clears them on the grid, for gated and looping delays. Fades out in 4 ms, no clicks.");
        chips ({ 26, 478 }, 68, 22, 4, { "STUDIO", "TAPE", "PONG", "MOD", "REVERSE" }, "dlyType", col::amber, "Delay type. Studio: clean. Tape: wow, flutter, dark repeats. Pong: bounces left and right. Mod: chorused repeats. Reverse: swells into the echo.");
        // reverb type chips
        static const char* rt[] = { "PLATE", "HALL", "VELVET", "ROOM", "CHAMBER", "ARENA", "SHIMMER", "LEXICAT" };
        static const char* rtip[] = { "Plate. Bright and smooth.", "Hall. Wide and natural.", "Velvet. Dense and thick.", "Room. Small and tight.", "Chamber. Medium, even.", "Arena. Huge and long.",
                                      "Shimmer. Feeds an octave-up copy of the tail back in. Works with every type; set the amount and the pitch with the SHIM and PITCH knobs.",
                                      "Lexicat. Our big modulated hall with its own controls (bass multiplier, crossover, shape, spread, spin, wander). BLEND mixes it with the type above." };
        for (int i = 0; i < 8; ++i)
        {
            auto* ch = chip ({ 420 + (i % 4) * 68, 452 + (i >> 2) * 26, 64, 22 }, rt[i], i == 6 ? col::ice : i == 7 ? col::purple : col::pink);
            ch->on = [this, i] { const bool L = ctx.get ("lexMix") > 0.02; return i < 6 ? (! L && (int) std::round (ctx.get ("revType")) == i) : i == 6 ? (ctx.get ("revShim") > 0.02 || ctx.get ("revShim2") > 0.02) : L; };
            ch->click = [this, i]
            {
                if (i < 6) { ctx.set ("revType", i); ctx.set ("lexMix", 0); }
                else if (i == 6) { if (ctx.get ("revShim") > 0.02 || ctx.get ("revShim2") > 0.02) { ctx.set ("revShim", 0); ctx.set ("revShim2", 0); } else { ctx.set ("revShim", 0.45); if (std::abs (ctx.get ("revShift")) < 1) ctx.set ("revShift", 12); } }
                else ctx.set ("lexMix", ctx.get ("lexMix") > 0.02 ? 0 : 1);
            };
            ctx.tip (*ch, rtip[i]);
        }
        static const char* lm[] = { "HALL", "RANDOM", "PLATE", "CHAMBER", "ROOM" };
        for (int i = 0; i < 5; ++i)
        {
            auto* ch = chip ({ 420 + i * 54, 504, 50, 20 }, lm[i], col::purple); ch->fh = 8.f;
            ch->on = [this, i] { return (int) std::round (ctx.get ("lexMode")) == i; }; ch->click = [this, i] { ctx.set ("lexMode", i); };
            ctx.tip (*ch, "Lexicat mode. Hall: stable and wide. Random: the big moving random hall. Plate: dense from the start. Chamber and room: smaller and tighter.");
            lexChips.push_back (ch);
        }
        // EQ buttons
        auto* addB = chip ({ 608, 182, 74, 20 }, "+ BAND", col::teal); addB->click = [this] { eq->addBand (1000, 0, 0); };
        auto* clrB = chip ({ 688, 182, 60, 20 }, "CLEAR", col::pink); clrB->click = [this] { for (int n = 1; n <= 8; ++n) ctx.set (k (n, "on"), 0); eq->select (-1); };
        ctx.tip (*addB, "Add a band. Or double click an empty spot in the display. Up to 8 bands."); ctx.tip (*clrB, "Clear. Switches all bands off.");
        // displays
        vis.push_back (std::make_unique<Vis> (*this, Vis::Drive)); vis.back()->setBounds (26, 210, 196, 90);
        vis.push_back (std::make_unique<Vis> (*this, Vis::Opto)); vis.back()->setBounds (884, 236, 206, 74);
        vis.push_back (std::make_unique<Vis> (*this, Vis::Chorus)); vis.back()->setBounds (1128, 210, 226, 90);
        vis.push_back (std::make_unique<Vis> (*this, Vis::Delay)); vis.back()->setBounds (26, 530, 356, 68);
        vis.push_back (std::make_unique<Vis> (*this, Vis::Reverb)); vis.back()->setBounds (420, 530, 238, 152);
        vis.push_back (std::make_unique<Vis> (*this, Vis::Ott)); vis.back()->setBounds (974, 454, 96, 140);
        vis.push_back (std::make_unique<Vis> (*this, Vis::Dm)); vis.back()->setBounds (1108, 454, 246, 142);
        static const char* vt[] = { "Drive. Left: the curve the trio draws. Right: a sine going in (grey) and what comes out (pink). Straight is clean, flatter on top is saturation.",
            "Opto. Left: how much the level is turned down at each input level. Right: the gain reduction over the last four seconds.",
            "Chorus. The ribbons move at the chorus rate. Wider is deeper; they fade when the mix is zero.",
            "Echoes. One bar per repeat, top lane left, bottom lane right. PONG alternates sides.",
            "Reverb. The curve is the tail over time; the label shows the decay time (RT60).",
            "OTT. Three bands, each squashed down when loud and lifted when quiet. The bars show how much of the effect is mixed in.",
            "Multiband. Gain reduction of the four bands and the safety limiter, in dB." };
        for (size_t i = 0; i < vis.size(); ++i) { addAndMakeVisible (*vis[i]); ctx.tip (*vis[i], vt[i]); }
        eq = std::make_unique<EqEditor> (*this); eq->setBounds (260, 210, 586, 176); addAndMakeVisible (*eq);
        ctx.tip (*eq, "EQ. Drag a dot to move a band. Mouse wheel on a dot changes the Q. Double click an empty spot to add a band, click a dot for its window. Delete removes the selected band.");
        win = std::make_unique<BandWindow> (*this); addChildComponent (*win);
    }

    // ---- per frame ----
    void poll()
    {
        if (--matchTick <= 0) { updateMatches(); matchTick = 3; }
        for (auto* c : chipsList) c->poll();
        const bool L = ctx.get ("lexMix") > 0.02; for (auto* c : lexChips) c->setVisible (L && isVisible());
        oGR[(size_t) gp] = ctx.proc.fxOpGR.load(); gp = (gp + 1) % (int) oGR.size();
        for (auto& v : vis) v->repaint();
        eq->repaint(); if (win->isVisible()) win->refresh();
    }
    bool lexOn() const { return ctx.get ("lexMix") > 0.02; }
    static const char* k (int n, const char* s) { static std::map<std::string, std::string> cache; auto key = "e" + std::to_string (n) + s; return cache.emplace (key, key).first->second.c_str(); }
    bool keyPressed (const juce::KeyPress& kp) override
    {
        if (eq->sel < 0) return false;
        if (kp == juce::KeyPress::deleteKey || kp == juce::KeyPress::backspaceKey) { ctx.set (k (eq->sel + 1, "on"), 0); eq->select (-1); return true; }
        if (kp == juce::KeyPress::escapeKey) { eq->select (-1); return true; }
        return false;
    }

    PageCtx ctx;

private:
    int rack = 0; std::array<int, 8> modIdx {}; Chip* rackBar = nullptr;
    std::vector<Chip*> chipsList, lexChips; juce::OwnedArray<Chip> owned;
    std::array<float, 120> oGR {}; int gp = 0;

    Chip* add (juce::Rectangle<int> r, std::function<juce::String()> t, std::function<bool()> on, std::function<void()> click, juce::Colour c, float fh)
    {
        auto* ch = new Chip(); ch->text = std::move (t); ch->on = std::move (on); ch->click = std::move (click); ch->c = c; ch->fh = fh; ch->setBounds (r);
        owned.add (ch); chipsList.push_back (ch); addAndMakeVisible (ch); return ch;
    }
    Chip* chip (juce::Rectangle<int> r, const juce::String& t, juce::Colour c) { return add (r, [t] { return t; }, {}, {}, c, 8.5f); }
    void chips (juce::Point<int> o, int w, int h, int gap, std::initializer_list<const char*> names, const char* id, juce::Colour c, const juce::String& tipT)
    {
        int i = 0;
        for (auto* n : names)
        {
            auto* ch = chip ({ o.x + i * (w + gap), o.y, w, h }, n, c);
            ch->on = [this, id, i] { return (int) std::round (ctx.get (id)) == i; }; ch->click = [this, id, i] { ctx.set (id, i); };
            ctx.tip (*ch, tipT); ++i;
        }
    }
public:
    // ---- module and rack presets: factory ones plus your own, kept in fx_presets.json (same JSON as the playable page) ----
    struct UEntry { juce::String name, cat; std::vector<std::pair<juce::String, double>> p; };
    std::array<std::vector<UEntry>, 8> umod; std::vector<UEntry> urack;
    std::array<int, 8> modMatch {}; int rackMatch = 0, matchTick = 0;
    juce::File fxFile() const { return ctx.proc.store.dir().getChildFile ("fx_presets.json"); }
    static std::vector<std::pair<juce::String, double>> readP (const juce::var& v)
    {
        std::vector<std::pair<juce::String, double>> out;
        if (auto* o = v.getDynamicObject()) for (auto& pr : o->getProperties()) if (pr.value.isDouble() || pr.value.isInt() || pr.value.isInt64()) out.push_back ({ pr.name.toString(), (double) pr.value });
        return out;
    }
    static juce::var writeEntry (const UEntry& e)
    {
        auto* o = new juce::DynamicObject(); o->setProperty ("name", e.name); if (e.cat.isNotEmpty()) o->setProperty ("cat", e.cat);
        auto* pp = new juce::DynamicObject(); for (auto& kv : e.p) pp->setProperty (kv.first, kv.second); o->setProperty ("p", juce::var (pp)); return juce::var (o);
    }
    void loadUser()
    {
        const auto v = juce::JSON::parse (fxFile());
        for (int m = 0; m < fxpresets::moduleCount; ++m)
            if (auto* a = v["modules"][fxpresets::modules[m].id].getArray())
                for (auto& x : *a) { UEntry e { x["name"].toString().substring (0, 28), {}, readP (x["p"]) }; if (e.name.isNotEmpty()) umod[(size_t) m].push_back (e); }
        if (auto* a = v["racks"].getArray())
            for (auto& x : *a) { UEntry e { x["name"].toString().substring (0, 28), x["cat"].toString(), readP (x["p"]) }; if (e.name.isNotEmpty()) urack.push_back (e); }
    }
    void saveUser()
    {
        auto* root = new juce::DynamicObject(); auto* mods = new juce::DynamicObject();
        for (int m = 0; m < fxpresets::moduleCount; ++m) { juce::Array<juce::var> a; for (auto& e : umod[(size_t) m]) a.add (writeEntry (e)); mods->setProperty (fxpresets::modules[m].id, a); }
        root->setProperty ("modules", juce::var (mods)); juce::Array<juce::var> r; for (auto& e : urack) r.add (writeEntry (e)); root->setProperty ("racks", r);
        fxFile().getParentDirectory().createDirectory(); fxFile().replaceWithText (juce::JSON::toString (juce::var (root)));
        matchTick = 0;
    }
    static double defOf (const char* key) { int n; const auto* t = paramTable (n); for (int j = 0; j < n; ++j) if (! std::strcmp (t[j].id, key)) return t[j].def; return 0; }
    int modCount (int m) const { return fxpresets::modules[m].np + (int) umod[(size_t) m].size(); }
    double modValue (int m, int idx, const char* key) const
    {
        const auto& mod = fxpresets::modules[m];
        if (idx < mod.np) { const auto& pr = mod.presets[idx]; for (int j = 0; j < pr.n; ++j) if (! std::strcmp (pr.kv[j].id, key)) return pr.kv[j].v; return defOf (key); }
        for (auto& kv : umod[(size_t) m][(size_t) (idx - mod.np)].p) if (kv.first == key) return kv.second;
        return defOf (key);
    }
    static bool near (double a, double b) { return std::fabs (a - b) <= 1e-4 * (1 + std::fabs (b)); }
    bool modMatches (int m, int idx) const
    {
        const auto& mod = fxpresets::modules[m];
        for (int i = 0; i < mod.nk; ++i) if (! near (ctx.get (mod.keys[i]), modValue (m, idx, mod.keys[i]))) return false;
        return true;
    }
    int findMod (int m) const
    {
        const int cur = modIdx[(size_t) m]; if (cur < modCount (m) && modMatches (m, cur)) return cur;
        for (int i = 0; i < modCount (m); ++i) if (modMatches (m, i)) return i;
        return -1;
    }
    int rackCount() const { return fxpresets::count + (int) urack.size(); }
    bool rackMatches (int i) const
    {
        if (i < fxpresets::count) { for (int m = 0; m < fxpresets::moduleCount; ++m) if (! modMatches (m, fxpresets::list[i].mod[m])) return false; return true; }
        const auto& e = urack[(size_t) (i - fxpresets::count)];
        for (int m = 0; m < fxpresets::moduleCount; ++m)
            for (int k2 = 0; k2 < fxpresets::modules[m].nk; ++k2)
            {
                const char* key = fxpresets::modules[m].keys[k2]; double v = defOf (key);
                for (auto& kv : e.p) if (kv.first == key) v = kv.second;
                if (! near (ctx.get (key), v)) return false;
            }
        return true;
    }
    void updateMatches()
    {
        for (int m = 0; m < fxpresets::moduleCount; ++m) { modMatch[(size_t) m] = findMod (m); if (modMatch[(size_t) m] >= 0) modIdx[(size_t) m] = modMatch[(size_t) m]; }
        rackMatch = -1; if (rack < rackCount() && rackMatches (rack)) rackMatch = rack; else for (int i = 0; i < rackCount(); ++i) if (rackMatches (i)) { rackMatch = i; break; }
        if (rackMatch >= 0) rack = rackMatch;
    }
    juce::String modEntryName (int m, int idx) const
    {
        const auto& mod = fxpresets::modules[m];
        return idx < mod.np ? juce::String (mod.presets[idx].name) : juce::String::fromUTF8 ("\xE2\x98\x85 ") + umod[(size_t) m][(size_t) (idx - mod.np)].name;
    }
    juce::String rackEntryName (int i) const { return i < fxpresets::count ? juce::String (fxpresets::list[i].name) : juce::String::fromUTF8 ("\xE2\x98\x85 ") + urack[(size_t) (i - fxpresets::count)].name; }
    juce::String rackEntryCat (int i) const { return i < fxpresets::count ? juce::String (fxpresets::list[i].cat) : (urack[(size_t) (i - fxpresets::count)].cat.isEmpty() ? juce::String ("MINE") : urack[(size_t) (i - fxpresets::count)].cat); }
    juce::String modName (int m, bool narrow) const
    {
        const int i = modMatch[(size_t) m]; if (i >= 0) return modEntryName (m, i);
        return narrow ? "Custom" : "Custom (unsaved)";
    }
    juce::String rackText() const
    {
        if (rackMatch < 0) return "Custom (unsaved)   CLICK TO SAVE";
        return rackEntryName (rackMatch) + "   " + rackEntryCat (rackMatch) + " \xc2\xb7 " + juce::String (rackMatch + 1) + "/" + juce::String (rackCount());
    }
    void applyMod (int m, int idx)
    {
        const auto& mod = fxpresets::modules[m]; const int n = modCount (m); idx = (idx % n + n) % n; modIdx[(size_t) m] = idx;
        for (int i = 0; i < mod.nk; ++i) ctx.set (mod.keys[i], modValue (m, idx, mod.keys[i]));
        if (m == 1 && eq) eq->select (-1);
        matchTick = 0; repaint();
    }
    void applyRack (int i)
    {
        const int n = rackCount(); rack = (i % n + n) % n;
        if (rack < fxpresets::count) { for (int m = 0; m < fxpresets::moduleCount; ++m) applyMod (m, fxpresets::list[rack].mod[m]); }
        else
        {
            const auto& e = urack[(size_t) (rack - fxpresets::count)];
            for (int m = 0; m < fxpresets::moduleCount; ++m)
                for (int k2 = 0; k2 < fxpresets::modules[m].nk; ++k2) { const char* key = fxpresets::modules[m].keys[k2]; double v = defOf (key); for (auto& kv : e.p) if (kv.first == key) v = kv.second; ctx.set (key, v); }
            if (eq) eq->select (-1);
        }
        matchTick = 0; ctx.toast ("FX rack: " + rackEntryName (rack));
    }
    std::vector<std::pair<juce::String, double>> currentValues (int m) const
    {
        std::vector<std::pair<juce::String, double>> out; const auto& mod = fxpresets::modules[m];
        for (int i = 0; i < mod.nk; ++i) out.push_back ({ mod.keys[i], ctx.get (mod.keys[i]) });
        return out;
    }
    void askName (const juce::String& title, const juce::String& def, std::function<void (juce::String)> ok)
    {
        auto* aw = new juce::AlertWindow (title, "Name (up to 28 letters)", juce::MessageBoxIconType::NoIcon, this);
        aw->addTextEditor ("n", def); aw->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey)); aw->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        aw->enterModalState (true, juce::ModalCallbackFunction::create ([aw, ok] (int r)
        {
            if (r != 1) return; const auto t = aw->getTextEditorContents ("n").trim().substring (0, 28);
            if (t.isNotEmpty()) ok (t);
        }), true);
    }
    void askDelete (const juce::String& name, std::function<void()> ok)
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Delete preset", "Delete your preset \"" + name + "\"? This cannot be undone.", "DELETE", "CANCEL", this,
            juce::ModalCallbackFunction::create ([ok] (int r) { if (r == 1) ok(); }));
    }
    // your own presets: SAVE AS NEW for anything; SAVE CHANGES, RENAME and DELETE only on your own (factory presets stay as they are)
    void modMenu (int m, juce::Component* target)
    {
        juce::PopupMenu pm; const int n = modCount (m), cur = modMatch[(size_t) m], sel = modIdx[(size_t) m], np = fxpresets::modules[m].np;
        for (int i = 0; i < n; ++i) pm.addItem (i + 1, modEntryName (m, i), true, i == cur);
        pm.addSeparator(); pm.addItem (1000, "+ SAVE AS NEW...");
        const bool mine = sel >= np && sel < n;
        if (mine) { const auto nm = umod[(size_t) m][(size_t) (sel - np)].name; pm.addItem (1001, "SAVE CHANGES TO \"" + nm + "\""); pm.addItem (1002, "RENAME \"" + nm + "\"..."); pm.addItem (1003, "DELETE \"" + nm + "\""); }
        juce::Component::SafePointer<FxPage> sp (this);
        pm.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target).withMinimumWidth (220), [sp, m, sel, np] (int r)
        {
            if (sp == nullptr || r <= 0) return; auto& P = *sp;
            if (r < 1000) { P.applyMod (m, r - 1); return; }
            if (r == 1000) { P.askName ("SAVE " + juce::String (fxpresets::modules[m].id).toUpperCase() + " PRESET", "My preset", [sp, m] (juce::String nm) { if (sp == nullptr) return; sp->umod[(size_t) m].push_back ({ nm, {}, sp->currentValues (m) }); sp->modIdx[(size_t) m] = sp->modCount (m) - 1; sp->saveUser(); sp->ctx.toast ("Saved " + nm); }); return; }
            auto& e = P.umod[(size_t) m][(size_t) (sel - np)];
            if (r == 1001) { e.p = P.currentValues (m); P.saveUser(); P.ctx.toast ("Updated " + e.name); }
            if (r == 1002) P.askName ("RENAME", e.name, [sp, m, sel, np] (juce::String nm) { if (sp == nullptr) return; sp->umod[(size_t) m][(size_t) (sel - np)].name = nm; sp->saveUser(); });
            if (r == 1003) P.askDelete (e.name, [sp, m, sel, np] { if (sp == nullptr) return; auto& v = sp->umod[(size_t) m]; v.erase (v.begin() + (sel - np)); sp->modIdx[(size_t) m] = 0; sp->saveUser(); sp->ctx.toast ("Deleted"); });
        });
    }
    void rackMenu()
    {
        juce::PopupMenu pm; const int n = rackCount(), np = fxpresets::count, sel = rack;
        for (int i = 0; i < n; ++i) pm.addItem (i + 1, rackEntryName (i) + "   (" + rackEntryCat (i) + ")", true, i == rackMatch);
        pm.addSeparator(); pm.addItem (1000, "+ SAVE AS NEW...");
        const bool mine = sel >= np && sel < n;
        if (mine) { const auto nm = urack[(size_t) (sel - np)].name; pm.addItem (1001, "SAVE CHANGES TO \"" + nm + "\""); pm.addItem (1002, "RENAME \"" + nm + "\"..."); pm.addItem (1003, "DELETE \"" + nm + "\""); }
        juce::Component::SafePointer<FxPage> sp (this);
        pm.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (rackBar).withMinimumWidth (330), [sp, sel, np] (int r)
        {
            if (sp == nullptr || r <= 0) return; auto& P = *sp;
            auto all = [sp] { std::vector<std::pair<juce::String, double>> v; for (int m = 0; m < fxpresets::moduleCount; ++m) for (auto& kv : sp->currentValues (m)) v.push_back (kv); return v; };
            if (r < 1000) { P.applyRack (r - 1); return; }
            if (r == 1000) { P.askName ("SAVE RACK PRESET", "My rack", [sp, all] (juce::String nm) { if (sp == nullptr) return; sp->urack.push_back ({ nm, "MINE", all() }); sp->rack = sp->rackCount() - 1; sp->saveUser(); sp->ctx.toast ("Saved rack " + nm); }); return; }
            auto& e = P.urack[(size_t) (sel - np)];
            if (r == 1001) { e.p = all(); P.saveUser(); P.ctx.toast ("Updated " + e.name); }
            if (r == 1002) P.askName ("RENAME", e.name, [sp, sel, np] (juce::String nm) { if (sp == nullptr) return; sp->urack[(size_t) (sel - np)].name = nm; sp->saveUser(); });
            if (r == 1003) P.askDelete (e.name, [sp, sel, np] { if (sp == nullptr) return; sp->urack.erase (sp->urack.begin() + (sel - np)); sp->rack = 0; sp->saveUser(); sp->ctx.toast ("Deleted"); });
        });
    }
    // EQ band window: a click anywhere outside it closes it (Settings can turn that off)
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! win || ! win->isVisible() || ! ctx.proc.eqClose || ! isShowing()) return;
        auto* c = e.eventComponent; if (c == nullptr) return;
        if (c == win.get() || win->isParentOf (c) || c == eq.get() || eq->isParentOf (c)) return;
        if (getTopLevelComponent() != c->getTopLevelComponent()) return;   // popup menus and alert windows
        hideWindow();
    }
    ~FxPage() override { juce::Desktop::getInstance().removeGlobalMouseListener (this); }
    juce::Point<int> winUser { -1, -1 };

    void paint (juce::Graphics& g) override
    {
        g.setColour (col::rose); g.setFont (bold (8.f)); g.drawText ("FX RACK PRESET", 30, 118, 105, 11, juce::Justification::left, false);
        for (auto c : owned) if (c->getProperties().contains ("box")) { auto r = c->getBounds().toFloat(); g.setColour (juce::Colour (0xff0b0a0e)); g.fillRoundedRectangle (r, 4); g.setColour (juce::Colour (0xff2b2830)); g.drawRoundedRectangle (r.reduced (.5f), 4, 1.f); }
        g.setColour (juce::Colour (0xff9a93b8)); g.setFont (bold (13.f));
        for (auto p : { juce::Point<int> (234, 268), { 858, 268 }, { 1102, 268 }, { 394, 532 }, { 948, 532 }, { 1082, 532 } }) g.drawText (juce::String::fromUTF8 ("\xE2\x96\xB8"), p.x, p.y, 14, 14, juce::Justification::centred, false);
    }

    // ---- displays ----
    struct Vis : juce::Component
    {
        enum Kind { Drive, Opto, Chorus, Delay, Reverb, Ott, Dm };
        FxPage& pg; Kind kind; double ph = 0;
        Vis (FxPage& p, Kind k) : pg (p), kind (k) { setInterceptsMouseClicks (true, false); }
        double get (const char* id) const { return pg.ctx.get (id); }
        void paint (juce::Graphics& g) override
        {
            const float W = (float) getWidth(), H = (float) getHeight(); darkBox (g, getLocalBounds().toFloat());
            switch (kind)
            {
                case Drive: drive (g, W, H); break; case Opto: opto (g, W, H); break; case Chorus: chorus (g, W, H); break;
                case Delay: delay (g, W, H); break; case Reverb: reverb (g, W, H); break; case Ott: ott (g, W, H); break; case Dm: dm (g, W, H); break;
            }
        }
        void drive (juce::Graphics& g, float W, float H)
        {
            const double d = get ("drive"), t = get ("trans"), f = get ("fuzz"), mx = get ("drvMix"); const bool on = d + t + f > 0.001;
            const double mk = on ? fxd::purrMakeup (d, t, f, 0.5) : 1;
            auto sh = [&] (double x) { return on ? (1 - mx) * x + mx * fxd::purrShaper (x * 1.5, d, t, f) * mk / 1.5 : x; };
            const float bw = H - 8; juce::Rectangle<float> b (4, 4, bw, bw);
            g.setColour (juce::Colours::white.withAlpha (.06f)); g.drawLine (b.getX(), b.getCentreY(), b.getRight(), b.getCentreY()); g.drawLine (b.getCentreX(), b.getY(), b.getCentreX(), b.getBottom());
            juce::Path p; for (int i = 0; i <= 60; ++i) { const double x = -1 + 2.0 * i / 60; const float px = b.getX() + (float) (x + 1) * .5f * bw, py = b.getCentreY() - (float) juce::jlimit (-1.0, 1.0, sh (x)) * bw * .5f; i ? p.lineTo (px, py) : p.startNewSubPath (px, py); }
            g.setColour (col::rose); g.strokePath (p, juce::PathStrokeType (1.6f));
            const float x0 = bw + 12, ww = W - x0 - 6; juce::Path a, o;
            for (int i = 0; i <= 80; ++i) { const double u = i / 80.0, s = 0.9 * std::sin (u * 4 * M_PI); const float px = x0 + (float) u * ww; const float ya = H / 2 - (float) s * (H / 2 - 6), yo = H / 2 - (float) juce::jlimit (-1.0, 1.0, sh (s)) * (H / 2 - 6); i ? (a.lineTo (px, ya), o.lineTo (px, yo)) : (a.startNewSubPath (px, ya), o.startNewSubPath (px, yo)); }
            g.setColour (juce::Colours::white.withAlpha (.2f)); g.strokePath (a, juce::PathStrokeType (1.f)); g.setColour (col::rose); g.strokePath (o, juce::PathStrokeType (1.8f));
        }
        void opto (juce::Graphics& g, float W, float H)
        {
            const double pr = get ("opPr"), thr = -(4 + pr * 0.4), ratio = (int) get ("opMode") == 1 ? 10 : 3, knee = (int) get ("opMode") == 1 ? 8 : 12, mix = get ("opMix");
            const float bw = H - 8; juce::Rectangle<float> b (4, 4, bw, bw); juce::Path p;
            for (int i = 0; i <= 60; ++i)
            {
                const double in = -60 + 60.0 * i / 60, over = in - thr; double t = 0;
                if (over > knee / 2) t = over * (1 - 1 / ratio); else if (over > -knee / 2) { const double u = over + knee / 2; t = u * u / (2 * knee) * (1 - 1 / ratio); }
                const double out = in - t * mix; const float px = b.getX() + (float) i / 60 * bw, py = b.getY() + (float) (-out / 60) * bw;
                i ? p.lineTo (px, py) : p.startNewSubPath (px, py);
            }
            g.setColour (juce::Colours::white.withAlpha (.1f)); g.drawLine (b.getX(), b.getBottom(), b.getRight(), b.getY());
            g.setColour (col::amber); g.strokePath (p, juce::PathStrokeType (1.6f));
            const float x0 = bw + 12, ww = W - x0 - 6; const float gr = pg.ctx.proc.fxOpGR.load();
            g.setColour (col::ice); g.setFont (bold (8.f)); g.drawText ("GR " + juce::String (gr, 1) + " dB", (int) x0, 2, (int) ww, 10, juce::Justification::left, false);
            g.drawText (mix < 0.001 ? "off" : "", (int) x0, 2, (int) ww, 10, juce::Justification::right, false);
            juce::Path h; const int n = (int) pg.oGR.size();
            for (int i = 0; i < n; ++i) { const float v = pg.oGR[(size_t) ((pg.gp + i) % n)]; const float px = x0 + ww * i / (n - 1), py = 16 + std::min (1.f, v / 20.f) * (H - 22); i ? h.lineTo (px, py) : h.startNewSubPath (px, py); }
            g.setColour (col::amber); g.strokePath (h, juce::PathStrokeType (1.4f));
        }
        void chorus (juce::Graphics& g, float W, float H)
        {
            const double mix = get ("choMix"), hz = 0.1 * std::pow (30.0, get ("choRate")), dep = get ("choDepth");
            ph += hz / 30.0; ph -= std::floor (ph);
            for (int r = 0; r < 2; ++r)
            {
                juce::Path p; for (int i = 0; i <= 80; ++i) { const float u = i / 80.f; const float y = H / 2 + (float) ((6 + 22 * dep) * std::sin ((u * 2 + ph + r * 0.25) * 2 * M_PI)); i ? p.lineTo (6 + u * (W - 12), y) : p.startNewSubPath (6, y); }
                g.setColour (col::blue.withAlpha ((float) (0.25 + 0.75 * mix) * (r ? .55f : 1.f))); g.strokePath (p, juce::PathStrokeType (1.8f));
            }
            g.setColour (col::ice); g.setFont (bold (8.f)); g.drawText (juce::String (hz, 2) + " Hz  depth " + pct (dep), 0, (int) H - 14, (int) W - 8, 10, juce::Justification::right, false);
        }
        void delay (juce::Graphics& g, float W, float H)
        {
            static const double divs[] = { 0.25, 0.5, 0.75, 1, 1.5, 2, 4, 8, 16 }; static const char* dn[] = { "1/16", "1/8", "1/8 dot", "1/4", "1/4 dot", "1/2", "1 bar", "2 bars", "4 bars" };
            static const double grid[] = { 0, 0, 1, 4, 8, 16 }; static const char* rn[] = { "", "  clear: note", "  clear: beat", "  clear: bar", "  clear: 2 bars", "  clear: 4 bars" };
            const int di = juce::jlimit (0, 8, (int) std::round (get ("dlyDiv"))), ri = juce::jlimit (0, 5, (int) std::round (get ("dlyRst"))); const bool fr = get ("dlySync") > 0.5;
            const double bpm = pg.ctx.proc.hostBpm.load(), ms = fr ? juce::jlimit (1.0, 4000.0, get ("dlyMs")) : std::min (16.0, divs[di] * 60 / bpm) * 1000, fb = 0.9 * get ("dlyFb"), mix = get ("dlyMix");
            const double gms = grid[ri] * 60000 / bpm;
            const bool pong = (int) std::round (get ("dlyType")) == 2; const float span = (float) std::max (2000.0, std::min (8.0 * ms, 16000.0));
            g.setColour (juce::Colours::white.withAlpha (.08f)); g.drawLine (6, H / 2, W - 6, H / 2);
            g.setColour (col::ice); g.setFont (bold (8.f)); g.drawText ("L", 4, 4, 10, 10, juce::Justification::left, false); g.drawText ("R", 4, (int) H - 14, 10, 10, juce::Justification::left, false);
            double a = 1; for (int i = 1; i < 40; ++i)
            {
                const float x = 14 + (float) (i * ms / span) * (W - 20); if (x > W - 6) break;
                const bool right = pong ? (i % 2 == 0) : false; const float h = (float) a * (H / 2 - 8);
                const bool cleared = gms > 0 && i * ms >= gms;   // echoes after a CLEAR are greyed out
                g.setColour (col::orange.withAlpha ((float) (0.25 + 0.75 * mix) * (cleared ? 0.15f : 1.f))); g.fillRect (x - 2, right ? H / 2 + 2 : H / 2 - 2 - h, 4.f, h);
                if (! pong) g.fillRect (x - 2, H / 2 + 2, 4.f, h * .9f);
                a *= fb; if (a < 0.02) break;
            }
            if (gms > 0 && gms < span) { const float cx = 14 + (float) (gms / span) * (W - 20); g.setColour (col::pink.withAlpha (.8f)); const float dl[] = { 3.f, 3.f }; g.drawDashedLine ({ cx, 4.f, cx, H - 16 }, dl, 2); g.setFont (bold (7.f)); g.drawText ("CLEAR", (int) cx - 20, (int) H - 13, 40, 9, juce::Justification::centred, false); }
            g.setFont (bold (8.f)); g.setColour (col::ice);
            g.drawText ((ms < 1000 ? juce::String ((int) std::round (ms)) + " ms " : juce::String (ms / 1000, 2) + " s ") + (fr ? juce::String ("FREE") : juce::String (dn[di])) + rn[ri], 0, (int) H - 14, (int) W - 8, 10, juce::Justification::right, false);
        }
        void reverb (juce::Graphics& g, float W, float H)
        {
            static const char* rn[] = { "PLATE", "HALL", "VELVET", "ROOM", "CHAMBER", "ARENA" };
            const double d = get ("revDecay"); const int ty = juce::jlimit (0, 5, (int) std::round (get ("revType"))); const bool L = pg.lexOn();
            double rt = 0.3 + 9.7 * d * d; if (! L) { if (ty == 3) rt *= 0.6; else if (ty == 4) rt *= 0.85; else if (ty == 5) rt = 0.3 + 9.7 * std::pow (0.35 + 0.65 * d, 2); }
            const double tmax = 4.0; const float x0 = 8, x1 = W - 8, y0 = 18, y1 = H - 20;
            g.setColour (juce::Colours::white.withAlpha (.06f)); for (int s = 1; s <= 3; ++s) { const float x = x0 + (x1 - x0) * s / (float) tmax; g.drawLine (x, y0, x, y1); }
            juce::Path p; p.startNewSubPath (x0, y1);
            for (int i = 0; i <= 80; ++i) { const double t = tmax * i / 80; const double db = -60 * t / rt; const float y = y0 + (float) std::min (1.0, -db / 60) * (y1 - y0); p.lineTo (x0 + (x1 - x0) * i / 80.f, y); }
            p.lineTo (x1, y1); p.closeSubPath(); g.setColour ((L ? col::purple : col::pink).withAlpha (.25f)); g.fillPath (p);
            g.setColour (L ? col::purple : col::pink); g.strokePath (p, juce::PathStrokeType (1.4f));
            g.setColour (col::ice); g.setFont (bold (8.f));
            g.drawText ((L ? juce::String ("LEXICAT") : juce::String (rn[ty])) + "  RT60 about " + juce::String (rt, 1) + " s", 0, 4, (int) W - 6, 10, juce::Justification::right, false);
            for (int s = 0; s <= 4; ++s) g.drawText (juce::String (s) + "s", (int) (x0 + (x1 - x0) * s / tmax) - 10, (int) H - 14, 20, 10, juce::Justification::centred, false);
        }
        void ott (juce::Graphics& g, float W, float H)
        {
            const double a = get ("ottAmt"); static const char* bn[] = { "LOW", "MID", "HIGH" };
            for (int b = 0; b < 3; ++b)
            {
                const float x = 8 + b * (W - 16) / 3, w = (W - 16) / 3 - 6, top = 14, bot = H - 18;
                g.setColour (juce::Colour (0xff15121a)); g.fillRect (x, top, w, bot - top);
                const float h = (float) a * (bot - top) * (0.75f + 0.1f * b); g.setColour (col::yellow.withAlpha (.8f)); g.fillRect (x, bot - h, w, h);
                g.setColour (col::ice); g.setFont (bold (7.5f)); g.drawText (bn[b], (int) x - 4, (int) H - 14, (int) w + 8, 10, juce::Justification::centred, false);
            }
        }
        void dm (juce::Graphics& g, float W, float H)
        {
            static const char* bn[] = { "LOW", "LO MID", "HI MID", "HIGH", "LIM" }; static const char* rg[] = { "<113", "113 to 1.4k", "1.4k to 8.2k", ">8.2k", "" };
            const float x0 = 26, top = 12, bot = H - 30;
            g.setColour (col::ice); g.setFont (bold (7.5f));
            for (int d = 0; d <= 20; d += 5) { const float y = top + (bot - top) * d / 20.f; g.setColour (juce::Colours::white.withAlpha (.06f)); g.drawLine (x0, y, W - 6, y); g.setColour (col::ice); g.drawText (d ? "-" + juce::String (d) : "0", 2, (int) y - 5, 20, 10, juce::Justification::right, false); }
            for (int b = 0; b < 5; ++b)
            {
                const float w = (W - x0 - 10) / 5 - 6, x = x0 + 4 + b * (w + 6);
                const float gr = b < 4 ? pg.ctx.proc.fxDmGR[b].load() : pg.ctx.proc.fxLimGR.load();
                g.setColour (juce::Colour (0xff15121a)); g.fillRect (x, top, w, bot - top);
                const float h = std::min (1.f, gr / 20.f) * (bot - top); g.setColour (b < 4 ? col::teal : col::pink); g.fillRect (x, top, w, h);
                g.setColour (col::ice); g.drawText (bn[b], (int) x - 8, (int) bot + 4, (int) w + 16, 10, juce::Justification::centred, false);
                g.setColour (col::ice.withAlpha (.6f)); g.setFont (bold (6.5f)); g.drawText (rg[b], (int) x - 10, (int) bot + 15, (int) w + 20, 9, juce::Justification::centred, false); g.setFont (bold (7.5f));
            }
        }
    };
    std::vector<std::unique_ptr<Vis>> vis;

    // ---- EQ editor ----
    static juce::Colour typeCol (int t) { static const juce::uint32 c[] = { 0xff02EBBA, 0xffFFA600, 0xffFFA600, 0xffFF1383, 0xffFF1383, 0xffA43DFF, 0xff01FCDC }; return juce::Colour (c[juce::jlimit (0, 6, t)]); }
    static bool flatType (int t) { return t == 3 || t == 4 || t == 5; }
    struct EqEditor : juce::Component
    {
        FxPage& pg; int sel = -1, drag = -1; bool moved = false; juce::Point<float> ds; double dq = 1; juce::String hover;
        static constexpr float W = 586, H = 176, XL = 34, XR = 10, YT = 8, YB = 22;
        explicit EqEditor (FxPage& p) : pg (p) {}
        static float fx (double f) { return XL + (float) (std::log (f / 20) / std::log (1000.0)) * (W - XL - XR); }
        static float gy (double d) { return YT + (float) ((18 - d) / 36) * (H - YT - YB); }
        static double fxi (float x) { return 20 * std::pow (1000.0, (x - XL) / (W - XL - XR)); }
        static double gyi (float y) { return 18 - (y - YT) / (H - YT - YB) * 36; }
        double g (int n, const char* s) const { return pg.ctx.get (FxPage::k (n + 1, s)); }
        void s (int n, const char* key, double v) { pg.ctx.set (FxPage::k (n + 1, key), v); }
        bool on (int n) const { return g (n, "on") > 0.5; }
        float dotY (int n) const { return gy (flatType ((int) g (n, "ty")) ? 0 : juce::jlimit (-18.0, 18.0, g (n, "g"))); }
        int hit (juce::Point<float> p) const { int best = -1; float bd = 13 * 13; for (int n = 0; n < 8; ++n) { if (! on (n)) continue; const float dx = fx (g (n, "f")) - p.x, dy = dotY (n) - p.y, d = dx * dx + dy * dy; if (d < bd) { bd = d; best = n; } } return best; }
        void select (int n) { sel = n; pg.showWindow(); repaint(); }
        int addBand (double f, double gain, int ty)
        {
            int n = -1; for (int i = 0; i < 8; ++i) if (! on (i)) { n = i; break; }
            if (n < 0) { pg.ctx.toast ("All 8 bands are in use"); return -1; }
            s (n, "ty", ty); s (n, "f", juce::jlimit (20.0, 20000.0, f)); s (n, "g", juce::jlimit (-18.0, 18.0, gain)); s (n, "q", 1); s (n, "dy", 0); s (n, "th", -24); s (n, "dg", -6); s (n, "sa", 0); s (n, "am", 0.3); s (n, "on", 1);
            select (n); return n;
        }
        double response (double f) const
        {
            double db = 0; fxd::BQ secs[2];
            for (int n = 0; n < 8; ++n) if (on (n)) { const int k = fxd::eqCoefs ((int) g (n, "ty"), g (n, "f"), g (n, "q"), g (n, "g"), 48000, secs); db += fxd::eqSecDb (secs, k, f, 48000); }
            return db;
        }
        void paint (juce::Graphics& gr) override
        {
            darkBox (gr, getLocalBounds().toFloat());
            gr.setFont (bold (8.f));
            for (int d = -18; d <= 18; d += 6) { const float y = gy (d); gr.setColour (juce::Colours::white.withAlpha (d == 0 ? .14f : .05f)); gr.drawLine (XL, y, W - XR, y); gr.setColour (col::ice); gr.drawText ((d > 0 ? "+" : "") + juce::String (d), 2, (int) y - 5, 28, 10, juce::Justification::right, false); }
            for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
            { const float x = fx (f); gr.setColour (juce::Colours::white.withAlpha (.05f)); gr.drawLine (x, YT, x, H - YB); gr.setColour (col::ice); gr.drawText (f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f), (int) x - 16, (int) (H - 16), 32, 10, juce::Justification::centred, false); }
            juce::Path p; for (int i = 0; i <= 200; ++i) { const float x = XL + (W - XL - XR) * i / 200.f; const float y = gy (juce::jlimit (-20.0, 20.0, response (fxi (x)))); i ? p.lineTo (x, y) : p.startNewSubPath (x, y); }
            gr.setColour (col::teal.withAlpha (.25f)); gr.strokePath (p, juce::PathStrokeType (5.f)); gr.setColour (col::teal); gr.strokePath (p, juce::PathStrokeType (1.8f));
            bool any = false;
            for (int n = 0; n < 8; ++n)
            {
                if (! on (n)) continue; any = true; const int ty = (int) g (n, "ty"); const float x = fx (g (n, "f")), y = dotY (n); const auto c = typeCol (ty);
                if (g (n, "dy") > 0.5 && ! flatType (ty)) { const float yd = gy (juce::jlimit (-18.0, 18.0, g (n, "g") + (g (n, "dg") - g (n, "g")) * pg.ctx.proc.fxEqDyn[n].load())); gr.setColour (col::orange); gr.drawLine (x, y, x, yd, 1.5f); gr.fillEllipse (x - 3, yd - 3, 6, 6); }
                gr.setColour (c.withAlpha (n == sel ? .45f : .2f)); gr.fillEllipse (x - 10, y - 10, 20, 20);
                gr.setColour (c); gr.fillEllipse (x - 6, y - 6, 12, 12); gr.setColour (juce::Colours::black); gr.setFont (bold (8.f)); gr.drawText (juce::String (n + 1), (int) x - 6, (int) y - 6, 12, 12, juce::Justification::centred, false);
            }
            if (! any) { gr.setColour (col::ice); gr.setFont (bold (9.5f)); gr.drawText ("Double click to add a band", getLocalBounds(), juce::Justification::centred, false); }
            if (hover.isNotEmpty()) { gr.setColour (col::ice.withAlpha (.8f)); gr.setFont (bold (8.f)); gr.drawText (hover, 0, 4, (int) W - 8, 10, juce::Justification::right, false); }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const int n = hit (e.position); if (n >= 0) { drag = n; moved = false; ds = e.position; dq = g (n, "q"); select (n); } else select (-1);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (drag < 0) return; if (e.position.getDistanceFrom (ds) > 3) moved = true; if (! moved) return;
            const int ty = (int) g (drag, "ty"); s (drag, "f", juce::jlimit (20.0, 20000.0, fxi (e.position.x)));
            if (flatType (ty)) s (drag, "q", juce::jlimit (0.2, 12.0, dq * std::pow (1.012, ds.y - e.position.y))); else s (drag, "g", juce::jlimit (-18.0, 18.0, gyi (e.position.y)));
            pg.showWindow();
        }
        void mouseUp (const juce::MouseEvent&) override { drag = -1; }
        void mouseMove (const juce::MouseEvent& e) override { hover = fmtHz (juce::jlimit (20.0, 20000.0, fxi (e.position.x))) + "   " + juce::String (juce::jlimit (-18.0, 18.0, gyi (e.position.y)), 1) + " dB"; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hover.clear(); repaint(); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { const int n = hit (e.position); if (n >= 0) { s (n, "g", 0); return; } addBand (fxi (e.position.x), gyi (e.position.y), 0); }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
        {
            const int n = hit (e.position), t = n >= 0 ? n : sel; if (t < 0 || w.deltaY == 0) return;
            s (t, "q", juce::jlimit (0.2, 12.0, g (t, "q") * std::pow (1.12, w.deltaY > 0 ? 1 : -1)));
        }
    };
    std::unique_ptr<EqEditor> eq;

    // ---- floating band window ----
    struct Field : juce::Component
    {
        juce::String label; juce::Colour c; double mn, mx, def; bool log; std::function<double()> get; std::function<void (double)> set; std::function<juce::String (double)> fmt; std::function<bool()> en;
        double sn = 0; float sy = 0;
        double toN (double x) const { return log ? std::log (x / mn) / std::log (mx / mn) : (x - mn) / (mx - mn); }
        double fromN (double n) const { n = juce::jlimit (0.0, 1.0, n); return log ? mn * std::pow (mx / mn, n) : mn + n * (mx - mn); }
        bool ok() const { return ! en || en(); }
        void paint (juce::Graphics& g) override
        {
            g.setOpacity (ok() ? 1.f : .3f); auto r = getLocalBounds().toFloat().reduced (.5f);
            g.setColour (juce::Colour (0xff07050a)); g.fillRoundedRectangle (r, 5); g.setColour (juce::Colour (0xff2a2430)); g.drawRoundedRectangle (r, 5, 1.f);
            g.setColour (c); g.setFont (bold (7.5f)); g.drawText (label, 0, 5, getWidth(), 9, juce::Justification::centred, false);
            g.setColour (col::ice); g.setFont (bold (12.f)); g.drawText (fmt (get()), 0, 16, getWidth(), 16, juce::Justification::centred, false);
        }
        void mouseDown (const juce::MouseEvent& e) override { if (! ok()) return; sy = e.position.y; sn = toN (get()); }
        void mouseDrag (const juce::MouseEvent& e) override { if (! ok()) return; set (fromN (sn + (sy - e.position.y) / (e.mods.isShiftDown() ? 900.0 : 170.0))); repaint(); }
        void mouseDoubleClick (const juce::MouseEvent&) override { if (ok()) set (def); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override { if (ok() && w.deltaY != 0) set (fromN (toN (get()) + (w.deltaY > 0 ? .02 : -.02))); }
    };
    struct BandWindow : juce::Component
    {
        FxPage& pg; juce::OwnedArray<Chip> chips; juce::OwnedArray<Field> fields; juce::String title; juce::Colour tc { col::teal };
        int n() const { return pg.eq->sel; }
        double g (const char* s) const { return n() >= 0 ? pg.ctx.get (FxPage::k (n() + 1, s)) : 0; }
        void s (const char* key, double v) { if (n() >= 0) pg.ctx.set (FxPage::k (n() + 1, key), v); }
        int ty() const { return (int) g ("ty"); }
        bool dynOk() const { const int t = ty(); return g ("dy") > 0.5 && (t == 0 || t == 1 || t == 2 || t == 6); }
        bool satOk() const { const int t = ty(); return (int) g ("sa") > 0 && t != 3 && t != 4; }
        Chip* chip (juce::Rectangle<int> r, const juce::String& t, juce::Colour c) { auto* ch = new Chip(); ch->text = [t] { return t; }; ch->c = c; ch->fh = 8.f; ch->setBounds (r); chips.add (ch); addAndMakeVisible (ch); return ch; }
        explicit BandWindow (FxPage& p) : pg (p)
        {
            setSize (262, 262);
            auto* onB = chip ({ 138, 6, 50, 20 }, "ON", col::teal); onB->text = [this] { return juce::String (g ("on") > 0.5 ? "ON" : "OFF"); }; onB->on = [this] { return g ("on") > 0.5; }; onB->click = [this] { s ("on", g ("on") > 0.5 ? 0 : 1); };
            auto* rm = chip ({ 194, 6, 58, 20 }, "REMOVE", col::pink); rm->click = [this] { s ("on", 0); pg.eq->select (-1); };
            auto* cx = chip ({ 112, 6, 22, 20 }, juce::String::fromUTF8 ("\xC3\x97"), col::ice); cx->click = [this] { pg.hideWindow(); }; cx->getProperties().set ("noplate", true);
            pg.ctx.tip (*cx, "Close this window (the band stays). Drag the title to move the window.");
            struct T { int t; const char* tx; int x, y; };
            for (const auto& t : { T { 3, "HPF", 8, 32 }, T { 1, "LOW SH", 70, 32 }, T { 0, "PEAK", 132, 32 }, T { 5, "NOTCH", 194, 32 }, T { 6, "FORMANT", 8, 56 }, T { 2, "HIGH SH", 70, 56 }, T { 4, "LPF", 132, 56 } })
            { auto* ch = chip ({ t.x, t.y, 58, 20 }, t.tx, typeCol (t.t)); const int tt = t.t; ch->on = [this, tt] { return ty() == tt; }; ch->click = [this, tt] { s ("ty", tt); }; }
            auto fld = [this] (juce::Rectangle<int> r, const char* lab, juce::Colour c, const char* key, double mn, double mx, double def, bool lg, std::function<juce::String (double)> fmt, std::function<bool()> en)
            {
                auto* f = new Field(); f->label = lab; f->c = c; f->mn = mn; f->mx = mx; f->def = def; f->log = lg; f->fmt = std::move (fmt); f->en = std::move (en);
                f->get = [this, key] { return g (key); }; f->set = [this, key] (double v) { s (key, v); }; f->setBounds (r); fields.add (f); addAndMakeVisible (f);
            };
            auto db = [] (double v) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; };
            fld ({ 8, 84, 78, 36 }, "FREQ", col::teal, "f", 20, 20000, 1000, true, [] (double v) { return fmtHz (v); }, {});
            fld ({ 92, 84, 78, 36 }, "GAIN", col::teal, "g", -18, 18, 0, false, db, [this] { return ! flatType (ty()); });
            fld ({ 176, 84, 78, 36 }, "Q", col::teal, "q", 0.2, 12, 1, true, [] (double v) { return juce::String (v, 2); }, [this] { return ty() != 1 && ty() != 2; });
            fld ({ 92, 128, 78, 36 }, "THRESH", col::orange, "th", -60, 0, -24, false, db, [this] { return dynOk(); });
            fld ({ 176, 128, 78, 36 }, "DYN GAIN", col::orange, "dg", -18, 18, -6, false, db, [this] { return dynOk(); });
            fld ({ 194, 184, 60, 36 }, "AMOUNT", col::rose, "am", 0, 1, 0.3, false, [] (double v) { return pct (v); }, [this] { return satOk(); });
            auto* dyn = chip ({ 8, 134, 78, 24 }, "DYNAMIC", col::orange); dyn->on = [this] { return g ("dy") > 0.5; };
            dyn->enabled = [this] { const int t = ty(); return t == 0 || t == 1 || t == 2 || t == 6; }; dyn->click = [this] { s ("dy", g ("dy") > 0.5 ? 0 : 1); };
            struct S { int t; const char* tx; int x, y; };
            for (const auto& t : { S { 0, "CLEAN", 8, 184 }, S { 1, "WARM", 70, 184 }, S { 2, "TUBE", 132, 184 }, S { 3, "TRANS", 8, 208 }, S { 4, "DIST", 70, 208 }, S { 5, "SAT", 132, 208 }, S { 6, "FAT CAT", 8, 232 } })
            { auto* ch = chip ({ t.x, t.y, 58, 20 }, t.tx, col::rose); const int tt = t.t; ch->on = [this, tt] { return (int) g ("sa") == tt; }; ch->enabled = [this] { return ty() != 3 && ty() != 4; }; ch->click = [this, tt] { s ("sa", tt); }; }
        }
        void refresh() { for (auto* c : chips) c->poll(); for (auto* f : fields) f->repaint(); repaint(); }
        void paint (juce::Graphics& gr) override
        {
            auto r = getLocalBounds().toFloat().reduced (.5f); gr.setColour (juce::Colour (0xff15111b)); gr.fillRoundedRectangle (r, 9); gr.setColour (juce::Colour (0xff4a3550)); gr.drawRoundedRectangle (r, 9, 1.f);
            static const char* tn[] = { "PEAK", "LOW SHELF", "HIGH SHELF", "HPF", "LPF", "NOTCH", "FORMANT" };
            gr.setColour (typeCol (ty())); gr.setFont (bold (10.f)); gr.drawText ("BAND " + juce::String (n() + 1) + "  " + tn[juce::jlimit (0, 6, ty())], 10, 9, 128, 14, juce::Justification::left, false);
            gr.setColour (col::rose); gr.setFont (bold (7.5f)); gr.drawText ("SATURATION (ONLY WHAT THE BAND PASSES)", 10, 170, 250, 10, juce::Justification::left, false);
        }
        juce::Point<int> dragFrom; bool dragging = false;   // drag the title strip to move the window; it stays there until the editor closes
        void mouseDown (const juce::MouseEvent& e) override { dragging = e.y < 30 && e.x < 110; dragFrom = getPosition(); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! dragging) return; auto p = dragFrom + e.getOffsetFromDragStart();
            p = { juce::jlimit (0, 1380 - 262, p.x), juce::jlimit (90, 700 - 262, p.y) }; setTopLeftPosition (p); pg.winUser = p;
        }
        juce::MouseCursor getMouseCursor() override { return getMouseXYRelative().y < 30 && getMouseXYRelative().x < 110 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor; }
    };
    std::unique_ptr<BandWindow> win;
public:
    void showWindow()
    {
        const int s = eq->sel; if (s < 0) { win->setVisible (false); return; }
        const float x = 260 + EqEditor::fx (ctx.get (k (s + 1, "f"))); const int left = x < 260 + 586 / 2 ? (int) x + 22 : (int) x - 284;
        if (winUser.x >= 0) win->setTopLeftPosition (winUser); else win->setTopLeftPosition (juce::jlimit (250, 858 - 262 - 4, left), 158 + 48); win->setVisible (true); win->toFront (false); win->refresh();
    }
    void hideWindow() { if (eq) eq->select (-1); }
};

// ---------- MOD page ----------
class ModPage : public juce::Component
{
public:
    static const char* const* srcNames() { static const char* n[] = { "OFF", "LFO 1", "LFO 2", "FILT ENV", "AMP ENV", "MOD ENV", "VELOCITY", "MOD WHEEL", "KEY", "AFTERTOUCH", "RANDOM" }; return n; }
    static const char* const* dstNames() { static const char* n[] = { "OFF", "PITCH", "PITCH A", "PITCH B", "PW A", "PW B", "CUTOFF", "RESONANCE", "FM FROM B", "FM FROM A", "OSC A LVL", "OSC B LVL", "NOISE", "AMP", "PAN", "LFO 1 AMT", "ENV AMT" }; return n; }
    static const char* const* dstUnits() { static const char* n[] = { "", "+-24 st", "+-24 st", "+-24 st", "+-45%", "+-45%", "+-5 oct", "+-100%", "+-100%", "+-100%", "+-100%", "+-100%", "+-100%", "+-100%", "full L/R", "+-100%", "+-100%" }; return n; }

    explicit ModPage (PageCtx c) : ctx (std::move (c))
    {
        setInterceptsMouseClicks (false, true);
        static const char* sh[] = { "SINE", "TRI", "SAW UP", "SAW DN", "SQUARE", "RANDOM" };
        for (int i = 0; i < 6; ++i)
        {
            auto* ch = chip ({ 122 + (i % 3) * 62, 140 + (i / 3) * 28, 56, 22 }, sh[i], col::orange);
            ch->on = [this, i] { return (int) ctx.get ("lfo2Shape") == i; }; ch->click = [this, i] { ctx.set ("lfo2Shape", i); };
            ctx.tip (*ch, "LFO 2 shape. LFO 2 only does something when a matrix slot below uses it as a source.");
        }
        static const char* md[] = { "FREE", "SYNC", "RETRIG" };
        for (int i = 0; i < 3; ++i)
        {
            auto* ch = chip ({ 36 + i * 60, 250, 54, 16 }, md[i], col::yellow); ch->fh = 9.5f; ch->getProperties().set ("text", true);
            ch->on = [this, i] { return (int) ctx.get ("lfo2Mode") == i; }; ch->click = [this, i] { ctx.set ("lfo2Mode", i); };
            ctx.tip (*ch, "LFO 2 mode. FREE runs in Hz, SYNC locks to tempo divisions, RETRIG restarts it on every note.");
        }
        lfoVis = std::make_unique<Draw> ([this] (juce::Graphics& g, float W, float H) { drawLfo2 (g, W, H); }); lfoVis->setBounds (28, 282, 272, 72); addAndMakeVisible (*lfoVis);
        meVis = std::make_unique<Draw> ([this] (juce::Graphics& g, float W, float H) { drawMe (g, W, H); }); meVis->setBounds (338, 246, 302, 108); addAndMakeVisible (*meVis);
        ctx.tip (*meVis, "Mod envelope. A third envelope for every voice. It does nothing on its own: pick MOD ENV as a source in the matrix (pitch drops, FM that fades, filter swells).");
        // wheels
        wheels.add (new Wheel (ctx, 0, "PITCH")); wheels.add (new Wheel (ctx, 1, "MOD")); wheels.add (new Wheel (ctx, 2, "PRESS"));
        const char* wt[] = { "Pitch bend. Plus or minus 2 semitones. Springs back to the middle when you let go. Your MIDI keyboard's bend wheel moves it too.",
                             "Mod wheel. Your MIDI keyboard's mod wheel (CC 1) moves it too. It does nothing until a matrix slot uses MOD WHEEL as a source.",
                             "Aftertouch. Key pressure from a MIDI keyboard that sends it, or drag here to test. A matrix source." };
        for (int i = 0; i < 3; ++i) { wheels[i]->setBounds (678 + i * 84, 140, 70, 186); addAndMakeVisible (wheels[i]); ctx.tip (*wheels[i], wt[i]); }
        // quick routes
        struct Q { const char* name; int s, d; double a; };
        static const Q qr[] = { { "Vibrato on the wheel", 7, 1, 0.04 }, { "Wheel opens the filter", 7, 6, 0.5 }, { "Velocity brightens", 6, 6, 0.35 }, { "Mod env pitch drop", 5, 1, 0.5 },
                                { "FM fades with mod env", 5, 8, 0.6 }, { "LFO 2 wobbles FM", 2, 8, 0.35 }, { "Aftertouch growl", 9, 8, 0.5 }, { "Random pan per note", 10, 14, 0.6 } };
        for (int i = 0; i < 8; ++i)
        {
            const Q q = qr[i];
            auto* ch = chip ({ 940 + (i % 2) * 209, 136 + (i / 2) * 38, 201, 30 }, juce::String (q.name).toUpperCase(), col::pink); ch->fh = 9.5f;
            ch->click = [this, q]
            {
                int j = 1; for (; j <= 8; ++j) if (ctx.get (slot (j, 's')) == 0 || ctx.get (slot (j, 'd')) == 0) break;
                if (j > 8) { ctx.toast ("All 8 slots are in use: clear one first"); return; }
                ctx.set (slot (j, 's'), q.s); ctx.set (slot (j, 'd'), q.d); ctx.set (slot (j, 'a'), q.a);
                ctx.toast ("Slot " + juce::String (j) + ": " + srcNames()[q.s] + " to " + dstNames()[q.d]);
            };
            ctx.tip (*ch, juce::String (q.name) + ". Fills the next free matrix slot: " + srcNames()[q.s] + " to " + dstNames()[q.d] + ". Change it below afterwards.");
        }
        auto* clr = chip ({ 940, 312, 410, 26 }, "CLEAR ALL SLOTS", col::rose);
        clr->click = [this] { for (int j = 1; j <= 8; ++j) { ctx.set (slot (j, 's'), 0); ctx.set (slot (j, 'd'), 0); ctx.set (slot (j, 'a'), 0); } ctx.toast ("Matrix cleared"); };
        // matrix rows
        for (int j = 1; j <= 8; ++j)
        {
            const int cc = (j - 1) >> 2, rr = (j - 1) & 3, x = 34 + cc * 670, y = 420 + rr * 64;
            auto* sC = chip ({ x + 30, y + 8, 160, 26 }, {}, col::orange); sC->fh = 9.f;
            sC->text = [this, j] { return juce::String (srcNames()[juce::jlimit (0, 10, (int) ctx.get (slot (j, 's')))]) + juce::String::fromUTF8 (" \xE2\x96\xBE"); };
            sC->on = [this, j] { return ctx.get (slot (j, 's')) > 0; };
            sC->click = [this, j, sC] { menu (sC, srcNames(), 11, (int) ctx.get (slot (j, 's')), [this, j] (int v) { ctx.set (slot (j, 's'), v); }); };
            auto* dC = chip ({ x + 226, y + 8, 160, 26 }, {}, col::pink); dC->fh = 9.f;
            dC->text = [this, j] { return juce::String (dstNames()[juce::jlimit (0, 16, (int) ctx.get (slot (j, 'd')))]) + juce::String::fromUTF8 (" \xE2\x96\xBE"); };
            dC->on = [this, j] { return ctx.get (slot (j, 'd')) > 0; };
            dC->click = [this, j, dC] { menu (dC, dstNames(), 17, (int) ctx.get (slot (j, 'd')), [this, j] (int v) { ctx.set (slot (j, 'd'), v); }); };
            ctx.tip (*sC, "Source " + juce::String (j) + ". What moves the destination."); ctx.tip (*dC, "Destination " + juce::String (j) + ". What gets moved.");
        }
    }
    static const char* slot (int j, char t) { static char buf[8][3][4]; char* b = buf[j - 1][t == 's' ? 0 : t == 'd' ? 1 : 2]; b[0] = 'm'; b[1] = (char) ('0' + j); b[2] = t; b[3] = 0; return b; }
    void poll() { for (auto* c : chipsList) c->poll(); lfoVis->repaint(); meVis->repaint(); for (auto* w : wheels) w->repaint(); }

    PageCtx ctx;
private:
    struct Draw : juce::Component { std::function<void (juce::Graphics&, float, float)> f; explicit Draw (std::function<void (juce::Graphics&, float, float)> fn) : f (std::move (fn)) {} void paint (juce::Graphics& g) override { darkBox (g, getLocalBounds().toFloat()); f (g, (float) getWidth(), (float) getHeight()); } };
    struct Wheel : juce::Component
    {
        PageCtx& ctx; int which; juce::String label; bool down = false;
        Wheel (PageCtx& c, int w, const char* l) : ctx (c), which (w), label (l) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
        std::atomic<float>& val() const { return which == 0 ? ctx.proc.perfBend : which == 1 ? ctx.proc.perfMw : ctx.proc.perfAt; }
        void paint (juce::Graphics& g) override
        {
            const float v = val().load(); const bool bi = which == 0; const float n = bi ? (v + 1) / 2 : v; const float H = 150, bx = 12;
            juce::Rectangle<float> box (bx, 0, 46, H); g.setGradientFill (juce::ColourGradient (juce::Colour (0xff08070a), 0, 0, juce::Colour (0xff141218), 0, H, false)); g.fillRoundedRectangle (box, 8);
            const float yy = 4 + (H - 30) * (1 - n), mid = bi ? (H - 30) / 2 + 15 : H - 4, top = std::min (mid, yy + 11), bot = std::max (mid, yy + 11);
            g.setColour (col::teal); g.fillRoundedRectangle (bx + 20, top, 6, std::max (0.f, bot - top), 3);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4752), 0, yy, juce::Colour (0xff24222a), 0, yy + 22, false)); g.fillRoundedRectangle (bx + 4, yy, 38, 22, 5);
            g.setColour (col::teal); g.setFont (bold (9.f)); g.drawText (label, 0, 158, getWidth(), 11, juce::Justification::centred, false);
            g.setColour (col::ice); g.setFont (bold (9.f));
            g.drawText (bi ? (v >= 0 ? "+" : "") + juce::String (v * 2, 2) + " st" : pct (v), 0, 172, getWidth(), 11, juce::Justification::centred, false);
        }
        void setFrom (const juce::MouseEvent& e) { const float n = juce::jlimit (0.f, 1.f, 1 - (e.position.y - 15) / 120.f); val() = which == 0 ? n * 2 - 1 : n; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override { setFrom (e); }
        void mouseDrag (const juce::MouseEvent& e) override { setFrom (e); }
        void mouseUp (const juce::MouseEvent&) override { if (which == 0) { val() = 0; repaint(); } }
    };
    std::unique_ptr<Draw> lfoVis, meVis; juce::OwnedArray<Wheel> wheels; std::vector<Chip*> chipsList; juce::OwnedArray<Chip> owned;
    Chip* chip (juce::Rectangle<int> r, const juce::String& t, juce::Colour c) { auto* ch = new Chip(); ch->text = [t] { return t; }; ch->c = c; ch->setBounds (r); owned.add (ch); chipsList.push_back (ch); addAndMakeVisible (ch); return ch; }
    void menu (juce::Component* at, const char* const* names, int n, int cur, std::function<void (int)> pick)
    {
        juce::PopupMenu m; for (int i = 0; i < n; ++i) m.addItem (i + 1, names[i], true, i == cur);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (at), [pick] (int r) { if (r > 0) pick (r - 1); });
    }
    void drawLfo2 (juce::Graphics& g, float W, float H)
    {
        g.setColour (juce::Colours::white.withAlpha (.08f)); g.drawLine (8, H / 2, W - 8, H / 2);
        const int sh = (int) ctx.get ("lfo2Shape"); juce::Path p; static const float rnd[] = { .6f, -.3f, .9f, -.8f, .2f, -.6f, .7f, -.1f };
        for (int x = 0; x <= 256; ++x)
        {
            const float t = std::fmod (x / 128.f, 1.f); float y;
            switch (sh) { case 0: y = std::sin (t * 6.283f); break; case 1: y = 1 - 4 * std::abs (std::fmod (t + .25f, 1.f) - .5f); break; case 2: y = 2 * t - 1; break; case 3: y = 1 - 2 * t; break; case 4: y = t < .5f ? 1.f : -1.f; break; default: y = rnd[(x / 32) % 8]; }
            const float px = 8 + (float) x * (W - 16) / 256, py = H / 2 - y * (H / 2 - 10); x ? p.lineTo (px, py) : p.startNewSubPath (px, py);
        }
        g.setColour (col::orange); g.strokePath (p, juce::PathStrokeType (1.6f));
    }
    void drawMe (juce::Graphics& g, float W, float H)
    {
        const double a = tms (ctx.get ("meA")), d = tms (ctx.get ("meD")), r = tms (ctx.get ("meR")), s = ctx.get ("meS");
        const double tot = a + d + r + 0.25 * (a + d + r + 0.2), sx = (W - 20) / tot; float x = 10; const float y0 = H - 12, y1 = 14, ys = y0 - (y0 - y1) * (float) s;
        juce::Path p; p.startNewSubPath (x, y0); x += (float) (a * sx); p.lineTo (x, y1);
        for (int i = 1; i <= 20; ++i) { const float t = i / 20.f; p.lineTo (x + (float) (d * sx) * t, ys + (y1 - ys) * std::exp (-4.6f * t)); }
        x += (float) (d * sx); const float xs = x + (float) (0.25 * (a + d + r + 0.2) * sx); p.lineTo (xs, ys);
        for (int i = 1; i <= 20; ++i) { const float t = i / 20.f; p.lineTo (xs + (float) (r * sx) * t, y0 + (ys - y0) * std::exp (-4.6f * t)); }
        g.setColour (col::purple); g.strokePath (p, juce::PathStrokeType (2.f));
        g.setColour (juce::Colour (0xffC9C2E4)); g.setFont (bold (8.f));
        g.drawText ("A " + fmtT (a) + "   D " + fmtT (d) + "   S " + pct (s) + "   R " + fmtT (r), 10, 2, (int) W - 20, 11, juce::Justification::left, false);
    }
    void paint (juce::Graphics& g) override
    {
        auto box = juce::Rectangle<float> (28, 236, 272, 34); g.setColour (juce::Colour (0xff07060a)); g.fillRoundedRectangle (box, 6);
        g.setColour (col::amber); g.setFont (bold (8.f)); g.drawText ("MODE", 36, 239, 60, 10, juce::Justification::left, false);
        for (int j = 1; j <= 8; ++j)
        {
            const int cc = (j - 1) >> 2, rr = (j - 1) & 3, x = 34 + cc * 670, y = 420 + rr * 64;
            g.setColour (col::lav); g.setFont (bold (13.f)); g.drawText (juce::String (j), x, y + 14, 22, 16, juce::Justification::left, false);
            g.setColour (juce::Colour (0xff9d93c0)); g.setFont (bold (8.f)); g.drawText ("SOURCE", x + 30, y - 6, 60, 10, juce::Justification::left, false); g.drawText ("DESTINATION", x + 226, y - 6, 90, 10, juce::Justification::left, false);
            g.setColour (col::lav); g.setFont (bold (14.f)); g.drawText (juce::String::fromUTF8 ("\xE2\x96\xB8"), x + 194, y + 12, 14, 17, juce::Justification::centred, false);
            const int s = (int) ctx.get (slot (j, 's')), d = (int) ctx.get (slot (j, 'd')); const double a = ctx.get (slot (j, 'a'));
            g.setFont (bold (9.5f));
            if (s > 0 && d > 0) { g.setColour (col::yellow); g.drawText ((a >= 0 ? "+" : "") + juce::String ((int) std::round (a * 100)) + "%", x + 492, y + 8, 50, 14, juce::Justification::left, false); g.setColour (juce::Colour (0xffC9C2E4)); g.drawText (juce::String ("of ") + dstUnits()[juce::jlimit (0, 16, d)], x + 532, y + 8, 120, 14, juce::Justification::left, false); }
            else { g.setColour (juce::Colour (0xff8a82a8)); g.drawFittedText ("pick a source and a destination", x + 492, y + 8, 150, 28, juce::Justification::topLeft, 2); }
        }
    }
};
}
