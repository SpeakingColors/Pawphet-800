// Live screens: oscillator scope, filter curve, envelopes, output meter. Ported from the approved mockup.
#pragma once
#include "Widgets.h"
#include "../PluginProcessor.h"

namespace pawphet::ui
{
inline void setReal (PawphetProcessor& p, const char* id, double v)
{
    if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) v));
}
inline void gesture (PawphetProcessor& p, const char* id, bool begin)
{
    if (auto* prm = p.apvts.getParameter (id)) { if (begin) prm->beginChangeGesture(); else prm->endChangeGesture(); }
}

struct ScreenBase : juce::Component
{
    void paintFrame (juce::Graphics& g, bool glass = true)
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff050608)); g.fillRoundedRectangle (r, 9);
        g.setColour (juce::Colour (0xff1c1a22)); g.drawRoundedRectangle (r.reduced (.5f), 9, 1.f);
        if (glass) { g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (.05f), 0, 7, juce::Colours::transparentWhite, 0, r.getHeight() * .5f, false)); g.fillRoundedRectangle (r.reduced (7), 5); }
    }
};

// ---------------- scope ----------------
class ScopeScreen : public ScreenBase
{
public:
    explicit ScopeScreen (PawphetProcessor& p) : proc (p) { setTip (*this, "Oscillator screen. Live output, locked to the note so it stands still. Silent: a flat line."); }
    void paint (juce::Graphics& g) override
    {
        paintFrame (g); g.saveState (); g.addTransform (juce::AffineTransform::translation (7, 7));
        const float W = 610, H = 256, top = 30, bot = 190, mid = (top + bot) / 2, amp = (bot - top) / 2 * .92f, x0 = 14, x1 = 596;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff04140f), 0, 0, juce::Colour (0xff020806), 0, H, false)); g.fillRoundedRectangle (0, 0, W, H, 5);
        g.setColour (juce::Colour (0x1402EBBA));
        for (int i = 0; i <= 8; ++i) g.drawVerticalLine ((int) (x0 + (x1 - x0) * i / 8), top, bot);
        for (int i = 0; i <= 4; ++i) g.drawHorizontalLine ((int) (top + (bot - top) * i / 4), x0, x1);
        g.setColour (juce::Colour (0x4002EBBA)); g.drawHorizontalLine ((int) mid, x0, x1);
        // trigger on a rising zero crossing, show about 2.5 cycles of the played note
        const int size = PawphetProcessor::scopeSize, w = proc.scopeWrite.load();
        const double hz = juce::jlimit (30.0, 4000.0, (double) proc.scopeHz.load());
        const int win = juce::jlimit (96, 3000, (int) (2.5 * proc.sampleRate.load() / hz)), n = (int) (x1 - x0);
        int start = (w - win * 2 + size) & (size - 1);
        for (int i = 0; i < win; ++i) { const int a = (start + i) & (size - 1), b = (a + 1) & (size - 1); if (proc.scopeBuf[a] <= 0 && proc.scopeBuf[b] > 0) { start = a; break; } }
        float mx = 0.05f; for (int i = 0; i < win; ++i) mx = std::max (mx, std::abs (proc.scopeBuf[(start + i) & (size - 1)]));
        const float sc = mx > 0.06f ? 1.f / std::max (mx, 0.6f) : 1.f;
        juce::Path pth;
        for (int i = 0; i < n; ++i)
        {
            const float v = proc.scopeBuf[(start + (int) ((double) i / n * win)) & (size - 1)] * sc * .9f, y = mid - juce::jlimit (-1.f, 1.f, v) * amp;
            if (i == 0) pth.startNewSubPath (x0, y); else pth.lineTo (x0 + (float) i, y);
        }
        g.setColour (juce::Colour (0x3302EBBA)); g.strokePath (pth, juce::PathStrokeType (5.f));
        g.setColour (juce::Colour (0xff6ffff0)); g.strokePath (pth, juce::PathStrokeType (1.6f));
        g.setColour (col::teal); g.setFont (bold (9.f)); g.drawText (juce::String (hz, 1) + " Hz", (int) x1 - 120, 8, 120, 12, juce::Justification::right, false);
        g.drawText ("VOICES", 14, 200, 60, 12, juce::Justification::left, false);
        const int act = proc.activeVoices.load();
        for (int i = 0; i < 32; ++i)
        {
            const bool on = i < std::min (32, act); g.setColour (on ? col::teal : juce::Colour (0xff0d1c18));
            g.fillRoundedRectangle (14.f + (float) i * 8.f, 216.f, 6.f, 8.f, 1.5f);
        }
        g.setColour (col::ice); g.drawText (juce::String (act) + " / " + juce::String (polyNow()), 14 + 32 * 8 + 6, 214, 90, 12, juce::Justification::left, false);
        g.restoreState();
    }
    int polyNow() const { return (int) proc.getParamEngineValue ("poly"); }
private:
    PawphetProcessor& proc;
};

// ---------------- filter curve ----------------
class FilterScreen : public ScreenBase
{
public:
    explicit FilterScreen (PawphetProcessor& p) : proc (p) { setTip (*this, "Filter curve. Drag left and right for cutoff, up and down for resonance."); setMouseCursor (juce::MouseCursor::CrosshairCursor); }
    void paint (juce::Graphics& g) override
    {
        paintFrame (g); g.saveState(); g.addTransform (juce::AffineTransform::translation (7, 7));
        const float W = 320, H = 112, l = 26, t = 8, r = W - 8, b = H - 18; const double dbMin = -48, dbMax = 18;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff14050d), 0, 0, juce::Colour (0xff050205), 0, H, false)); g.fillRoundedRectangle (0, 0, W, H, 5);
        auto fx = [&] (double f) { return (float) (l + (r - l) * std::log10 (f / 20) / 3); };
        auto fy = [&] (double d) { return (float) (t + (b - t) * (dbMax - d) / (dbMax - dbMin)); };
        g.setColour (juce::Colour (0x1aFF1383));
        for (double f : { 50., 100., 200., 500., 1000., 2000., 5000., 10000. }) g.drawVerticalLine ((int) fx (f), t, b);
        g.setFont (juce::FontOptions (7.5f, juce::Font::bold));
        for (int d : { 12, 0, -12, -24, -36, -48 })
        {
            g.setColour (d == 0 ? juce::Colour (0x4dFF7BB1) : juce::Colour (0x1aFF1383)); g.drawHorizontalLine ((int) fy (d), l, r);
            g.setColour (col::rose.withAlpha (.85f)); g.drawText ((d > 0 ? "+" : "") + juce::String (d), 0, (int) fy (d) - 5, 24, 10, juce::Justification::right, false);
        }
        g.setColour (col::yellow);
        g.drawText ("100", (int) fx (100) - 10, (int) H - 12, 20, 10, juce::Justification::centred, false); g.drawText ("1k", (int) fx (1000) - 10, (int) H - 12, 20, 10, juce::Justification::centred, false); g.drawText ("10k", (int) fx (10000) - 10, (int) H - 12, 20, 10, juce::Justification::centred, false);
        const double cut = proc.getParamEngineValue ("cutoff"), res = proc.getParamEngineValue ("res");
        const double fc0 = 20 * std::pow (1000.0, cut), k = 4.05 * std::pow (res, 1.15), comp = 1 + k * 0.42;
        juce::Path line;
        for (int i = 0; i <= 300; ++i)
        {
            const double f = 20 * std::pow (1000.0, i / 300.0), w = f / fc0; double re = 1, im = 0;
            for (int p = 0; p < 4; ++p) { const double nr = re - im * w, ni = im + re * w; re = nr; im = ni; }
            re += k; const double d = juce::jlimit (dbMin, dbMax, 20 * std::log10 (comp / std::hypot (re, im)));
            if (i == 0) line.startNewSubPath (fx (f), fy (d)); else line.lineTo (fx (f), fy (d));
        }
        juce::Path fill (line); fill.lineTo (r, b); fill.lineTo (l, b); fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x61FF1383), 0, t, juce::Colour (0x00FF1383), 0, b, false)); g.fillPath (fill);
        g.setColour (juce::Colour (0x40FF5aa5)); g.strokePath (line, juce::PathStrokeType (6.f));
        g.setColour (juce::Colour (0xffff5aa5)); g.strokePath (line, juce::PathStrokeType (2.f));
        g.setColour (juce::Colour (0xffffd9ea)); g.strokePath (line, juce::PathStrokeType (.8f));
        const float xc = fx (std::min (20000.0, fc0));
        g.setColour (col::yellow.withAlpha (.6f)); for (float y = t; y < b; y += 6) g.drawVerticalLine ((int) xc, y, std::min (b, y + 3));
        g.setColour (col::yellow); g.setFont (bold (9.f));
        if (xc > 130) g.drawText (fmtHz (fc0), (int) xc - 85, (int) fy (-34) - 8, 80, 12, juce::Justification::right, false); else g.drawText (fmtHz (fc0), (int) xc + 5, (int) fy (-34) - 8, 80, 12, juce::Justification::left, false);
        g.setColour (col::rose); g.drawText ("24 dB/oct LADDER", xc > 130 ? (int) l + 6 : (int) r - 92, (int) b - 16, 100, 12, juce::Justification::left, false);
        const double yp = juce::jlimit (dbMin, dbMax, 20 * std::log10 (comp / std::abs (1 + k)));
        g.setColour (juce::Colour (0xfffff3a0)); g.fillEllipse (xc - 3.5f, juce::jlimit (t + 3.f, b - 3.f, fy (yp)) - 3.5f, 7, 7);
        g.restoreState();
    }
    void mouseDown (const juce::MouseEvent& e) override { sc = proc.getParamEngineValue ("cutoff"); sr = proc.getParamEngineValue ("res"); gesture (proc, "cutoff", true); gesture (proc, "res", true); (void) e; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        setReal (proc, "cutoff", juce::jlimit (0.0, 1.0, sc + e.getDistanceFromDragStartX() / 286.0));
        setReal (proc, "res", juce::jlimit (0.0, 1.0, sr - e.getDistanceFromDragStartY() / 120.0));
    }
    void mouseUp (const juce::MouseEvent&) override { gesture (proc, "cutoff", false); gesture (proc, "res", false); }
private:
    PawphetProcessor& proc; double sc = 0, sr = 0;
};

// ---------------- envelopes ----------------
class EnvScreen : public ScreenBase
{
public:
    explicit EnvScreen (PawphetProcessor& p) : proc (p)
    { setTip (*this, "Envelopes. Tap FILTER ENV or AMP ENV to pick one, then drag its corners: attack peak (sideways), decay and sustain point (both ways), release end (sideways)."); setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    struct Geo { double x0, x1, x2, x3, x4, Su; };
    Geo geo (const juce::String& p) const
    {
        auto sc = [] (double t) { return std::log10 (1 + t * 1000) / 4; };
        const double A = tms (proc.getParamEngineValue ((p + "A").toRawUTF8())), D = tms (proc.getParamEngineValue ((p + "D").toRawUTF8())), R = tms (proc.getParamEngineValue ((p + "R").toRawUTF8()));
        const double x0 = 10, x1 = x0 + sc (A) * 95, x2 = x1 + sc (D) * 95, x3 = x2 + 40, x4 = x3 + sc (R) * 95;
        return { x0, x1, x2, x3, x4, proc.getParamEngineValue ((p + "S").toRawUTF8()) };
    }
    void paint (juce::Graphics& g) override
    {
        paintFrame (g); g.saveState(); g.addTransform (juce::AffineTransform::translation (7, 7));
        const float W = 320, H = 70, t = 22, b = 62;
        g.setColour (juce::Colour (0xff07050b)); g.fillRoundedRectangle (0, 0, W, H, 5);
        g.setColour (juce::Colour (0x14CD92FE)); for (int i = 1; i < 8; ++i) g.drawVerticalLine ((int) (i * W / 8), t, b);
        struct E { const char* p; juce::Colour c; const char* lab; float lx; };
        for (const E& e : { E { "f", col::amber, "FILTER ENV", W - 150 }, E { "a", col::lav, "AMP ENV", W - 78 } })
        {
            const auto q = geo (e.p); const bool sel = sel_ == e.p; juce::Path pth; pth.startNewSubPath ((float) q.x0, b);
            for (int i = 1; i <= 24; ++i) { const double u = i / 24.0; pth.lineTo ((float) (q.x0 + (q.x1 - q.x0) * u), (float) (b - (b - t) * (1 - std::exp (-u * 3.2)) / (1 - std::exp (-3.2)))); }
            for (int i = 1; i <= 24; ++i) { const double u = i / 24.0; pth.lineTo ((float) (q.x1 + (q.x2 - q.x1) * u), (float) (b - (b - t) * (q.Su + (1 - q.Su) * std::exp (-u * 4)))); }
            pth.lineTo ((float) q.x3, (float) (b - (b - t) * q.Su));
            for (int i = 1; i <= 24; ++i) { const double u = i / 24.0; pth.lineTo ((float) (q.x3 + (q.x4 - q.x3) * u), (float) (b - (b - t) * q.Su * std::exp (-u * 4.5))); }
            if (sel) { g.setColour (e.c.withAlpha (.3f)); g.strokePath (pth, juce::PathStrokeType (5.f)); }
            g.setColour (e.c.withAlpha (sel ? 1.f : .55f)); g.strokePath (pth, juce::PathStrokeType (sel ? 1.9f : 1.3f));
            pth.lineTo ((float) q.x4, b); pth.closeSubPath(); g.setColour (e.c.withAlpha (sel ? .125f : .05f)); g.fillPath (pth);
            if (sel) { g.setColour (juce::Colours::white); for (auto pt : { std::pair<double, double> { q.x1, t }, { q.x2, b - (b - t) * q.Su }, { q.x4, b } }) g.fillEllipse ((float) pt.first - 3.2f, (float) pt.second - 3.2f, 6.4f, 6.4f); }
            g.setColour (e.c.withAlpha (sel ? 1.f : .6f)); g.setFont (bold (8.5f)); g.drawText (e.lab, (int) e.lx, 4, 80, 11, juce::Justification::left, false);
        }
        g.restoreState();
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const double x = e.position.x - 7, y = e.position.y - 7;
        if (y < 16) { sel_ = x > 320 - 90 ? "a" : "f"; repaint(); return; }
        const auto q = geo (sel_); const double t = 22, b = 62;
        struct Pt { const char* n; double x, y; }; Pt pts[] = { { "A", q.x1, t }, { "D", q.x2, b - (b - t) * q.Su }, { "R", q.x4, b } };
        double bd = 1e9; for (auto& p : pts) { const double d = std::hypot (p.x - x, p.y - y); if (d < bd) { bd = d; pt = p.n; } }
        dragging = true; for (const char* s : { "A", "D", "S", "R" }) gesture (proc, (sel_ + s).toRawUTF8(), true);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        const double x = e.position.x - 7, y = e.position.y - 7; const auto q = geo (sel_); const double t = 22, b = 62;
        auto toT = [] (double w) { const double xx = juce::jlimit (0.0, 95.0, w) / 95.0; return (std::pow (10.0, xx * 4) - 1) / 1000; };
        auto toN = [] (double s) { return juce::jlimit (0.0, 1.0, std::pow (std::log10 (std::max (0.001, s) / 0.001) / 4, 1 / 0.6)); };
        if (pt == "A") setReal (proc, (sel_ + "A").toRawUTF8(), toN (toT (x - q.x0)));
        if (pt == "D") { setReal (proc, (sel_ + "D").toRawUTF8(), toN (toT (x - q.x1))); setReal (proc, (sel_ + "S").toRawUTF8(), juce::jlimit (0.0, 1.0, (b - y) / (b - t))); }
        if (pt == "R") setReal (proc, (sel_ + "R").toRawUTF8(), toN (toT (x - q.x3)));
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override { if (dragging) for (const char* s : { "A", "D", "S", "R" }) gesture (proc, (sel_ + s).toRawUTF8(), false); dragging = false; }
private:
    PawphetProcessor& proc; juce::String sel_ { "f" }, pt; bool dragging = false;
};

// ---------------- output meter ----------------
class MeterPanel : public juce::Component
{
public:
    explicit MeterPanel (PawphetProcessor& p) : proc (p) { setTip (*this, "Output meter in dB. Pink lights show clipping. Click to reset the clip lights and the max readout."); }
    void tick (double dt)
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const float pl = proc.meterPkL.exchange (0), pr = proc.meterPkR.exchange (0);
        const double dl = pl > 1e-6f ? 20 * std::log10 (pl) : -90, dr = pr > 1e-6f ? 20 * std::log10 (pr) : -90;
        l = std::max (dl, l - dt * 24); r = std::max (dr, r - dt * 24);
        if (dl > hl) { hl = dl; thl = now; } if (dr > hr) { hr = dr; thr = now; }
        if (now - thl > 1200) hl -= dt * 14; if (now - thr > 1200) hr -= dt * 14;
        mx = std::max ({ mx - dt * 3, dl, dr });
        if (proc.meterClipL.exchange (false)) cl = now; if (proc.meterClipR.exchange (false)) cr = now;
        repaint();
    }
    void mouseDown (const juce::MouseEvent&) override { cl = cr = 0; mx = -90; }
    void paint (juce::Graphics& g) override
    {
        const float MT = 20, MB = 440; const double now = juce::Time::getMillisecondCounterHiRes();
        auto my = [&] (double d) { return (float) (MT + (MB - MT) * (0 - juce::jlimit (-60.0, 0.0, d)) / 60.0); };
        g.setFont (juce::FontOptions (8.f, juce::Font::bold));
        for (int d : { 0, -3, -6, -9, -12, -18, -24, -36, -48, -60 })
        {
            g.setColour (d >= -3 ? col::pink : d >= -6 ? col::lav : col::blue); g.drawText (d == 0 ? " 0" : juce::String (d), 0, (int) my (d) - 5, 25, 10, juce::Justification::right, false);
            g.setColour (juce::Colours::white.withAlpha (.25f)); g.drawHorizontalLine ((int) my (d), 27, 30);
        }
        g.setColour (col::magenta); g.setFont (bold (7.f)); g.drawText ("CLIP", 0, (int) MT - 15, 25, 9, juce::Justification::right, false);
        struct Ch { float x; double lv, pk, ct; };
        for (const Ch& c : { Ch { 32, l, hl, cl }, Ch { 46, r, hr, cr } })
        {
            g.setColour (juce::Colour (0xff050407)); g.fillRect (c.x, MT, 11.f, MB - MT);
            const float top = my (std::min (c.lv, 0.0));
            for (float yy = MB - 4; yy >= top; yy -= 4) { const double d = -60.0 * (yy - MT) / (MB - MT) * -1 - 0; const double db = -60.0 * (yy - MT) / (MB - MT); (void) d;
                g.setColour (db > -3 ? col::pink : db > -9 ? col::lav : col::purple.interpolatedWith (col::blue, (float) juce::jlimit (0.0, 1.0, (db + 60) / 50))); g.fillRect (c.x + 1, yy, 9.f, 3.f); }
            if (c.pk > -60) { g.setColour (c.pk > -3 ? col::rose : c.pk > -6 ? col::lav : col::blue); g.fillRect (c.x + 1, my (std::min (c.pk, 0.0)), 9.f, 2.f); }
            const bool on = now - c.ct < 2000 && c.ct > 0;
            if (on) { g.setColour (col::magenta.withAlpha (.35f)); g.fillRoundedRectangle (c.x - 3, MT - 15, 17, 14, 4); }
            g.setColour (on ? juce::Colour (0xffff4fe0) : juce::Colour (0xff2a0a24)); g.fillRoundedRectangle (c.x, MT - 12, 11, 8, 2);
        }
        g.setColour (col::ice); g.setFont (bold (8.f)); g.drawText ("L    R", 0, (int) MB + 4, 88, 11, juce::Justification::centred, false);
        const double v = mx; g.setColour (v > 0 ? juce::Colour (0xffff4fe0) : v > -3 ? col::rose : v > -6 ? col::lav : col::blue); g.setFont (juce::FontOptions (10.f, juce::Font::bold));
        g.drawText (v < -59 ? juce::String ("-inf dB") : sgn (std::round (v * 10) / 10, " dB", 1), 0, 470, getWidth(), 12, juce::Justification::centred, false);
    }
private:
    PawphetProcessor& proc; double l = -90, r = -90, hl = -90, hr = -90, thl = 0, thr = 0, cl = 0, cr = 0, mx = -90;
};
}
