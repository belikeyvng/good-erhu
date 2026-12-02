#include "PluginProcessor.h"
#include "PluginEditor.h"

using Param = juce::AudioParameterFloat;
using Range = juce::NormalisableRange<float>;

namespace
{
struct PresetValue { const char* id; float value; };
struct PresetDef { const char* name; std::vector<PresetValue> values; };

const std::vector<PresetDef>& presetList()
{
    static const std::vector<PresetDef> list = {
        { "Default", {} },
        { "Sharp Solo",        { { "brightness", 0.70f }, { "body", 1.10f }, { "vibAuto", 24.0f }, { "pressure", 0.02f } } },
        { "Soft Lyrical",      { { "brightness", 0.35f }, { "vibAuto", 22.0f }, { "vibRate", 5.0f }, { "vibDelay", 0.45f },
                                 { "porta", 0.22f }, { "attack", 0.09f }, { "release", 0.18f }, { "noise", 0.8f } } },
        { "Dark Mellow",       { { "brightness", 0.20f }, { "body", 1.30f }, { "vibAuto", 18.0f }, { "porta", 0.20f }, { "attack", 0.10f } } },
        { "Expressive Slides", { { "porta", 0.30f }, { "scoopC", 300.0f }, { "scoopT", 0.20f }, { "human", 0.7f }, { "vibAuto", 26.0f } } },
        { "Clean Studio",      { { "human", 0.15f }, { "noise", 0.5f }, { "vibAuto", 16.0f } } },
    };
    return list;
}
}

int ErhuProcessor::getNumPrograms() { return (int) presetList().size(); }

const juce::String ErhuProcessor::getProgramName (int index)
{
    const auto& l = presetList();
    return (index >= 0 && index < (int) l.size()) ? juce::String (l[(size_t) index].name) : juce::String();
}

void ErhuProcessor::setCurrentProgram (int index)
{
    const auto& l = presetList();
    if (index < 0 || index >= (int) l.size()) return;
    currentPreset = index;
    for (auto* p : getParameters())                         // start from defaults ...
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->getDefaultValue());
    for (const auto& v : l[(size_t) index].values)          // ... then apply the preset
        if (auto* rp = apvts.getParameter (v.id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (v.value));
}

juce::AudioProcessorValueTreeState::ParameterLayout ErhuProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto add = [&] (const char* id, const char* name, float lo, float hi, float step, float def)
    {
        l.add (std::make_unique<Param> (juce::ParameterID { id, 1 }, name, Range (lo, hi, step), def));
    };
    // bow / tone
    add ("pressure",   "Bow Pressure",    -0.15f, 0.15f, 0.001f,  0.0f);
    add ("bowPos",     "Bow Position",     0.10f, 0.20f, 0.001f,  0.14f);
    add ("brightness", "Brightness",       0.0f,  1.0f,  0.01f,   0.5f);
    add ("body",       "Body",             0.4f,  1.6f,  0.01f,   1.0f);
    add ("noise",      "Bow Noise",        0.0f,  2.0f,  0.01f,   1.0f);
    add ("human",      "Human",            0.0f,  1.0f,  0.01f,   0.5f);
    // vibrato / slides
    add ("vibAuto",    "Auto Vibrato",     0.0f,  50.0f, 0.1f,    20.0f);
    add ("vibRate",    "Vibrato Rate",     3.5f,  8.0f,  0.01f,   5.4f);
    add ("vibDelay",   "Vibrato Delay",    0.0f,  1.2f,  0.01f,   0.35f);
    add ("porta",      "Portamento",       0.02f, 0.8f,  0.005f,  0.14f);
    add ("scoopC",     "Scoop Depth",      50.0f, 500.0f, 1.0f,   250.0f);
    add ("scoopT",     "Scoop Time",       0.05f, 0.5f,  0.005f,  0.16f);
    // articulation / envelope
    add ("trem",       "Tremolo Speed",    6.0f,  24.0f, 0.1f,    12.0f);
    add ("bend",       "Bend Range",       1.0f,  12.0f, 1.0f,    2.0f);
    add ("attack",     "Attack",           0.02f, 0.20f, 0.001f,  0.06f);
    add ("release",    "Release",          0.03f, 0.60f, 0.005f,  0.10f);
    add ("master",     "Master",          -24.0f, 6.0f,  0.1f,    0.0f);
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "legato", 1 }, "Legato", true));
    return l;
}

ErhuProcessor::ErhuProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ERHU_STATE", createLayout())
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pMaster = get ("master"); pVibAuto = get ("vibAuto"); pVibRate = get ("vibRate"); pVibDelay = get ("vibDelay");
    pPressure = get ("pressure"); pBowPos = get ("bowPos"); pBright = get ("brightness"); pBody = get ("body");
    pNoise = get ("noise"); pHuman = get ("human"); pPorta = get ("porta"); pScoopC = get ("scoopC");
    pScoopT = get ("scoopT"); pTrem = get ("trem"); pBend = get ("bend"); pAttack = get ("attack");
    pRelease = get ("release"); pLegato = get ("legato");
}

bool ErhuProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void ErhuProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    activeArticulation.store (engine.getArticulation());
}

void ErhuProcessor::pullParameters()
{
    auto& p = engine.params;
    p.masterDb   = pMaster->load();   p.vibAuto    = pVibAuto->load();  p.vibRate   = pVibRate->load();
    p.vibDelay   = pVibDelay->load(); p.pressure   = pPressure->load(); p.bowPos    = pBowPos->load();
    p.brightness = pBright->load();   p.body       = pBody->load();     p.noise     = pNoise->load();
    p.human      = pHuman->load();    p.portamento = pPorta->load();    p.scoopCents = pScoopC->load();
    p.scoopTime  = pScoopT->load();   p.tremRate   = pTrem->load();     p.bendRange = pBend->load();
    p.attack     = pAttack->load();   p.release    = pRelease->load();  p.legato    = pLegato->load() > 0.5f;
}

void ErhuProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
    {
        const int n = m.getNoteNumber();
        if (n >= kKeyswitchBase && n < kKeyswitchBase + erhu::kNumArticulations)
        {
            engine.setArticulation (n - kKeyswitchBase);       // keyswitch: no sound
            activeArticulation.store (n - kKeyswitchBase);
            return;
        }
        engine.noteOn (n, (int) m.getVelocity());
    }
    else if (m.isNoteOff())   // also catches note-on with velocity 0
    {
        const int n = m.getNoteNumber();
        if (n >= kKeyswitchBase && n < kKeyswitchBase + erhu::kNumArticulations) return;
        engine.noteOff (n);
    }
    else if (m.isController())
    {
        const int cc = m.getControllerNumber(), v = m.getControllerValue();
        if (cc == 1)  engine.setModWheel (v / 127.0);
        if (cc == 11) engine.setExpression (v / 127.0);
    }
    else if (m.isPitchWheel())
    {
        engine.setPitchBend ((m.getPitchWheelValue() - 8192) / 8192.0);
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        engine.allNotesOff();
    }
}

void ErhuProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    pullParameters();
    const int req = uiArticulationRequest.exchange (-1);
    if (req >= 0) { engine.setArticulation (req); activeArticulation.store (req); }

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);   // on-screen keyboard <-> host MIDI
    const float ub = uiBend.load();
    if (ub != lastUiBend) { engine.setPitchBend (ub); lastUiBend = ub; }

    float* left = buffer.getWritePointer (0);
    int pos = 0;
    for (const auto metadata : midi)
    {
        const int at = juce::jlimit (0, numSamples, metadata.samplePosition);
        for (; pos < at; ++pos) left[pos] = engine.tick();
        handleMidi (metadata.getMessage());
    }
    for (; pos < numSamples; ++pos) left[pos] = engine.tick();

    displayMidi.store ((float) engine.getPitchMidi());
    displayLevel.store ((float) juce::jlimit (0.0, 1.0, engine.getLevel() / 0.2));

    // the instrument is mono; duplicate to the other channel(s)
    for (int ch = 1; ch < buffer.getNumChannels(); ++ch)
        buffer.copyFrom (ch, 0, buffer, 0, 0, numSamples);
}

juce::AudioProcessorEditor* ErhuProcessor::createEditor() { return new ErhuEditor (*this); }

void ErhuProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void ErhuProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ErhuProcessor(); }
