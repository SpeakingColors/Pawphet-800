// Native widgets for the Pawphet-800 editor. All coordinates are design space (1600 x 720).
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Layout.h"

namespace pawphet::ui
{
namespace col
{
    const juce::Colour pink { 0xffFF1383 }, orange { 0xffFF9000 }, purple { 0xffA43DFF }, teal { 0xff02EBBA }, yellow { 0xffFEE400 },
        lav { 0xffCD92FE }, amber { 0xffFFA600 }, blue { 0xff6CC9F5 }, rose { 0xffFF7BB1 }, ice { 0xffBDF9EB }, magenta { 0xffFF27D6 };
}
inline juce::Colour hex (const char* s) { return juce::Colour::fromString (juce::String ("ff") + (s + 1)); }
inline juce::Font bold (float h) { return juce::FontOptions (h, juce::Font::bold); }

inline double tms (double x) { return 0.001 * std::pow (10000.0, std::pow (std::max (0.0, x), 0.6)); }
inline juce::String fmtT (double s) { return s < 1 ? juce::String ((int) std::round (s * 1000)) + " ms" : juce::String (s, s < 10 ? 2 : 1) + " s"; }
inline juce::String fmtHz (double f) { return f < 1000 ? juce::String ((int) std::round (f)) + " Hz" : juce::String (f / 1000, 2) + " kHz"; }
inline juce::String pct (double v) { return juce::String ((int) std::round (v * 100)) + "%"; }
inline juce::String sgn (double v, const juce::String& u, int dec = 0) { return (v > 0 ? "+" : "") + juce::String (v, dec) + u; }

inline juce::String fmtValue (const juce::String& id, double v, int lfoMode)
{
    static const char* divs[] = { "1 bar", "1/2", "1/4", "1/8", "1/16", "1/32" };
    static const char* feet[] = { "32'", "16'", "8'", "4'", "2'" };
    if (id == "lfoRate") return lfoMode == 1 ? juce::String (divs[std::min (5, (int) std::floor (v * 6))]) : juce::String (0.05 * std::pow (600.0, v), 2) + " Hz";
    if (id == "glide") return v < 0.001 ? "off" : fmtT (0.002 + 2.5 * v * v);
    if (id == "drift") return juce::String (v * 6, 1) + " ct";
    if (id == "uniVoices") return juce::String ((int) std::round (v));
    if (id == "uniDetune") return juce::String::fromUTF8 ("\xC2\xB1") + juce::String ((int) std::round (v * 50)) + " ct";
    if (id == "layers") return v <= 1.5 ? "off" : juce::String ((int) std::round (v)) + " osc";
    if (id == "aFreq" || id == "bFreq") return sgn (std::round (v), " st");
    if (id == "aOct" || id == "bOct") return feet[juce::jlimit (0, 4, (int) std::round (v) + 2)];
    if (id == "aFine" || id == "bFine") return sgn (std::round (v * 100), " ct");
    if (id == "cutoff") return fmtHz (20 * std::pow (1000.0, v));
    if (id == "envAmt") return sgn (std::round (v * 100), "%");
    if (id == "kbd") return v < 0.02 ? "OFF" : v > 0.98 ? "FULL" : std::abs (v - 0.5) < 0.02 ? "HALF" : pct (v);
    if (id == "fA" || id == "fD" || id == "fR" || id == "aA" || id == "aD") return fmtT (tms (v));
    if (id == "aR") return fmtT (std::max (0.003, tms (v)));
    if (id == "lfo2Rate") return lfoMode == 1 ? juce::String (divs[std::min (5, (int) std::floor (v * 6))]) : juce::String (0.05 * std::pow (600.0, v), 2) + " Hz";
    if (id == "meA" || id == "meD" || id == "meR") return fmtT (tms (v));
    if (id.length() == 3 && id[0] == 'm' && id[2] == 'a') return (v >= 0 ? "+" : "") + juce::String ((int) std::round (v * 100)) + "%";
    if (id == "opPr" || id == "opGn") return juce::String ((int) std::round (v));
    if (id == "choRate") return juce::String (0.1 * std::pow (30.0, v), 2) + " Hz";
    if (id == "dlyTone") return fmtHz (1500 * std::pow (8.0, v));
    if (id == "dlyShift" || id == "revShift" || id == "revShift2") return sgn (std::round (v), " st");
    if (id == "revDecay") return juce::String (0.3 + 9.7 * v * v, 1) + " s";
    if (id == "revSize" || id == "lexBass") return juce::String (v, 2) + "x";
    if (id == "revPre") return juce::String ((int) std::round (v)) + " ms";
    if (id == "dlyMs") return v < 1000 ? juce::String ((int) std::round (v)) + " ms" : juce::String (v / 1000, 2) + " s";
    if (id == "revDamp" || id == "lexXover") return fmtHz (v);
    if (id == "revHp") return v <= 20.5 ? "OFF" : fmtHz (v);
    if (id == "revLp") return v >= 19999 ? "OFF" : fmtHz (v);
    if (id == "revColor") return (v >= 0 ? "+" : "") + juce::String ((int) std::round (v * 100)) + "%";
    if (id == "dmOut") return (v >= 0 ? "+" : "") + juce::String (v, 1) + " dB";
    if (id == "volume") { if (v < 0.01) return "-inf"; const double d = 20 * std::log10 (pawphet::dsp::masterGain (v)); return sgn (std::round (d * 10) / 10, " dB", 1); }
    return pct (v);
}

// ---- base: anything with a hover tip stores it as a component property ----
inline void setTip (juce::Component& c, const juce::String& t) { c.getProperties().set ("tip", t); }

// ---- Knob ----
class Knob : public juce::Component
{
public:
    Knob (juce::RangedAudioParameter& p, const layout::Knob& d, std::function<int()> lfoModeGetter)
        : param (p), def (d), lfoMode (std::move (lfoModeGetter)),
          att (p, [this] (float v) { value = v; repaint(); })
    {
        const int s = d.size;
        lyRel = d.ly >= 0 ? d.ly - 2 - ((int) d.y - s / 2 - 10) : s + 18;
        setBounds ((int) d.x - s / 2 - 14, (int) d.y - s / 2 - 10, s + 28, std::max (s + 20 + 26, lyRel + 26));
        setTip (*this, juce::String (d.tip) + "\nDrag up or down, Shift for fine, double click to reset.");
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        att.sendInitialUpdate();
    }
    float norm() const { return (float) juce::jlimit (0.0, 1.0, (value - def.mn) / (def.mx - def.mn)); }
    double toValue (double n) const { double v = def.mn + n * (def.mx - def.mn); return def.isInt ? std::round (v) : v; }

    void paint (juce::Graphics& g) override
    {
        const float s = (float) def.size, W = s + 28, H = s + 20, cx = W / 2, cy = H / 2 + 1, R = s / 2;
        const auto c = hex (def.col); const float a0 = juce::MathConstants<float>::pi * 0.75f, a1 = juce::MathConstants<float>::pi * 2.25f, ang = a0 + (a1 - a0) * norm();
        for (int i = 0; i <= 10; ++i)
        {
            const float a = a0 + (a1 - a0) * i / 10, r2 = R + (i % 5 == 0 ? 9.f : 7.5f);
            g.setColour (juce::Colours::white.withAlpha (i % 5 == 0 ? .55f : .25f));
            g.drawLine (cx + std::cos (a) * (R + 5), cy + std::sin (a) * (R + 5), cx + std::cos (a) * r2, cy + std::sin (a) * r2, i % 5 == 0 ? 1.4f : 1.f);
        }
        juce::Path arc; const float mid = (a0 + a1) / 2;
        const float s0 = def.bi ? std::min (mid, ang) : a0, s1 = def.bi ? std::max (mid, ang) : ang;
        if (s1 - s0 > 0.001f) arc.addCentredArc (cx, cy, R + 3, R + 3, 0, s0 + juce::MathConstants<float>::halfPi, s1 + juce::MathConstants<float>::halfPi, true);
        g.setColour (c.withAlpha (.25f)); g.strokePath (arc, juce::PathStrokeType (5.f));
        g.setColour (c); g.strokePath (arc, juce::PathStrokeType (2.2f));
        g.setColour (juce::Colours::black.withAlpha (.7f)); g.fillEllipse (cx - R * .98f + 1.5f, cy - R * .98f + 4, R * 1.96f, R * 1.96f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3d3b42), cx, cy - R, juce::Colour (0xff060507), cx, cy + R, false)); g.fillEllipse (cx - R, cy - R, 2 * R, 2 * R);
        const float rc = R * .66f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd9d8de), cx - rc * .5f, cy - rc * .6f, juce::Colour (0xff5c5b62), cx + rc * .6f, cy + rc * .7f, false)); g.fillEllipse (cx - rc, cy - rc, 2 * rc, 2 * rc);
        g.setColour (juce::Colours::black.withAlpha (.6f)); g.drawEllipse (cx - rc, cy - rc, 2 * rc, 2 * rc, 1.f);
        const float lw = std::max (2.f, R * .11f);
        g.setColour (c.withAlpha (.3f)); g.drawLine (cx + std::cos (ang) * R * .38f, cy + std::sin (ang) * R * .38f, cx + std::cos (ang) * R * .95f, cy + std::sin (ang) * R * .95f, lw + 3);
        juce::Path line; line.startNewSubPath (cx + std::cos (ang) * R * .38f, cy + std::sin (ang) * R * .38f); line.lineTo (cx + std::cos (ang) * R * .95f, cy + std::sin (ang) * R * .95f);
        g.setColour (c); g.strokePath (line, juce::PathStrokeType (lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (c); g.setFont (bold (8.5f)); g.drawText (def.label, 0, lyRel, (int) W, 11, juce::Justification::centred, false);
        g.setColour (col::ice); g.setFont (juce::FontOptions (9.f, juce::Font::bold)); g.drawText (fmtValue (def.id, value, lfoMode()), 0, lyRel + 11, (int) W, 11, juce::Justification::centred, false);
    }
    void mouseDown (const juce::MouseEvent& e) override { startNorm = norm(); att.beginGesture(); e.source.enableUnboundedMouseMovement (true); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float sc = e.mods.isShiftDown() ? 0.2f : 1.f;
        att.setValueAsPartOfGesture ((float) toValue (juce::jlimit (0.f, 1.f, startNorm - e.getDistanceFromDragStartY() / 220.f * sc)));
    }
    void mouseUp (const juce::MouseEvent& e) override { att.endGesture(); e.source.enableUnboundedMouseMovement (false); }
    void mouseDoubleClick (const juce::MouseEvent&) override { att.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue())); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const double step = def.isInt ? 1.0 / (def.mx - def.mn) : 0.01; const double dir = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0;
        if (dir != 0) att.setValueAsCompleteGesture ((float) toValue (juce::jlimit (0.0, 1.0, (double) norm() + dir * step)));
    }
    void refreshText() { repaint(); }
private:
    juce::RangedAudioParameter& param; const layout::Knob& def; std::function<int()> lfoMode;
    float value = 0, startNorm = 0; int lyRel = 0; juce::ParameterAttachment att;
};

// ---- LED button bound to a bool parameter (or a custom getter/toggle) ----
class LedButton : public juce::Component
{
public:
    LedButton (const layout::Btn& d, std::function<bool()> g, std::function<void()> t) : def (d), get (std::move (g)), toggle (std::move (t))
    {
        setBounds (d.x - 23, d.y, 46, 34); setTip (*this, d.tip); setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void poll() { const bool n = get(); if (n != last) { last = n; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        const auto c = hex (def.col); const bool on = get(); last = on; const float cx = 23.f, cy = 8.f;
        if (on) { g.setColour (c.withAlpha (.25f)); g.fillEllipse (cx - 11, cy - 11, 22, 22); }
        g.setGradientFill (on ? juce::ColourGradient (juce::Colours::white, cx - 2, cy - 2, c, cx + 4, cy + 4, true) : juce::ColourGradient (juce::Colour (0xff2a1a22), cx, cy, juce::Colour (0xff160b11), cx, cy + 6, false));
        g.fillEllipse (cx - 5.f, cy - 5.f, 10.f, 10.f);
        g.setColour (juce::Colours::black.withAlpha (.8f)); g.drawEllipse (cx - 5.f, cy - 5.f, 10.f, 10.f, 1.f);
        g.setColour (juce::Colour (0xff1c1a20)); g.fillRoundedRectangle (cx - 10.f, 18.f, 20.f, 5.f, 2.f);
        g.setColour (c); g.setFont (bold (8.5f)); g.drawText (def.label, 0, 23, 46, 11, juce::Justification::centred, false);
    }
    void mouseUp (const juce::MouseEvent& e) override { if (contains (e.getPosition()) && ! e.mouseWasDraggedSinceMouseDown()) { toggle(); repaint(); } }
private:
    const layout::Btn& def; std::function<bool()> get; std::function<void()> toggle; bool last = false;
};

// ---- Cell: small text button with a selected state ----
class Cell : public juce::Component
{
public:
    std::function<bool()> isOn; std::function<juce::String()> text; std::function<void()> onClick; juce::Colour onCol { col::pink }, offCol { col::ice };
    float fontH = 8.f; bool plate = true; juce::Justification just { juce::Justification::centred };
    void poll() { const auto t = text ? text() : juce::String(); const bool o = isOn ? isOn() : false; if (t != lastT || o != lastO) { lastT = t; lastO = o; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        const bool on = isOn ? isOn() : false; auto r = getLocalBounds().toFloat();
        if (plate)
        {
            if (on) { g.setColour (onCol.withAlpha (.3f)); g.fillRoundedRectangle (r.expanded (2), 5); }
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b2830), 0, 0, juce::Colour (0xff18161b), 0, r.getHeight(), false)); g.fillRoundedRectangle (r, 4);
            if (on) { g.setColour (onCol); g.drawRoundedRectangle (r.reduced (.5f), 4, 1.f); }
        }
        g.setColour (on ? onCol : offCol); g.setFont (bold (fontH)); g.drawText (text ? text() : juce::String(), getLocalBounds(), just, false);
    }
    void mouseUp (const juce::MouseEvent& e) override { if (contains (e.getPosition()) && onClick) onClick(); }
private:
    juce::String lastT; bool lastO = false;
};
}
