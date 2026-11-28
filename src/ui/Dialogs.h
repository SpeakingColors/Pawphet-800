// Preset browser, save dialog (with overwrite check) and settings. Drawn inside the editor, no extra windows.
#pragma once
#include "Widgets.h"
#include "../PluginProcessor.h"

namespace pawphet::ui
{
struct PawLnF : juce::LookAndFeel_V4
{
    PawLnF()
    {
        setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0b0a0e)); setColour (juce::TextEditor::textColourId, col::ice);
        setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff2b2830)); setColour (juce::TextEditor::focusedOutlineColourId, col::pink);
        setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff0b0a0e)); setColour (juce::ListBox::outlineColourId, juce::Colour (0xff2b2830));
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0b0a0e)); setColour (juce::ComboBox::textColourId, col::ice); setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff2b2830));
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff15131a)); setColour (juce::PopupMenu::textColourId, col::ice); setColour (juce::PopupMenu::highlightedBackgroundColourId, col::pink);
        setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2b2830)); setColour (juce::TextButton::textColourOffId, col::ice);
        setColour (juce::Slider::thumbColourId, col::pink); setColour (juce::Slider::trackColourId, col::pink.withAlpha (.6f)); setColour (juce::Slider::backgroundColourId, juce::Colour (0xff0b0a0e));
        setColour (juce::ToggleButton::textColourId, col::ice); setColour (juce::ToggleButton::tickColourId, col::pink);
        setColour (juce::Label::textColourId, col::ice); setColour (juce::ScrollBar::thumbColourId, col::pink.withAlpha (.5f));
    }
};

// Shared look: a dimmed backdrop and a panel in the middle. Clicking the backdrop closes.
struct Overlay : juce::Component
{
    std::function<void()> onClose; juce::Rectangle<int> panel;
    Overlay (int w, int h, const juce::String& title) : title_ (title) { panel = { (1600 - w) / 2, 70, w, h }; setInterceptsMouseClicks (true, true); }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (.6f));
        g.setColour (juce::Colour (0xff15131a)); g.fillRoundedRectangle (panel.toFloat(), 10);
        g.setColour (col::pink.withAlpha (.7f)); g.drawRoundedRectangle (panel.toFloat().reduced (.5f), 10, 1.5f);
        g.setColour (col::pink); g.setFont (bold (12.f)); g.drawText (title_, panel.getX() + 18, panel.getY() + 12, 400, 16, juce::Justification::left, false);
    }
    void mouseDown (const juce::MouseEvent& e) override { if (! panel.contains (e.getPosition()) && onClose) onClose(); }
    bool keyPressed (const juce::KeyPress& k) override { if (k == juce::KeyPress::escapeKey && onClose) { onClose(); return true; } return false; }
    juce::TextButton* makeButton (const juce::String& t, juce::Rectangle<int> r, std::function<void()> f)
    {
        auto* b = new juce::TextButton (t); b->setBounds (r); b->onClick = std::move (f); addAndMakeVisible (b); owned.add (b); return b;
    }
    juce::OwnedArray<juce::Component> owned;
    juce::String title_;
};

// ---------------- preset browser ----------------
class BrowserDialog : public Overlay, private juce::ListBoxModel
{
public:
    BrowserDialog (PawphetProcessor& p, std::function<void()> changed) : Overlay (900, 560, "PRESETS"), proc (p), onLoaded (std::move (changed))
    {
        for (int b = 0; b <= 6; ++b) { auto* c = bankChip (b); c->setBounds (panel.getX() + 18 + b * 54, panel.getY() + 40, 50, 22); }
        auto* rc = new Cell(); rc->text = [] { return juce::String ("RECENT"); }; rc->isOn = [this] { return bank_ == 7; }; rc->onClick = [this] { bank_ = 7; refill(); };
        rc->setBounds (panel.getX() + 18 + 7 * 54, panel.getY() + 40, 70, 22); addAndMakeVisible (rc); cells.add (rc);
        search.setBounds (panel.getX() + 18, panel.getY() + 72, 330, 24); search.setTextToShowWhenEmpty ("search name, category or genre", col::ice.withAlpha (.4f));
        search.onTextChange = [this] { refill(); }; addAndMakeVisible (search);
        catBox.setBounds (panel.getX() + 360, panel.getY() + 72, 160, 24); catBox.addItem ("ALL CATEGORIES", 1);
        juce::StringArray cats; for (auto& f : factory) if (! cats.contains (f.cat)) cats.add (f.cat);
        cats.sort (false); for (int i = 0; i < cats.size(); ++i) catBox.addItem (cats[i], i + 2);
        catBox.setSelectedId (1, juce::dontSendNotification); catBox.onChange = [this] { refill(); }; addAndMakeVisible (catBox);
        list.setModel (this); list.setBounds (panel.getX() + 18, panel.getY() + 106, panel.getWidth() - 36, panel.getHeight() - 160); list.setRowHeight (24); addAndMakeVisible (list);
        makeButton ("CLOSE", { panel.getRight() - 98, panel.getBottom() - 40, 80, 26 }, [this] { if (onClose) onClose(); });
        info.setBounds (panel.getX() + 18, panel.getBottom() - 40, 600, 26); info.setColour (juce::Label::textColourId, col::ice.withAlpha (.6f)); info.setFont (juce::FontOptions (11.f));
        info.setText ("Click a sound to load it. Double click to load and close.", juce::dontSendNotification); addAndMakeVisible (info);
        bank_ = proc.cur.bank; refill();
    }
    void refill()
    {
        rows.clear(); const auto q = search.getText().trim().toLowerCase(); const juce::String cat = catBox.getSelectedId() > 1 ? catBox.getText() : juce::String();
        auto add = [&] (int b, const PresetEntry& e)
        { if ((q.isEmpty() || (e.name + " " + e.cat + " " + e.genre).toLowerCase().contains (q)) && (cat.isEmpty() || e.cat == cat)) rows.push_back ({ b, e.num, e.name, e.cat, e.genre }); };
        if (bank_ == 7) { for (auto& h : proc.store.history) if (auto* e = proc.store.find (h.bank, h.num)) add (h.bank, *e); }
        else for (auto& e : proc.store.list (bank_)) add (bank_, e);
        list.updateContent(); list.repaint();
        for (auto* c : cells) c->repaint();
    }
private:
    struct Row { int bank, num; juce::String name, cat, genre; };
    PawphetProcessor& proc; std::function<void()> onLoaded; int bank_ = 0; std::vector<Row> rows; juce::OwnedArray<Cell> cells;
    juce::TextEditor search; juce::ComboBox catBox; juce::ListBox list; juce::Label info;
    Cell* bankChip (int b)
    {
        auto* c = new Cell(); c->text = [b] { return "BANK " + juce::String::charToString (bankLetters[b]); }; c->isOn = [this, b] { return bank_ == b; }; c->fontH = 8.5f;
        c->onClick = [this, b] { bank_ = b; refill(); }; addAndMakeVisible (c); cells.add (c); return c;
    }
    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int r, juce::Graphics& g, int w, int h, bool sel) override
    {
        if (r >= (int) rows.size()) return; const auto& x = rows[(size_t) r];
        const bool cur = x.bank == proc.cur.bank && x.num == proc.cur.num;
        if (sel) { g.setColour (col::pink.withAlpha (.25f)); g.fillRect (0, 0, w, h); }
        g.setFont (juce::FontOptions (12.f, juce::Font::bold)); g.setColour (cur ? col::pink : col::lav);
        g.drawText (juce::String::charToString (bankLetters[x.bank]) + juce::String (x.num).paddedLeft ('0', 3), 8, 0, 60, h, juce::Justification::left, false);
        g.setColour (cur ? col::pink : col::ice); g.drawText (x.name, 74, 0, 360, h, juce::Justification::left, false);
        g.setColour (col::teal); g.drawText (x.cat, 450, 0, 160, h, juce::Justification::left, false);
        g.setColour (col::ice.withAlpha (.5f)); g.drawText (x.genre, 620, 0, 220, h, juce::Justification::left, false);
    }
    void listBoxItemClicked (int r, const juce::MouseEvent&) override { load (r); }
    void listBoxItemDoubleClicked (int r, const juce::MouseEvent&) override { load (r); if (onClose) onClose(); }
    void load (int r) { if (r >= 0 && r < (int) rows.size()) { proc.loadPreset (rows[(size_t) r].bank, rows[(size_t) r].num); onLoaded(); list.repaint(); } }
};

// ---------------- save dialog ----------------
class SaveDialog : public Overlay
{
public:
    SaveDialog (PawphetProcessor& p, std::function<void()> changed) : Overlay (560, 330, "SAVE SOUND"), proc (p), onSaved (std::move (changed))
    {
        const int x = panel.getX() + 20, y = panel.getY();
        name.setBounds (x, y + 62, 520, 26); name.setText (proc.cur.name.isEmpty() ? "My Sound" : proc.cur.name, false); name.setInputRestrictions (24); addAndMakeVisible (name);
        bank_ = proc.cur.bank >= 1 ? proc.cur.bank : 1;
        for (int b = 1; b <= 6; ++b)
        {
            auto* c = new Cell(); c->text = [b] { return "BANK " + juce::String::charToString (bankLetters[b]); }; c->isOn = [this, b] { return bank_ == b; };
            c->onClick = [this, b] { bank_ = b; slot.setText (juce::String (nextFree (b)), false); confirm = false; layoutButtons(); repaint(); for (auto* o : cells) o->repaint(); };
            c->setBounds (x + (b - 1) * 66, y + 114, 62, 22); addAndMakeVisible (c); cells.add (c);
        }
        slot.setBounds (x + 60, y + 154, 70, 26); slot.setInputRestrictions (3, "0123456789"); slot.setText (juce::String (proc.cur.bank >= 1 ? proc.cur.num : nextFree (bank_)), false); addAndMakeVisible (slot);
        cat.setBounds (x + 300, y + 154, 220, 26);
        juce::StringArray cats; for (auto& f : factory) if (! cats.contains (f.cat)) cats.add (f.cat); cats.sort (false); cats.add ("USER");
        for (int i = 0; i < cats.size(); ++i) cat.addItem (cats[i], i + 1);
        cat.setText (proc.cur.cat.isEmpty() ? "USER" : proc.cur.cat, juce::dontSendNotification); addAndMakeVisible (cat);
        msg.setBounds (x, y + 196, 520, 40); msg.setFont (juce::FontOptions (12.f)); msg.setColour (juce::Label::textColourId, col::rose); addAndMakeVisible (msg);
        layoutButtons();
    }
    void paint (juce::Graphics& g) override
    {
        Overlay::paint (g); g.setColour (col::ice); g.setFont (bold (10.f));
        g.drawText ("NAME", panel.getX() + 20, panel.getY() + 44, 100, 14, juce::Justification::left, false); g.drawText ("SLOT", panel.getX() + 20, panel.getY() + 159, 40, 14, juce::Justification::left, false);
        g.drawText ("CATEGORY", panel.getX() + 230, panel.getY() + 159, 70, 14, juce::Justification::left, false);
    }
private:
    PawphetProcessor& proc; std::function<void()> onSaved; juce::TextEditor name, slot; juce::ComboBox cat; juce::Label msg; juce::OwnedArray<Cell> cells; int bank_ = 1; bool confirm = false;
    int nextFree (int b) const { for (int n = 1; n <= slotsIn (b); ++n) if (! proc.store.find (b, n)) return n; return slotsIn (b); }
    int slotNum() const { return juce::jlimit (1, slotsIn (bank_), slot.getText().getIntValue()); }
    void layoutButtons()
    {
        owned.clear(); const int x = panel.getX() + 20, y = panel.getBottom() - 56;
        if (! confirm)
        {
            makeButton ("SAVE", { x + 340, y, 90, 30 }, [this] { trySave(); }); makeButton ("CANCEL", { x + 440, y, 80, 30 }, [this] { if (onClose) onClose(); });
        }
        else
        {
            makeButton ("OVERWRITE", { x + 220, y, 110, 30 }, [this] { doSave (slotNum()); });
            makeButton ("SAVE AS NEW", { x + 336, y, 110, 30 }, [this] { doSave (nextFree (bank_)); });
            makeButton ("CANCEL", { x + 452, y, 68, 30 }, [this] { confirm = false; msg.setText ({}, juce::dontSendNotification); layoutButtons(); });
        }
    }
    void trySave()
    {
        if (name.getText().trim().isEmpty()) { msg.setText ("Give the sound a name.", juce::dontSendNotification); return; }
        if (auto* e = proc.store.find (bank_, slotNum())) { confirm = true; msg.setText ("Slot " + juce::String (slotNum()).paddedLeft ('0', 3) + " in bank " + juce::String::charToString (bankLetters[bank_]) + " already holds \"" + e->name + "\".", juce::dontSendNotification); layoutButtons(); return; }
        doSave (slotNum());
    }
    void doSave (int num) { proc.saveUserPreset (bank_, num, name.getText().trim(), cat.getText()); onSaved(); if (onClose) onClose(); }
};

// ---------------- settings ----------------
class SettingsDialog : public Overlay
{
public:
    SettingsDialog (PawphetProcessor& p, std::function<void()> changed) : Overlay (620, 430, "SETTINGS"), proc (p), onChanged (std::move (changed)),
        tuneAtt (*p.apvts.getParameter ("tune"), tune), velAtt (*p.apvts.getParameter ("velSens"), vel)
    {
        const int x = panel.getX() + 20, y = panel.getY();
        auto setup = [&] (juce::Slider& s, int yy, const juce::String& suffix) { s.setSliderStyle (juce::Slider::LinearHorizontal); s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 90, 22); s.setTextValueSuffix (suffix); s.setBounds (x + 170, y + yy, 400, 24); addAndMakeVisible (s); };
        setup (tune, 50, " ct"); tune.setNumDecimalPlacesToDisplay (0); setup (vel, 90, ""); vel.setNumDecimalPlacesToDisplay (2); setup (bpm, 130, " BPM"); bpm.setRange (40, 240, 1); bpm.setValue (proc.hostBpm.load(), juce::dontSendNotification);
        bpm.onValueChange = [this] { proc.hostBpm = bpm.getValue(); };
        tips.setButtonText ("Hover help bubbles (after about 1 second)"); tips.setBounds (x, y + 176, 400, 24); tips.setToggleState (proc.showTips, juce::dontSendNotification); tips.onClick = [this] { proc.showTips = tips.getToggleState(); onChanged(); }; addAndMakeVisible (tips);
        makeButton ("Support on Ko-fi", { x, y + 300, 140, 28 }, [] { juce::URL ("https://ko-fi.com/studio87").launchInDefaultBrowser(); });
        makeButton ("Source on GitHub", { x + 150, y + 300, 140, 28 }, [] { juce::URL ("https://github.com/SpeakingColors/Pawphet-800").launchInDefaultBrowser(); });
        makeButton ("Releases", { x + 300, y + 300, 100, 28 }, [] { juce::URL ("https://github.com/SpeakingColors/Pawphet-800/releases").launchInDefaultBrowser(); });
        makeButton ("CLOSE", { panel.getRight() - 100, panel.getBottom() - 44, 80, 28 }, [this] { if (onClose) onClose(); });
    }
    void paint (juce::Graphics& g) override
    {
        Overlay::paint (g); const int x = panel.getX() + 20, y = panel.getY(); g.setColour (col::ice); g.setFont (bold (10.f));
        g.drawText ("MASTER TUNE", x, y + 54, 160, 14, juce::Justification::left, false); g.drawText ("VELOCITY SENSITIVITY", x, y + 94, 170, 14, juce::Justification::left, false);
        g.drawText ("TEMPO (STANDALONE)", x, y + 134, 170, 14, juce::Justification::left, false);
        g.setColour (col::ice.withAlpha (.65f)); g.setFont (juce::FontOptions (11.f));
        g.drawFittedText ("In a DAW the tempo comes from the host. Polyphony and quality (ECO or HQ) are set on the main screen.", x, y + 210, 560, 40, juce::Justification::topLeft, 2);
        g.drawText (juce::String ("Pawphet-800 version ") + JucePlugin_VersionString + ". Free and open source. This plugin never connects to the internet.", x, y + 262, 580, 16, juce::Justification::left, false);
    }
private:
    PawphetProcessor& proc; std::function<void()> onChanged; juce::Slider tune, vel, bpm; juce::ToggleButton tips;
    juce::SliderParameterAttachment tuneAtt, velAtt;
};
}
