#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "Parameters.h"
#include "PresetStore.h"
#include "pawphet/Engine.h"

namespace pawphet
{
class PawphetProcessor : public juce::AudioProcessor
{
public:
    PawphetProcessor();
    ~PawphetProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Pawphet-800"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- presets (message thread) ----
    struct Current { int bank = 0, num = 1; juce::String name, cat, genre; };
    Current cur;
    PresetStore store;
    bool loadPreset (int bank, int num);
    void saveUserPreset (int bank, int num, const juce::String& name, const juce::String& cat);
    PresetEntry snapshot (int num, const juce::String& name, const juce::String& cat) const;
    void setParamEngineValue (const juce::String& id, double engineValue);
    double getParamEngineValue (const char* id) const;

    // ---- shared with the editor ----
    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyState;
    std::atomic<float> meterPkL { 0 }, meterPkR { 0 };
    std::atomic<bool> meterClipL { false }, meterClipR { false };
    std::atomic<int> activeVoices { 0 };
    std::atomic<float> scopeHz { 130.8f };
    std::atomic<double> sampleRate { 44100.0 };
    static constexpr int scopeSize = 8192;
    float scopeBuf[scopeSize] {};
    std::atomic<int> scopeWrite { 0 };
    std::atomic<bool> chordRequest { false }, recordSteps { false };
    std::atomic<int> chordCaptured { 0 }, stepsRecorded { 0 };
    std::atomic<double> hostBpm { 120.0 };
    // performance controls (MIDI or the MOD page wheels); not stored in sounds
    std::atomic<float> perfMw { 0 }, perfAt { 0 }, perfBend { 0 };
    // meters for the FX page
    std::atomic<float> fxOpGR { 0 }, fxLimGR { 0 }, fxDmGR[4] {}, fxEqDyn[8] {};
    std::atomic<int> editorW { 1200 };
    bool showTips = true, showEyes = true, eqClose = true;   // eqClose: the EQ band window closes on a click outside it   // saved with the plugin, not with sounds

private:
    pawphet::Engine engine;
    std::vector<std::atomic<float>*> raw; std::vector<double> last; std::vector<int> idx; float lastMw = -1, lastAt = -1, lastBend = -9;
    std::vector<int> recSteps; bool prevRec = false;
    juce::AudioBuffer<float> mono;
    double sr = 44100;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PawphetProcessor)
};
}
