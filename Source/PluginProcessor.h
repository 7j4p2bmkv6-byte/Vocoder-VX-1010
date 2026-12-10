// VX-1010 Vocoder - Norrsken instrument suite
#pragma once
#include <JuceHeader.h>
#include "VocoderEngine.h"

class VX1010Processor : public juce::AudioProcessor
{
public:
    VX1010Processor();
    ~VX1010Processor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::StringArray presetNames();

    // band curve drawn in the display (0..1.5 per slot)
    float getBandGain (int i) const          { return bandGains[(size_t) i].load(); }
    void  setBandGain (int i, float g)       { bandGains[(size_t) i].store (juce::jlimit (0.0f, 1.5f, g)); }
    void  resetBandGains()                   { for (auto& g : bandGains) g.store (1.0f); }

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    vx::VocoderEngine engine;

private:
    void pullParameters();
    float pf (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    int   pi (const char* id) const { return (int) std::lround (apvts.getRawParameterValue (id)->load()); }

    std::array<std::atomic<float>, vx::VocoderEngine::kMaxBands> bandGains;
    std::vector<float> voiceBuf, sideL, sideR, outL, outR;
    int currentPreset = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VX1010Processor)
};
