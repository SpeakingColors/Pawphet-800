#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace pawphet
{
PawphetProcessor::PawphetProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    int n; const auto* t = paramTable (n);
    for (int i = 0; i < n; ++i)
    {
        if (! isPluginParam (t[i].id)) continue;
        raw.push_back (apvts.getRawParameterValue (t[i].id)); idx.push_back (i); last.push_back (std::nan (""));
    }
    loadPreset (0, 1);
}

bool PawphetProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() || l.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
}

void PawphetProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate; this->sampleRate = sampleRate; engine.reset (sampleRate); setLatencySamples (engine.latencySamples()); std::fill (last.begin(), last.end(), std::nan ("")); lastMw = lastAt = -1; lastBend = -9;
    mono.setSize (2, std::max (samplesPerBlock, 512));
    keyState.reset();
}

void PawphetProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    keyState.processNextMidiBuffer (midi, 0, n, true);

    // parameters: only changes reach the engine
    int ti; const auto* t = paramTable (ti);
    for (size_t i = 0; i < raw.size(); ++i)
    {
        const double ev = toEngine (t[idx[i]].id, (double) raw[i]->load());
        if (ev != last[i]) { engine.set (idx[i], ev); last[i] = ev; }
    }
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm()) { if (*b > 20 && *b < 400) hostBpm = *b; }
    if (auto* ph = getPlayHead())   // delay CLEAR ON beat or bar follows the host bars while it plays
        if (auto pos = ph->getPosition())
            if (pos->getIsPlaying()) if (auto q = pos->getPpqPosition()) engine.setSongBeat (*q);
    engine.set ("bpm", hostBpm.load());

    const bool rec = recordSteps.load();
    if (rec && ! prevRec) recSteps.clear();
    if (! rec && prevRec) { engine.setSeqSteps (recSteps); stepsRecorded = (int) recSteps.size(); }
    prevRec = rec;
    if (chordRequest.exchange (false))
    {
        auto h = engine.heldNotes(); std::sort (h.begin(), h.end());
        if (h.size() > 1) { std::vector<int> iv; for (int k : h) iv.push_back (k - h[0]); engine.setChord (iv); chordCaptured = (int) h.size(); }
        else chordCaptured = 0;
    }

    // MIDI is applied at the start of the block (blocks are small); sample accurate splitting is a later step
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        if (msg.isNoteOn()) { engine.keyOn (msg.getNoteNumber(), msg.getFloatVelocity()); if (rec && recSteps.size() < 64) recSteps.push_back (msg.getNoteNumber()); }
        else if (msg.isNoteOff()) engine.keyOff (msg.getNoteNumber());
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) engine.panic();
        else if (msg.isController() && msg.getControllerNumber() == 1) perfMw = msg.getControllerValue() / 127.f;
        else if (msg.isChannelPressure()) perfAt = msg.getChannelPressureValue() / 127.f;
        else if (msg.isAftertouch()) perfAt = msg.getAfterTouchValue() / 127.f;
        else if (msg.isPitchWheel()) perfBend = juce::jmax (-1.f, (msg.getPitchWheelValue() - 8192) / 8192.f);
    }
    if (perfMw.load() != lastMw) { lastMw = perfMw; engine.set ("mw", lastMw); }
    if (perfAt.load() != lastAt) { lastAt = perfAt; engine.set ("at", lastAt); }
    if (perfBend.load() != lastBend) { lastBend = perfBend; engine.set ("bend", lastBend); }

    buffer.clear();
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    if (R)
        engine.render (L, R, n);
    else
    {
        if (mono.getNumSamples() < n) mono.setSize (2, n, false, false, true);
        engine.render (L, mono.getWritePointer (1), n);
    }
    const float* Rr = R ? R : mono.getReadPointer (1);
    int w = scopeWrite.load();
    for (int i = 0; i < n; ++i) { scopeBuf[w] = 0.5f * (L[i] + Rr[i]); w = (w + 1) & (scopeSize - 1); }
    scopeWrite.store (w);
    if (! R) for (int i = 0; i < n; ++i) L[i] = 0.5f * (L[i] + Rr[i]);

    meterPkL.store (std::max (meterPkL.load(), (float) engine.peakL)); meterPkR.store (std::max (meterPkR.load(), (float) engine.peakR));
    engine.peakL = engine.peakR = 0;
    if (engine.clipL != 0) { meterClipL = true; engine.clipL = 0; }
    if (engine.clipR != 0) { meterClipR = true; engine.clipR = 0; }
    activeVoices = engine.activeVoices(); scopeHz = (float) engine.scopeHz();
    fxOpGR = (float) engine.fx.opGR; fxLimGR = (float) engine.fx.limGR;
    for (int b = 0; b < 4; ++b) fxDmGR[b] = (float) engine.fx.dmGR[b];
    for (int b = 0; b < 8; ++b) fxEqDyn[b] = (float) engine.fx.eqDyn[b];
}

juce::AudioProcessorEditor* PawphetProcessor::createEditor() { return new PawphetEditor (*this); }

double PawphetProcessor::getParamEngineValue (const char* id) const
{
    if (auto* r = apvts.getRawParameterValue (id)) return toEngine (id, (double) r->load());
    return 0;
}

void PawphetProcessor::setParamEngineValue (const juce::String& id, double ev)
{
    if (auto* p = apvts.getParameter (id))
    {
        const double v = fromEngine (id.toRawUTF8(), ev);
        p->setValueNotifyingHost (p->convertTo0to1 ((float) v));
    }
}

bool PawphetProcessor::loadPreset (int bank, int num)
{
    const auto* e = store.find (bank, num);
    if (! e) return false;
    for (auto& kv : PresetStore::expand (*e)) setParamEngineValue (kv.first, kv.second);
    cur = { bank, num, e->name, e->cat, e->genre };
    store.pushHistory (bank, num, e->name);
    return true;
}

PresetEntry PawphetProcessor::snapshot (int num, const juce::String& name, const juce::String& cat) const
{
    PresetEntry e; e.num = num; e.name = name; e.cat = cat;
    for (const auto& kv : initSound) e.p.push_back ({ kv.id, getParamEngineValue (kv.id) });
    e.p.push_back ({ "trim", getParamEngineValue ("trim") });
    return e;
}

void PawphetProcessor::saveUserPreset (int bank, int num, const juce::String& name, const juce::String& cat)
{
    auto e = snapshot (num, name, cat); store.save (bank, e);
    cur = { bank, num, name, cat, {} }; store.pushHistory (bank, num, name);
}

void PawphetProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", 2, nullptr);
    state.setProperty ("pbank", cur.bank, nullptr); state.setProperty ("pnum", cur.num, nullptr);
    state.setProperty ("pname", cur.name, nullptr); state.setProperty ("pcat", cur.cat, nullptr);
    state.setProperty ("ew", editorW.load(), nullptr); state.setProperty ("tips", showTips, nullptr); state.setProperty ("eyes", showEyes, nullptr); state.setProperty ("eqc", eqClose, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void PawphetProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (! xml || ! xml->hasTagName (apvts.state.getType())) return;
    auto vt = juce::ValueTree::fromXml (*xml);
    const int ver = (int) vt.getProperty ("stateVersion", 1);
    apvts.replaceState (vt);
    if (ver < 2)
    {
        // v0.1.x: revSize, revDamp and revPre were 0..1 knobs of the old reverb; they now hold seconds-like size, Hz and ms
        for (auto* id : { "revSize", "revDamp", "revPre" }) setParamEngineValue (id, initValue (id, 0));
    }
    cur.bank = juce::jlimit (0, kBanks - 1, (int) vt.getProperty ("pbank", 0)); if (ver < 2 && cur.bank > 0) cur.bank = cur.bank <= 4 ? kFactoryBanks + cur.bank - 1 : 0; cur.num = (int) vt.getProperty ("pnum", 1);
    cur.name = vt.getProperty ("pname", "").toString(); cur.cat = vt.getProperty ("pcat", "").toString();
    if (cur.name.isEmpty()) if (auto* e = store.find (cur.bank, cur.num)) { cur.name = e->name; cur.cat = e->cat; }
    editorW = juce::jlimit (640, 3200, (int) vt.getProperty ("ew", 1200));
    showTips = (bool) vt.getProperty ("tips", true); showEyes = (bool) vt.getProperty ("eyes", true); eqClose = (bool) vt.getProperty ("eqc", true);
}
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new pawphet::PawphetProcessor(); }
