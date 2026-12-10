// VX-1010 Vocoder - Norrsken instrument suite
#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "NorrskenLook.h"
#include <map>

using APVTS = juce::AudioProcessorValueTreeState;

// ---- labelled knob -------------------------------------------------------------------------
struct VxKnob : public juce::Component
{
    VxKnob (APVTS& s, const juce::String& id, const juce::String& name)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 14);
        slider.setColour (juce::Slider::textBoxTextColourId, norrsken::col::textDim);
        label.setText (name, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setColour (juce::Label::textColourId, norrsken::col::text);
        addAndMakeVisible (slider);
        addAndMakeVisible (label);
        attachment = std::make_unique<APVTS::SliderAttachment> (s, id, slider);
        slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    }
    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (14));
        slider.setBounds (r);
    }
    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

// ---- labelled choice -----------------------------------------------------------------------
struct VxChoice : public juce::Component
{
    VxChoice (APVTS& s, const juce::String& id, const juce::String& name)
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id)))
            box.addItemList (c->choices, 1);
        label.setText (name, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centredLeft);
        label.setColour (juce::Label::textColourId, norrsken::col::textDim);
        addAndMakeVisible (box);
        addAndMakeVisible (label);
        attachment = std::make_unique<APVTS::ComboBoxAttachment> (s, id, box);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds (r.removeFromTop (15));
        box.setBounds (r.removeFromTop (24));
    }
    juce::ComboBox box;
    juce::Label label;
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};

// ---- toggle (pill button) ------------------------------------------------------------------
struct VxToggle : public juce::Component
{
    VxToggle (APVTS& s, const juce::String& id, const juce::String& name)
    {
        button.setButtonText (name);
        button.setClickingTogglesState (true);
        addAndMakeVisible (button);
        attachment = std::make_unique<APVTS::ButtonAttachment> (s, id, button);
    }
    void resized() override { button.setBounds (getLocalBounds().withSizeKeepingCentre (getWidth(), juce::jmin (getHeight(), 30))); }
    juce::TextButton button;
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

// ---- spectrum / band display ---------------------------------------------------------------
class BandDisplay : public juce::Component, private juce::Timer
{
public:
    explicit BandDisplay (VX1010Processor& p) : proc (p) { startTimerHz (30); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override        { lastIdx = -1; drawAt (e.position); }
    void mouseDrag (const juce::MouseEvent& e) override        { drawAt (e.position); }
    void mouseDoubleClick (const juce::MouseEvent&) override   { proc.resetBandGains(); repaint(); }

private:
    void timerCallback() override;
    void drawAt (juce::Point<float> pos);
    juce::Rectangle<float> plotArea() const;

    VX1010Processor& proc;
    std::array<float, vx::VocoderEngine::kMaxBands> shown {};
    float inShown = 0, outShown = 0, uvShown = 0;
    int lastIdx = -1;
    float lastGain = 1.0f;
};

// ---- editor ------------------------------------------------------------------------------
class VX1010Editor : public juce::AudioProcessorEditor
{
public:
    explicit VX1010Editor (VX1010Processor&);
    ~VX1010Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    VxKnob*   knob   (const juce::String& id, const juce::String& name);
    VxChoice* choice (const juce::String& id, const juce::String& name);
    VxToggle* toggle (const juce::String& id, const juce::String& name);
    void refreshPresetBox();

    norrsken::Look look;
    VX1010Processor& proc;

    juce::OwnedArray<juce::Component> owned;
    std::map<juce::String, juce::Component*> ctl;

    BandDisplay display;
    juce::MidiKeyboardComponent keyboard;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };
    juce::Image logo;

    juce::Rectangle<int> carrierPanel, synthPanel, vocoderPanel, outputPanel, headerArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VX1010Editor)
};
