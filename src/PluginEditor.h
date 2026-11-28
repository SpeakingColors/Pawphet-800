#pragma once
#include "PluginProcessor.h"
#include "ui/Widgets.h"
#include "ui/Screens.h"
#include "ui/Dialogs.h"
#include "ui/RenderGate.h"

namespace pawphet
{
class PawphetEditor : public juce::AudioProcessorEditor
{
public:
    explicit PawphetEditor (PawphetProcessor&);
    ~PawphetEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;
    struct Content;
private:
    PawphetProcessor& proc;
    ui::PawLnF lnf;
    std::unique_ptr<Content> content;
    juce::ComponentBoundsConstrainer constrainer;
    std::unique_ptr<juce::ResizableBorderComponent> border;
    int designH = 720;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PawphetEditor)
};
}
