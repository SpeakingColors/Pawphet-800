// Preset browser, save dialog (with overwrite check) and settings. Drawn inside the editor, no extra windows.
#pragma once
#include "Widgets.h"
#include "Studio87Link.h"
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
// Left: favorites, banks A to N and recent. Right: search, category and the list. Numbers count across banks
// (B085 is program 213). Click the star of a row to add it to the favorites.
class BrowserDialog : public Overlay, private juce::ListBoxModel
{
public:
    static constexpr int FAV = -1, ALL = -2, RECENT = kBanks;
    static inline bool lastAll = true;    // ALL SOUNDS is the default (user 2026-12-06)   // reopen on ALL SOUNDS if that was the last choice
    BrowserDialog (PawphetProcessor& p, std::function<void()> changed) : Overlay (1160, 600, "PRESETS"), proc (p), onLoaded (std::move (changed))
    {
        const int x = panel.getX() + 18, y = panel.getY() + 40;
        auto chip = [&] (int b, juce::Rectangle<int> r)
        {
            auto* c = new Cell(); c->text = [this, b] { return label (b); }; c->isOn = [this, b] { return bank_ == b; }; c->fontH = 8.5f; c->just = juce::Justification::centredLeft;
            c->onClick = [this, b] { bank_ = b; lastAll = b == ALL; refill(); }; c->setBounds (r); addAndMakeVisible (c); cells.add (c);
            c->onCol = b == FAV ? col::yellow : (b == RECENT || b == ALL) ? col::teal : col::pink;
        };
        chip (ALL, { x, y, 190, 22 });
        chip (FAV, { x, y + 25, 190, 22 });
        for (int b = 0; b < kBanks; ++b) chip (b, { x, y + 53 + b * 25, 190, 22 });
        chip (RECENT, { x, y + 53 + kBanks * 25 + 6, 190, 22 });
        const int lx = x + 206, lw = panel.getRight() - 18 - lx;
        search.setBounds (lx, y, 360, 24); search.setTextToShowWhenEmpty ("search name, category or genre", col::ice.withAlpha (.4f));
        search.onTextChange = [this] { refill(); }; addAndMakeVisible (search);
        catBox.setBounds (lx + 372, y, 180, 24); catBox.addItem ("ALL CATEGORIES", 1);
        juce::StringArray cats; for (int b = 0; b < factoryBankCount; ++b) for (int i = 0; i < factoryBanks[b].n; ++i) if (! cats.contains (factoryBanks[b].p[i].cat)) cats.add (factoryBanks[b].p[i].cat);
        cats.sort (false); for (int i = 0; i < cats.size(); ++i) catBox.addItem (cats[i], i + 2);
        catBox.setSelectedId (1, juce::dontSendNotification); catBox.onChange = [this] { refill(); }; addAndMakeVisible (catBox);
        list.setModel (this); list.setBounds (lx, y + 34, lw, panel.getBottom() - 60 - (y + 34)); list.setRowHeight (24); addAndMakeVisible (list);
        makeButton ("CLOSE", { panel.getRight() - 98, panel.getBottom() - 40, 80, 26 }, [this] { if (onClose) onClose(); });
        info.setBounds (lx, panel.getBottom() - 40, 700, 26); info.setColour (juce::Label::textColourId, col::ice.withAlpha (.6f)); info.setFont (juce::FontOptions (11.f));
        info.setText ("Click a sound to load it, double click to load and close. Click the star to add or remove a favorite.", juce::dontSendNotification); addAndMakeVisible (info);
        const int fy = y + 53 + kBanks * 25 + 40;
        makeButton ("EXPORT SOUND", { x, fy, 190, 26 }, [this] { exportSound(); });
        makeButton ("EXPORT BANK", { x, fy + 32, 190, 26 }, [this] { exportBank(); });
        makeButton ("IMPORT", { x, fy + 64, 190, 26 }, [this] { importFile(); });
        bank_ = lastAll ? ALL : proc.cur.bank; refill();
    }
    juce::String label (int b) const
    {
        if (b == FAV) return juce::String::fromUTF8 ("\xE2\x98\x85 FAVORITES  ") + juce::String ((int) proc.store.favs.size());
        if (b == RECENT) return "RECENT";
        if (b == ALL) { int n = 0; for (int i = 0; i < kBanks; ++i) n += (int) proc.store.list (i).size(); return "ALL SOUNDS  " + juce::String (n); }
        const auto n = proc.store.list (b).size();
        return juce::String::charToString (bankLetters[b]) + "   " + bankName (b) + (isUserBank (b) && n == 0 ? "  empty" : "  " + juce::String ((int) n));
    }
    void refill()
    {
        rows.clear(); const auto q = search.getText().trim().toLowerCase(); const juce::String cat = catBox.getSelectedId() > 1 ? catBox.getText() : juce::String();
        auto add = [&] (int b, const PresetEntry& e)
        { if ((q.isEmpty() || (e.name + " " + e.cat + " " + e.genre).toLowerCase().contains (q)) && (cat.isEmpty() || e.cat == cat)) rows.push_back ({ b, e.num, e.name, e.cat, e.genre }); };
        if (bank_ == RECENT) { for (auto& h : proc.store.history) if (auto* e = proc.store.find (h.bank, h.num)) add (h.bank, *e); }
        else if (bank_ == FAV) { for (auto& f : proc.store.favs) if (auto* e = proc.store.find (f.first, f.second)) add (f.first, *e); }
        else if (q.isNotEmpty() || bank_ == ALL) { for (int b = 0; b < kBanks; ++b) for (auto& e : proc.store.list (b)) add (b, e); }   // search looks through every bank
        else for (auto& e : proc.store.list (bank_)) add (bank_, e);
        list.updateContent(); list.repaint();
        for (auto* c : cells) c->repaint();
    }
private:
    struct Row { int bank, num; juce::String name, cat, genre; };
    PawphetProcessor& proc; std::function<void()> onLoaded; int bank_ = 0; std::vector<Row> rows; juce::OwnedArray<Cell> cells;
    juce::TextEditor search; juce::ComboBox catBox; juce::ListBox list; juce::Label info;
    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int r, juce::Graphics& g, int w, int h, bool sel) override
    {
        if (r >= (int) rows.size()) return; const auto& x = rows[(size_t) r];
        const bool cur = x.bank == proc.cur.bank && x.num == proc.cur.num, fav = proc.store.isFav (x.bank, x.num);
        if (sel) { g.setColour (col::pink.withAlpha (.25f)); g.fillRect (0, 0, w, h); }
        g.setFont (juce::FontOptions (12.f, juce::Font::bold)); g.setColour (cur ? col::pink : col::lav);
        const auto numTxt = isUserBank (x.bank) ? juce::String::charToString (bankLetters[x.bank]) + juce::String (x.num).paddedLeft ('0', 3) : juce::String (globalNum (x.bank, x.num)).paddedLeft ('0', 3);
        g.drawText (numTxt, 8, 0, 60, h, juce::Justification::left, false);
        g.setColour (col::ice.withAlpha (.45f)); g.setFont (juce::FontOptions (10.f)); g.drawText (juce::String::charToString (bankLetters[x.bank]) + juce::String (x.num).paddedLeft ('0', 3), 64, 0, 50, h, juce::Justification::left, false);
        g.setFont (juce::FontOptions (12.f, juce::Font::bold)); g.setColour (cur ? col::pink : col::ice); g.drawText (x.name, 118, 0, 340, h, juce::Justification::left, false);
        g.setColour (col::teal); g.drawText (x.cat, 470, 0, 140, h, juce::Justification::left, false);
        g.setColour (col::ice.withAlpha (.5f)); g.drawText (x.genre, 620, 0, 200, h, juce::Justification::left, false);
        g.setColour (fav ? col::yellow : col::ice.withAlpha (.4f)); g.setFont (juce::FontOptions (15.f)); g.drawText (juce::String::fromUTF8 (fav ? "\xE2\x98\x85" : "\xE2\x98\x86"), w - 34, 0, 26, h, juce::Justification::centred, false);
    }
    void listBoxItemClicked (int r, const juce::MouseEvent& e) override
    {
        if (r < 0 || r >= (int) rows.size()) return;
        if (e.x > list.getWidth() - 44) { proc.store.toggleFav (rows[(size_t) r].bank, rows[(size_t) r].num); if (bank_ == FAV) refill(); list.repaint(); for (auto* c : cells) c->repaint(); onLoaded(); return; }
        load (r);
    }
    void listBoxItemDoubleClicked (int r, const juce::MouseEvent& e) override { if (e.x > list.getWidth() - 44) return; load (r); if (onClose) onClose(); }
    void load (int r) { if (r >= 0 && r < (int) rows.size()) { proc.loadPreset (rows[(size_t) r].bank, rows[(size_t) r].num); onLoaded(); list.repaint(); } }

    // ---- export / import: same JSON files as the playable page ----
    std::unique_ptr<juce::FileChooser> chooser;
    static juce::String safeName (const juce::String& n) { auto s = n.retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ._-").trim(); return s.isEmpty() ? juce::String ("Pawphet sound") : s; }
    static juce::File startDir() { return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory); }
    void say (const juce::String& t) { info.setText (t, juce::dontSendNotification); }
    void saveText (const juce::String& fileName, const juce::String& text)
    {
        chooser = std::make_unique<juce::FileChooser> ("Save as", startDir().getChildFile (fileName), "*.json");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
            [this, text] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult(); if (f == juce::File()) return;
                if (! f.hasFileExtension ("json")) f = f.withFileExtension ("json");
                say (f.replaceWithText (text) ? "Saved " + f.getFileName() : "Could not write " + f.getFileName());
            });
    }
    void exportSound()
    {
        auto e = proc.snapshot (proc.cur.num, proc.cur.name.isEmpty() ? juce::String ("My Sound") : proc.cur.name, proc.cur.cat.isEmpty() ? juce::String ("USER") : proc.cur.cat);
        e.genre = proc.cur.genre;
        saveText (safeName (e.name) + ".pawphet.json", PresetStore::soundJson (e));
    }
    void exportBank()
    {
        const int b = (bank_ >= 0 && bank_ < kBanks) ? bank_ : proc.cur.bank;
        if (proc.store.list (b).empty()) { say ("Bank " + juce::String::charToString (bankLetters[b]) + " is empty"); return; }
        saveText ("Pawphet-800 bank " + juce::String::charToString (bankLetters[b]) + " " + safeName (bankName (b)) + ".json", proc.store.bankJson (b));
    }
    void importFile()
    {
        const int b = isUserBank (bank_) ? bank_ : isUserBank (proc.cur.bank) ? proc.cur.bank : kFactoryBanks;
        chooser = std::make_unique<juce::FileChooser> ("Import into bank " + juce::String::charToString (bankLetters[b]), startDir(), "*.json;*.txt");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, b] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult(); if (! f.existsAsFile()) return;
            if (f.getSize() > 4000000) { say ("That file is too big for a sound or bank"); return; }
            const auto text = f.loadFileAsString();
            auto finish = [this, b, text] (bool replace)
            {
                int first = 0; say (proc.store.importText (text, b, first, replace));
                if (first > 0) { bank_ = b; proc.loadPreset (b, first); onLoaded(); }
                refill();
            };
            if (const int c = proc.store.clashes (text, b); c > 0)
            {
                juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Import bank",
                    "Bank " + juce::String::charToString (bankLetters[b]) + " already has sounds in " + juce::String (c) + " of these slots. Replace them?",
                    "Replace", "Keep mine", this, juce::ModalCallbackFunction::create ([finish] (int r) { finish (r == 1); }));
            }
            else finish (true);
        });
    }
};

// ---------------- save dialog ----------------
class SaveDialog : public Overlay
{
public:
    SaveDialog (PawphetProcessor& p, std::function<void()> changed) : Overlay (560, 330, "SAVE SOUND"), proc (p), onSaved (std::move (changed))
    {
        const int x = panel.getX() + 20, y = panel.getY();
        name.setBounds (x, y + 62, 520, 26); name.setText (proc.cur.name.isEmpty() ? "My Sound" : proc.cur.name, false); name.setInputRestrictions (24); addAndMakeVisible (name);
        bank_ = isUserBank (proc.cur.bank) ? proc.cur.bank : kFactoryBanks;
        for (int b = kFactoryBanks; b < kBanks; ++b)
        {
            auto* c = new Cell(); c->text = [b] { return "BANK " + juce::String::charToString (bankLetters[b]); }; c->isOn = [this, b] { return bank_ == b; };
            c->onClick = [this, b] { bank_ = b; slot.setText (juce::String (nextFree (b)), false); confirm = false; layoutButtons(); repaint(); for (auto* o : cells) o->repaint(); };
            c->setBounds (x + (b - kFactoryBanks) * 66, y + 114, 62, 22); addAndMakeVisible (c); cells.add (c);
        }
        slot.setBounds (x + 60, y + 154, 70, 26); slot.setInputRestrictions (3, "0123456789"); slot.setText (juce::String (isUserBank (proc.cur.bank) ? proc.cur.num : nextFree (bank_)), false); addAndMakeVisible (slot);
        cat.setBounds (x + 300, y + 154, 220, 26);
        juce::StringArray cats; for (int b = 0; b < factoryBankCount; ++b) for (int i = 0; i < factoryBanks[b].n; ++i) if (! cats.contains (factoryBanks[b].p[i].cat)) cats.add (factoryBanks[b].p[i].cat); cats.sort (false); cats.add ("USER");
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
    PawphetProcessor& proc; std::function<void()> onSaved; juce::TextEditor name, slot; juce::ComboBox cat; juce::Label msg; juce::OwnedArray<Cell> cells; int bank_ = kFactoryBanks; bool confirm = false;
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
        tips.setButtonText ("Hover help bubbles (after about 1 second)"); tips.setBounds (x, y + 176, 400, 24); tips.setToggleState (proc.showTips, juce::dontSendNotification); tips.onClick = [this] { proc.showTips = tips.getToggleState(); onChanged(); };
        eqc.setButtonText ("EQ band window closes on a click outside it"); eqc.setBounds (x, y + 206, 400, 24); eqc.setToggleState (proc.eqClose, juce::dontSendNotification); eqc.onClick = [this] { proc.eqClose = eqc.getToggleState(); }; addAndMakeVisible (eqc);
        addAndMakeVisible (tips);
        makeButton ("Support on Ko-fi", { x, y + 300, 140, 28 }, [] { juce::URL ("https://ko-fi.com/studio87").launchInDefaultBrowser(); });
        makeButton (studio87link::buttonText(), { x + 150, y + 300, 230, 28 }, [this] { note.setVisible (! studio87link::openUpdater ("Pawphet-800", false)); })->setTooltip (studio87link::tipText());
        makeButton (studio87link::githubButtonText(), { x + 390, y + 300, 140, 28 }, [] { studio87link::openGitHub ("Pawphet-800"); })->setTooltip (studio87link::githubTipText());
        note.setText (studio87link::fallbackNote(), juce::dontSendNotification); note.setColour (juce::Label::textColourId, col::ice); note.setFont (juce::FontOptions (11.f)); note.setBounds (x, y + 334, 580, 32); addChildComponent (note);
        if (proc.showTips) bubbles = std::make_unique<juce::TooltipWindow> (this, 1000);
        makeButton ("CLOSE", { panel.getRight() - 100, panel.getBottom() - 44, 80, 28 }, [this] { if (onClose) onClose(); });
    }
    void paint (juce::Graphics& g) override
    {
        Overlay::paint (g); const int x = panel.getX() + 20, y = panel.getY(); g.setColour (col::ice); g.setFont (bold (10.f));
        g.drawText ("MASTER TUNE", x, y + 54, 160, 14, juce::Justification::left, false); g.drawText ("VELOCITY SENSITIVITY", x, y + 94, 170, 14, juce::Justification::left, false);
        g.drawText ("TEMPO (STANDALONE)", x, y + 134, 170, 14, juce::Justification::left, false);
        g.setColour (col::ice.withAlpha (.65f)); g.setFont (juce::FontOptions (11.f));
        g.drawFittedText ("In a DAW the tempo comes from the host. Polyphony and quality (ECO or HQ) are set on the main screen.", x, y + 238, 560, 18, juce::Justification::topLeft, 1);
        g.drawText (juce::String ("Pawphet-800 version ") + JucePlugin_VersionString + ". Free and open source. This plugin never connects to the internet.", x, y + 262, 580, 16, juce::Justification::left, false);
    }
private:
    PawphetProcessor& proc; std::function<void()> onChanged; juce::Slider tune, vel, bpm; juce::ToggleButton tips, eqc; juce::Label note;   // note: shown when no Gear Updater was found and the GitHub page was opened instead
    std::unique_ptr<juce::TooltipWindow> bubbles;   // hover bubbles of this dialog (the editor hides its own while a dialog is open)
    juce::SliderParameterAttachment tuneAtt, velAtt;
};
}
