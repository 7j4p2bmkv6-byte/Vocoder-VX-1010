// VX-1010 Vocoder - Norrsken instrument suite
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using API = juce::AudioParameterInt;
using NR  = juce::NormalisableRange<float>;

NR skewed (float lo, float hi, float centre) { NR r (lo, hi); r.setSkewForCentre (centre); return r; }

// ---- Factory presets ----------------------------------------------------------------------
struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };

const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p {
        { "Init - Classic 20 Band",  {} },
        { "Robot Voice",             { { "pitchSrc", 2 }, { "robotNote", 50 }, { "wave", 2 }, { "pwm", 0.6f }, { "bands", 16 }, { "filterMode", 0 } } },
        { "Space Choir",             { { "wave", 3 }, { "detune", 0.5f }, { "attack", 120 }, { "release", 600 }, { "ensemble", 0.8f },
                                       { "bands", 28 }, { "spread", 0.6f }, { "envRel", 120 }, { "vibDepth", 12 }, { "accent", 30 } } },
        { "Vintage Ten Band",        { { "bands", 10 }, { "filterMode", 0 }, { "width", 0.75f }, { "ensemble", 1.0f }, { "attack", 60 },
                                       { "release", 400 }, { "noise", 0.12f }, { "enhance", 0.2f } } },
        { "Disco Talker",            { { "mono", 1 }, { "glide", 70 }, { "accent", 45 }, { "vibDepth", 18 }, { "vibDelay", 250 },
                                       { "chord", 1 }, { "formant", 1 } } },
        { "Whisper",                 { { "carrierSrc", 3 }, { "bands", 32 }, { "uvLevel", 0.3f }, { "ensemble", 0.3f } } },
        { "Talkbox Funk",            { { "wave", 1 }, { "mono", 1 }, { "glide", 45 }, { "bands", 24 }, { "width", 0.3f },
                                       { "formant", 2 }, { "sub", 0.3f }, { "envAtt", 2 }, { "envRel", 35 } } },
        { "Harmony Tracker",         { { "pitchSrc", 1 }, { "scale", 1 }, { "key", 0 }, { "chord", 4 }, { "glide", 30 }, { "ensemble", 0.4f } } },
        { "Freeze Pad",              { { "wave", 3 }, { "attack", 250 }, { "release", 1200 }, { "ensemble", 0.7f }, { "bands", 24 },
                                       { "envRel", 200 } } },
        { "Deep Formant",            { { "formant", -7 }, { "wave", 0 }, { "sub", 0.4f }, { "octave", -1 } } },
        { "Chipmunk Formant",        { { "formant", 7 }, { "wave", 2 }, { "octave", 1 } } },
        { "Upside Down",             { { "flip", 1 }, { "bands", 24 }, { "enhance", 0.8f } } },
        { "Sidechain Carrier",       { { "carrierSrc", 1 } } },
        { "Crystal 40",              { { "bands", 40 }, { "width", 0.2f }, { "filterMode", 1 }, { "enhance", 1.0f }, { "spread", 0.8f }, { "wave", 3 } } },
    };
    return p;
}
} // namespace

// =============================================================================================
juce::AudioProcessorValueTreeState::ParameterLayout VX1010Processor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout L;
    auto ms = juce::AudioParameterFloatAttributes().withLabel ("ms");
    auto st = juce::AudioParameterFloatAttributes().withLabel ("st");
    auto db = juce::AudioParameterFloatAttributes().withLabel ("dB");

    juce::StringArray chordNames;
    for (auto& c : vx::chordTable()) chordNames.add (c.name);

    // routing / carrier
    L.add (std::make_unique<APC> (juce::ParameterID { "voiceIn", 1 },    "Voice Input",    juce::StringArray { "Main In", "Sidechain In" }, 0));
    L.add (std::make_unique<APC> (juce::ParameterID { "carrierSrc", 1 }, "Carrier",        juce::StringArray { "Synth", "External", "Synth + Ext", "Noise" }, 0));
    L.add (std::make_unique<APC> (juce::ParameterID { "pitchSrc", 1 },   "Pitch Source",   juce::StringArray { "Keyboard", "Voice Track", "Robot" }, 0));
    L.add (std::make_unique<API> (juce::ParameterID { "robotNote", 1 },  "Robot Note",     24, 84, 48));
    L.add (std::make_unique<APC> (juce::ParameterID { "scale", 1 },      "Scale",          juce::StringArray { "Chromatic", "Major", "Minor", "Pentatonic" }, 0));
    L.add (std::make_unique<APC> (juce::ParameterID { "key", 1 },        "Key",            juce::StringArray { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" }, 0));

    // synth
    L.add (std::make_unique<APC> (juce::ParameterID { "wave", 1 },       "Wave",           juce::StringArray { "Saw", "Square", "Pulse", "Super" }, 0));
    L.add (std::make_unique<APF> (juce::ParameterID { "pwm", 1 },        "PWM",            NR (0, 1), 0.4f));
    L.add (std::make_unique<APF> (juce::ParameterID { "detune", 1 },     "Detune",         NR (0, 1), 0.35f));
    L.add (std::make_unique<APF> (juce::ParameterID { "sub", 1 },        "Sub",            NR (0, 1), 0.0f));
    L.add (std::make_unique<APF> (juce::ParameterID { "noise", 1 },      "Noise",          NR (0, 1), 0.05f));
    L.add (std::make_unique<API> (juce::ParameterID { "octave", 1 },     "Octave",         -2, 2, 0));
    L.add (std::make_unique<APF> (juce::ParameterID { "fine", 1 },       "Fine",           NR (-100, 100), 0.0f, juce::AudioParameterFloatAttributes().withLabel ("ct")));
    L.add (std::make_unique<APF> (juce::ParameterID { "attack", 1 },     "Attack",         skewed (1, 2000, 80), 5.0f, ms));
    L.add (std::make_unique<APF> (juce::ParameterID { "decay", 1 },      "Decay",          skewed (5, 3000, 300), 300.0f, ms));
    L.add (std::make_unique<APF> (juce::ParameterID { "sustain", 1 },    "Sustain",        NR (0, 1), 1.0f));
    L.add (std::make_unique<APF> (juce::ParameterID { "release", 1 },    "Release",        skewed (5, 4000, 300), 180.0f, ms));
    L.add (std::make_unique<APF> (juce::ParameterID { "glide", 1 },      "Glide",          skewed (0, 1000, 100), 0.0f, ms));
    L.add (std::make_unique<APB> (juce::ParameterID { "mono", 1 },       "Mono",           false));
    L.add (std::make_unique<APF> (juce::ParameterID { "vibRate", 1 },    "Vib Rate",       NR (0.5f, 10), 5.0f, juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    L.add (std::make_unique<APF> (juce::ParameterID { "vibDepth", 1 },   "Vib Depth",      NR (0, 100), 0.0f, juce::AudioParameterFloatAttributes().withLabel ("ct")));
    L.add (std::make_unique<APF> (juce::ParameterID { "vibDelay", 1 },   "Vib Delay",      skewed (0, 2000, 400), 300.0f, ms));
    L.add (std::make_unique<APF> (juce::ParameterID { "accent", 1 },     "Accent Bend",    NR (0, 100), 0.0f, juce::AudioParameterFloatAttributes().withLabel ("ct")));
    L.add (std::make_unique<APC> (juce::ParameterID { "chord", 1 },      "Chord",          chordNames, 0));
    L.add (std::make_unique<APB> (juce::ParameterID { "hold", 1 },       "Hold",           false));
    L.add (std::make_unique<API> (juce::ParameterID { "bendRange", 1 },  "Bend Range",     1, 12, 2));

    // vocoder
    L.add (std::make_unique<API> (juce::ParameterID { "bands", 1 },      "Bands",          8, 40, 20));
    L.add (std::make_unique<APF> (juce::ParameterID { "loHz", 1 },       "Low Freq",       skewed (50, 400, 120), 100.0f, juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    L.add (std::make_unique<APF> (juce::ParameterID { "hiHz", 1 },       "High Freq",      skewed (2500, 14000, 7000), 8000.0f, juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    L.add (std::make_unique<APF> (juce::ParameterID { "width", 1 },      "Band Width",     NR (0, 1), 0.5f));
    L.add (std::make_unique<APC> (juce::ParameterID { "filterMode", 1 }, "Filter Mode",    juce::StringArray { "Retro", "Precise" }, 1));
    L.add (std::make_unique<APF> (juce::ParameterID { "envAtt", 1 },     "Env Attack",     skewed (0.5f, 50, 5), 4.0f, ms));
    L.add (std::make_unique<APF> (juce::ParameterID { "envRel", 1 },     "Env Release",    skewed (5, 600, 60), 60.0f, ms));
    L.add (std::make_unique<APF> (juce::ParameterID { "formant", 1 },    "Formant",        NR (-12, 12, 0.01f), 0.0f, st));
    L.add (std::make_unique<API> (juce::ParameterID { "shift", 1 },      "Band Shift",     -10, 10, 0));
    L.add (std::make_unique<APB> (juce::ParameterID { "flip", 1 },       "Flip",           false));
    L.add (std::make_unique<APF> (juce::ParameterID { "enhance", 1 },    "Enhance",        NR (0, 1), 0.5f));
    L.add (std::make_unique<APF> (juce::ParameterID { "uvSens", 1 },     "Unvoiced Sens",  NR (0, 1), 0.5f));
    L.add (std::make_unique<APF> (juce::ParameterID { "uvLevel", 1 },    "Unvoiced Level", NR (0, 1), 0.5f));
    L.add (std::make_unique<APB> (juce::ParameterID { "freeze", 1 },     "Freeze",         false));

    // input / output
    L.add (std::make_unique<APF> (juce::ParameterID { "inGain", 1 },     "Mic Gain",       NR (-12, 36), 6.0f, db));
    L.add (std::make_unique<APF> (juce::ParameterID { "gate", 1 },       "Gate",           NR (-90, -20), -60.0f, db));
    L.add (std::make_unique<APF> (juce::ParameterID { "ensemble", 1 },   "Ensemble",       NR (0, 1), 0.0f));
    L.add (std::make_unique<APF> (juce::ParameterID { "spread", 1 },     "Stereo Spread",  NR (0, 1), 0.4f));
    L.add (std::make_unique<APF> (juce::ParameterID { "dry", 1 },        "Dry Voice",      NR (0, 1), 0.0f));
    L.add (std::make_unique<APF> (juce::ParameterID { "bleed", 1 },      "Carrier Bleed",  NR (0, 1), 0.0f));
    L.add (std::make_unique<APF> (juce::ParameterID { "output", 1 },     "Output",         NR (-24, 12), 0.0f, db));
    return L;
}

juce::StringArray VX1010Processor::presetNames()
{
    juce::StringArray s;
    for (auto& p : presets()) s.add (p.name);
    return s;
}

// =============================================================================================
VX1010Processor::VX1010Processor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Voice",   juce::AudioChannelSet::stereo(), true)
                        .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)
                        .withOutput ("Output",  juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "VX1010", createLayout())
{
    for (auto& g : bandGains) g.store (1.0f);
}

bool VX1010Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;

    for (int i = 0; i < layouts.inputBuses.size(); ++i)
    {
        const auto in = layouts.getChannelSet (true, i);
        if (! in.isDisabled() && in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void VX1010Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto n = (size_t) juce::jmax (samplesPerBlock, 512);
    voiceBuf.assign (n, 0.0f); sideL.assign (n, 0.0f); sideR.assign (n, 0.0f);
    outL.assign (n, 0.0f); outR.assign (n, 0.0f);
    engine.prepare (sampleRate, (int) n);
    pullParameters();
}

void VX1010Processor::pullParameters()
{
    vx::VocoderParams v;
    v.carrierSource = pi ("carrierSrc");
    v.pitchSource   = pi ("pitchSrc");
    v.robotNote     = pi ("robotNote");
    v.scale         = pi ("scale");
    v.key           = pi ("key");
    v.bands         = pi ("bands");
    v.loHz          = pf ("loHz");
    v.hiHz          = pf ("hiHz");
    v.bandwidth     = pf ("width");
    v.filterMode    = pi ("filterMode");
    v.envAttackMs   = pf ("envAtt");
    v.envReleaseMs  = pf ("envRel");
    v.formantSemis  = pf ("formant");
    v.bandShift     = pi ("shift");
    v.bandFlip      = pf ("flip") > 0.5f;
    v.enhance       = pf ("enhance");
    v.unvoicedSens  = pf ("uvSens");
    v.unvoicedLevel = pf ("uvLevel");
    v.freeze        = pf ("freeze") > 0.5f;
    v.stereoSpread  = pf ("spread");
    v.inputGainDb   = pf ("inGain");
    v.gateDb        = pf ("gate");
    v.ensemble      = pf ("ensemble");
    v.dryVoice      = pf ("dry");
    v.carrierBleed  = pf ("bleed");
    v.outputDb      = pf ("output");

    vx::SynthParams s;
    s.wave          = pi ("wave");
    s.pwm           = pf ("pwm");
    s.detune        = pf ("detune");
    s.subLevel      = pf ("sub");
    s.noiseLevel    = pf ("noise");
    s.octave        = pi ("octave");
    s.fineCents     = pf ("fine");
    s.attackMs      = pf ("attack");
    s.decayMs       = pf ("decay");
    s.sustain       = pf ("sustain");
    s.releaseMs     = pf ("release");
    s.glideMs       = pf ("glide");
    s.mono          = pf ("mono") > 0.5f;
    s.vibRate       = pf ("vibRate");
    s.vibDepthCents = pf ("vibDepth");
    s.vibDelayMs    = pf ("vibDelay");
    s.accentCents   = pf ("accent");
    s.chord         = pi ("chord");
    s.hold          = pf ("hold") > 0.5f;
    s.bendRange     = (float) pi ("bendRange");

    engine.setParams (v, s);
    for (int i = 0; i < vx::VocoderEngine::kMaxBands; ++i)
        engine.setBandUserGain (i, bandGains[(size_t) i].load());
}

void VX1010Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);
    pullParameters();

    if ((int) voiceBuf.size() < numSamples)
    {   // host sent a bigger block than announced - grow once (rare)
        const auto n = (size_t) numSamples;
        voiceBuf.resize (n); sideL.resize (n); sideR.resize (n); outL.resize (n); outR.resize (n);
    }

    // ---- gather inputs (copy first: inputs and outputs share channels). Raw pointers only, no allocation.
    auto busPtrs = [&] (bool isInput, int busIndex, float* (&ptr)[2]) -> int
    {
        if (busIndex >= getBusCount (isInput)) return 0;
        auto* bus = getBus (isInput, busIndex);
        if (bus == nullptr || ! bus->isEnabled()) return 0;
        const int n = juce::jmin (2, bus->getNumberOfChannels());
        for (int c = 0; c < n; ++c)
        {
            const int idx = getChannelIndexInProcessBlockBuffer (isInput, busIndex, c);
            if (idx < 0 || idx >= buffer.getNumChannels()) return c;
            ptr[c] = buffer.getWritePointer (idx);
        }
        return n;
    };

    float* mainCh[2] { nullptr, nullptr };
    float* sideCh[2] { nullptr, nullptr };
    const int nMain = busPtrs (true, 0, mainCh);
    const int nSide = busPtrs (true, 1, sideCh);

    const bool voiceFromSide = pi ("voiceIn") == 1 && nSide > 0;
    float** vSrc = voiceFromSide ? sideCh : mainCh;
    float** cSrc = voiceFromSide ? mainCh : sideCh;
    const int nV = voiceFromSide ? nSide : nMain;
    const int nC = voiceFromSide ? nMain : nSide;

    std::fill (voiceBuf.begin(), voiceBuf.begin() + numSamples, 0.0f);
    std::fill (sideL.begin(), sideL.begin() + numSamples, 0.0f);
    std::fill (sideR.begin(), sideR.begin() + numSamples, 0.0f);

    for (int c = 0; c < nV; ++c)
    {
        const float g = 1.0f / (float) nV;
        for (int i = 0; i < numSamples; ++i) voiceBuf[(size_t) i] += vSrc[c][i] * g;
    }
    if (nC > 0)
    {
        std::copy (cSrc[0], cSrc[0] + numSamples, sideL.begin());
        std::copy (cSrc[nC - 1], cSrc[nC - 1] + numSamples, sideR.begin());
    }

    // ---- render, split at MIDI events for sample-accurate notes
    auto& synth = engine.getSynth();
    int pos = 0;
    auto renderTo = [&] (int end)
    {
        if (end > pos)
            engine.process (voiceBuf.data() + pos, sideL.data() + pos, sideR.data() + pos,
                            outL.data() + pos, outR.data() + pos, end - pos);
        pos = end;
    };

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        renderTo (juce::jlimit (0, numSamples, meta.samplePosition));
        if (m.isNoteOn())                        synth.noteOn (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff())                  synth.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel())               synth.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) synth.allNotesOff();
    }
    renderTo (numSamples);

    // ---- write output
    float* outCh[2] { nullptr, nullptr };
    const int nOut = busPtrs (false, 0, outCh);
    for (int c = 0; c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, numSamples);
    if (nOut >= 2)
    {
        std::copy (outL.begin(), outL.begin() + numSamples, outCh[0]);
        std::copy (outR.begin(), outR.begin() + numSamples, outCh[1]);
    }
    else if (nOut == 1)
    {
        for (int i = 0; i < numSamples; ++i) outCh[0][i] = 0.5f * (outL[(size_t) i] + outR[(size_t) i]);
    }
}

// =============================================================================================
int VX1010Processor::getNumPrograms() { return (int) presets().size(); }

const juce::String VX1010Processor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, (int) presets().size()) ? juce::String (presets()[(size_t) index].name) : juce::String();
}

void VX1010Processor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentPreset = index;

    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (rp->getParameterID() != "voiceIn")
                rp->setValueNotifyingHost (rp->getDefaultValue());

    for (auto& kv : presets()[(size_t) index].values)
        if (auto* rp = apvts.getParameter (kv.first))
            rp->setValueNotifyingHost (rp->convertTo0to1 (kv.second));

    resetBandGains();
}

void VX1010Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    juce::String bands;
    for (auto& g : bandGains) bands << juce::String (g.load(), 3) << " ";
    state.setProperty ("bandCurve", bands.trim(), nullptr);
    state.setProperty ("preset", currentPreset, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void VX1010Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        if (! tree.isValid() || ! tree.hasType (apvts.state.getType())) return;

        juce::StringArray toks;
        toks.addTokens (tree.getProperty ("bandCurve").toString(), " ", "");
        for (int i = 0; i < juce::jmin (toks.size(), (int) bandGains.size()); ++i)
            setBandGain (i, toks[i].getFloatValue());
        currentPreset = (int) tree.getProperty ("preset", 0);
        apvts.replaceState (tree);
    }
}

juce::AudioProcessorEditor* VX1010Processor::createEditor() { return new VX1010Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VX1010Processor(); }
