#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace sub4;

Sub4Processor::Sub4Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout Sub4Processor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& s : specs())
    {
        const juce::ParameterID pid { s.id, 1 };
        const Fmt fmt = s.fmt;
        switch (s.kind)
        {
            case Kind::Float:
            {
                juce::NormalisableRange<float> range (s.mn, s.mx);
                if (s.log)
                {
                    const float centre = std::sqrt (s.mn * s.mx);
                    range.setSkewForCentre (centre);
                }
                layout.add (std::make_unique<juce::AudioParameterFloat> (pid, s.name, range, s.def,
                    juce::AudioParameterFloatAttributes()
                        .withStringFromValueFunction ([fmt] (float v, int) { return formatValue (fmt, v); })
                        .withValueFromStringFunction ([fmt] (const juce::String& t) { return parseValue (fmt, t); })));
                break;
            }
            case Kind::Int:
                layout.add (std::make_unique<juce::AudioParameterInt> (pid, s.name, (int) s.mn, (int) s.mx, (int) s.def,
                    juce::AudioParameterIntAttributes()
                        .withStringFromValueFunction ([fmt] (int v, int) { return formatValue (fmt, (float) v); })));
                break;
            case Kind::Choice:
                layout.add (std::make_unique<juce::AudioParameterChoice> (pid, s.name, juce::StringArray::fromTokens (s.choices, "|", ""), (int) s.def));
                break;
            case Kind::Bool:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, s.name, s.def > .5f));
                break;
        }
    }
    return layout;
}

void Sub4Processor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    pullParams();
}

bool Sub4Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void Sub4Processor::pullParams()
{
    Params& p = engine.p;
    static const char* op[4] = { "a1", "a2", "b1", "b2" };
    for (int i = 0; i < 4; ++i)
    {
        const std::string b (op[i]);
        OscParams& o = p.osc[i];
        o.wave = (int) raw ((b + "_wave").c_str());
        o.oct = (int) raw ((b + "_oct").c_str());
        o.semi = (int) raw ((b + "_semi").c_str());
        o.fine = raw ((b + "_fine").c_str());
        o.uni = (int) raw ((b + "_uni").c_str());
        o.det = raw ((b + "_det").c_str());
        o.stereo = raw ((b + "_str").c_str());
        o.vol = raw ((b + "_vol").c_str());
    }
    static const char* fp[2] = { "fa", "fb" };
    for (int i = 0; i < 2; ++i)
    {
        const std::string b (fp[i]);
        FilterParams& f = p.filt[i];
        f.type = (int) raw ((b + "_type").c_str());
        f.cutoff = raw ((b + "_cut").c_str());
        f.res = raw ((b + "_res").c_str());
        f.key = raw ((b + "_key").c_str());
        f.env = raw ((b + "_env").c_str());
    }
    p.mix = raw ("ab_mix"); p.voiceMode = (int) raw ("voice_mode"); p.glide = raw ("glide");
    p.ampEnv = { raw ("a_atk"), raw ("a_dec"), raw ("a_sus"), raw ("a_rel") };
    p.modEnv = { raw ("m_atk"), raw ("m_dec"), raw ("m_sus"), raw ("m_rel") };
    p.lfo[0] = { (int) raw ("l1_wave"), (int) raw ("l1_dest"), raw ("l1_rate"), raw ("l1_depth") };
    p.lfo[1] = { (int) raw ("l2_wave"), (int) raw ("l2_dest"), raw ("l2_rate"), raw ("l2_depth") };
    p.arpOn = raw ("arp_on") > .5f; p.arpMode = (int) raw ("arp_mode"); p.arpRate = (int) raw ("arp_rate");
    p.arpOct = (int) raw ("arp_oct"); p.arpGate = raw ("arp_gate"); p.bpm = raw ("bpm");
    p.distAmt = raw ("dist_amt"); p.distMix = raw ("dist_mix");
    p.phsRate = raw ("phs_rate"); p.phsDepth = raw ("phs_depth"); p.phsFb = raw ("phs_fb"); p.phsMix = raw ("phs_mix");
    p.choRate = raw ("cho_rate"); p.choDepth = raw ("cho_depth"); p.choMix = raw ("cho_mix");
    p.eqLow = raw ("eq_low"); p.eqMid = raw ("eq_mid"); p.eqHigh = raw ("eq_high");
    p.dlyTime = raw ("dly_time"); p.dlyFb = raw ("dly_fb"); p.dlyMix = raw ("dly_mix");
    p.revSize = raw ("rev_size"); p.revDamp = raw ("rev_damp"); p.revMix = raw ("rev_mix");
    p.cmpThr = raw ("cmp_thr"); p.cmpRatio = raw ("cmp_ratio");
    p.master = raw ("master");
}

void Sub4Processor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
    else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    else if (m.isPitchWheel()) engine.setBend ((float) (m.getPitchWheelValue() - 8192) / 8192.f);
    else if (m.isController())
    {
        if (m.getControllerNumber() == 64) engine.sustain (m.getControllerValue() >= 64);
        else if (m.getControllerNumber() == 1) engine.setModWheel ((float) m.getControllerValue() / 127.f);
    }
}

void Sub4Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    if (buffer.getNumChannels() < 2) return;

    pullParams();
    double bpm = 0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm()) bpm = *b;
    engine.setHostBpm (bpm);

    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);
    const int total = buffer.getNumSamples();
    int done = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, total, meta.samplePosition);
        if (at > done) { engine.process (l + done, r + done, at - done); done = at; }
        handleMidi (meta.getMessage());
    }
    if (done < total) engine.process (l + done, r + done, total - done);
}

void Sub4Processor::setCurrentProgram (int index)
{
    index = juce::jlimit (0, getNumPrograms() - 1, index);
    program = index;
    for (const auto& s : specs())
        if (auto* prm = apvts.getParameter (s.id))
            prm->setValueNotifyingHost (prm->getDefaultValue());
    for (const auto& kv : presets()[(size_t) index].v)
        if (auto* prm = apvts.getParameter (kv.first))
            prm->setValueNotifyingHost (prm->convertTo0to1 (kv.second));
    engine.allNotesOff();
}

const juce::String Sub4Processor::getProgramName (int index)
{
    if (index < 0 || index >= getNumPrograms()) return {};
    return presets()[(size_t) index].name;
}

void Sub4Processor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("program", program, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void Sub4Processor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            program = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* Sub4Processor::createEditor() { return new Sub4Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Sub4Processor(); }
