// VX-1010 Vocoder - Norrsken instrument suite
#include "PluginEditor.h"
#if NORRSKEN_HAS_LOGO
 #include "BinaryData.h"
#endif

using namespace norrsken;

// =============================================================================================
// Band display
// =============================================================================================
juce::Rectangle<float> BandDisplay::plotArea() const
{
    auto r = getLocalBounds().toFloat().reduced (14.0f, 12.0f);
    r.removeFromRight (64.0f);     // meters
    r.removeFromTop (18.0f);       // caption
    r.removeFromBottom (16.0f);    // freq labels
    return r;
}

void BandDisplay::timerCallback()
{
    auto& e = proc.engine;
    for (size_t b = 0; b < shown.size(); ++b)
        shown[b] = juce::jmax (e.bandLevel[b], shown[b] * 0.82f);
    inShown  = juce::jmax (e.inputLevel,  inShown * 0.85f);
    outShown = juce::jmax (e.outputLevel, outShown * 0.85f);
    uvShown  = juce::jmax (e.unvoicedMeter, uvShown * 0.8f);
    repaint();
}

void BandDisplay::drawAt (juce::Point<float> pos)
{
    const auto p = plotArea();
    const int n = vx::VocoderEngine::kMaxBands;
    const int idx = juce::jlimit (0, n - 1, (int) std::lround ((pos.x - p.getX()) / p.getWidth() * (float) (n - 1)));
    const float gain = juce::jlimit (0.0f, 1.5f, (p.getBottom() - pos.y) / p.getHeight() * 1.5f);

    if (lastIdx >= 0 && lastIdx != idx)
    {   // fill the gap when dragging fast
        const int step = idx > lastIdx ? 1 : -1;
        for (int i = lastIdx; i != idx; i += step)
        {
            const float t = (float) (i - lastIdx) / (float) (idx - lastIdx);
            proc.setBandGain (i, lastGain + (gain - lastGain) * t);
        }
    }
    proc.setBandGain (idx, gain);
    lastIdx = idx; lastGain = gain;
    repaint();
}

void BandDisplay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xd0060a16));
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (col::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);

    const auto p = plotArea();
    const bool frozen = proc.apvts.getRawParameterValue ("freeze")->load() > 0.5f;
    const int  pitchSrc = (int) proc.apvts.getRawParameterValue ("pitchSrc")->load();
    const int  nb = juce::jlimit (8, vx::VocoderEngine::kMaxBands, proc.engine.activeBands);

    // caption
    g.setFont (juce::Font (juce::FontOptions (11.5f, juce::Font::bold)).withExtraKerningFactor (0.15f));
    g.setColour (col::text);
    g.drawText ("SPECTRUM", juce::Rectangle<float> (p.getX(), r.getY() + 8.0f, 100.0f, 16.0f), juce::Justification::centredLeft);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.setColour (col::textDim);
    g.drawText (juce::String (nb) + " bands  -  drag to shape the band levels, double-click to reset",
                juce::Rectangle<float> (p.getX() + 86.0f, r.getY() + 8.0f, 420.0f, 16.0f), juce::Justification::centredLeft);

    // grid
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    for (int k = 1; k < 4; ++k)
        g.drawHorizontalLine ((int) (p.getY() + p.getHeight() * (float) k / 4.0f), p.getX(), p.getRight());

    // bars
    const float bw = p.getWidth() / (float) nb;
    for (int b = 0; b < nb; ++b)
    {
        const float db = 20.0f * std::log10 (shown[(size_t) b] + 1e-6f);
        const float norm = juce::jlimit (0.0f, 1.0f, juce::jmap (db, -66.0f, -6.0f, 0.0f, 1.0f));
        auto bar = juce::Rectangle<float> (p.getX() + (float) b * bw + bw * 0.14f, p.getBottom() - p.getHeight() * norm,
                                           bw * 0.72f, p.getHeight() * norm);
        juce::ColourGradient grad (col::green, 0.0f, p.getBottom(), col::violet, 0.0f, p.getY(), false);
        grad.addColour (0.5, col::teal);
        g.setGradientFill (grad);
        g.setOpacity (frozen ? 0.55f : 0.9f);
        g.fillRoundedRectangle (bar, juce::jmin (3.0f, bw * 0.2f));
        g.setOpacity (1.0f);
        if (norm > 0.02f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.fillRect (bar.withHeight (1.5f));
        }
    }

    // user band curve (40 points across the range)
    const int n = vx::VocoderEngine::kMaxBands;
    juce::Path curve;
    for (int i = 0; i < n; ++i)
    {
        const float x = p.getX() + p.getWidth() * (float) i / (float) (n - 1);
        const float y = p.getBottom() - p.getHeight() * proc.getBandGain (i) / 1.5f;
        if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
    }
    const float unityY = p.getBottom() - p.getHeight() / 1.5f;
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    const float dash[] = { 4.0f, 4.0f };
    g.drawDashedLine (juce::Line<float> (p.getX(), unityY, p.getRight(), unityY), dash, 2, 1.0f);
    g.setColour (col::pink.withAlpha (0.25f));
    g.strokePath (curve, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::pink.withAlpha (0.9f));
    g.strokePath (curve, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // frequency labels
    g.setFont (juce::Font (juce::FontOptions (10.5f)));
    g.setColour (col::textDim);
    auto hzText = [] (float hz) { return hz >= 1000.0f ? juce::String (hz / 1000.0f, 1) + " kHz" : juce::String ((int) hz) + " Hz"; };
    const float lo = proc.apvts.getRawParameterValue ("loHz")->load();
    const float hi = proc.apvts.getRawParameterValue ("hiHz")->load();
    g.drawText (hzText (lo), juce::Rectangle<float> (p.getX(), p.getBottom() + 2.0f, 80.0f, 14.0f), juce::Justification::centredLeft);
    g.drawText (hzText (hi), juce::Rectangle<float> (p.getRight() - 80.0f, p.getBottom() + 2.0f, 80.0f, 14.0f), juce::Justification::centredRight);

    // status badges (top right of plot)
    auto badge = [&g] (juce::Rectangle<float> b, const juce::String& t, juce::Colour c, bool on)
    {
        g.setColour (on ? c.withAlpha (0.25f) : juce::Colours::white.withAlpha (0.04f));
        g.fillRoundedRectangle (b, 4.0f);
        g.setColour (on ? c : col::textDim.withAlpha (0.6f));
        g.drawRoundedRectangle (b, 4.0f, 1.0f);
        g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)));
        g.drawText (t, b, juce::Justification::centred);
    };
    auto bx = juce::Rectangle<float> (p.getRight() - 70.0f, r.getY() + 7.0f, 70.0f, 17.0f);
    badge (bx, "FROZEN", col::teal, frozen);
    bx.translate (-78.0f, 0.0f);
    badge (bx, "UNVOICED", col::pink, uvShown > 0.3f);
    bx.translate (-108.0f, 0.0f);
    bx.setWidth (100.0f);
    juce::String pitchText = pitchSrc == 0 ? juce::String ("KEYBOARD")
                           : (pitchSrc == 2 ? "ROBOT " + juce::MidiMessage::getMidiNoteName ((int) proc.apvts.getRawParameterValue ("robotNote")->load(), true, true, 3)
                                            : juce::String ("TRACK ---"));
    if (pitchSrc == 1 && proc.engine.detectedHz > 0.0f)
        pitchText = "TRACK " + juce::MidiMessage::getMidiNoteName ((int) std::lround (vx::hzToMidi (proc.engine.detectedHz)), true, true, 3);
    badge (bx, pitchText, col::green, pitchSrc != 0);

    // meters
    auto m = getLocalBounds().toFloat().reduced (14.0f, 12.0f).removeFromRight (52.0f);
    m.removeFromTop (18.0f);
    auto labels = m.removeFromBottom (16.0f);
    auto drawMeter = [&g] (juce::Rectangle<float> a, float lvl)
    {
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillRoundedRectangle (a, 3.0f);
        const float db = 20.0f * std::log10 (lvl + 1e-6f);
        const float norm = juce::jlimit (0.0f, 1.0f, juce::jmap (db, -54.0f, 0.0f, 0.0f, 1.0f));
        auto f = a.withTop (a.getBottom() - a.getHeight() * norm);
        juce::ColourGradient grad (col::green, 0.0f, a.getBottom(), col::pink, 0.0f, a.getY(), false);
        grad.addColour (0.7, col::teal);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (f, 3.0f);
    };
    auto inM = m.removeFromLeft (20.0f);
    m.removeFromLeft (12.0f);
    auto outM = m.removeFromLeft (20.0f);
    drawMeter (inM, inShown);
    drawMeter (outM, outShown);
    g.setColour (col::textDim);
    g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
    g.drawText ("MIC", labels.withX (inM.getX() - 6.0f).withWidth (32.0f), juce::Justification::centred);
    g.drawText ("OUT", labels.withX (outM.getX() - 6.0f).withWidth (32.0f), juce::Justification::centred);

    if (frozen)
    {   // icy veil
        g.setColour (col::teal.withAlpha (0.06f));
        g.fillRoundedRectangle (p, 6.0f);
    }
}

// =============================================================================================
// Editor
// =============================================================================================
VxKnob* VX1010Editor::knob (const juce::String& id, const juce::String& name)
{
    auto* k = new VxKnob (proc.apvts, id, name);
    owned.add (k);
    addAndMakeVisible (k);
    ctl[id] = k;
    return k;
}
VxChoice* VX1010Editor::choice (const juce::String& id, const juce::String& name)
{
    auto* c = new VxChoice (proc.apvts, id, name);
    owned.add (c);
    addAndMakeVisible (c);
    ctl[id] = c;
    return c;
}
VxToggle* VX1010Editor::toggle (const juce::String& id, const juce::String& name)
{
    auto* t = new VxToggle (proc.apvts, id, name);
    owned.add (t);
    addAndMakeVisible (t);
    ctl[id] = t;
    return t;
}

VX1010Editor::VX1010Editor (VX1010Processor& p)
    : AudioProcessorEditor (&p), proc (p), display (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&look);

    // carrier
    choice ("carrierSrc", "Carrier");   choice ("pitchSrc", "Pitch Source");
    choice ("wave", "Wave");            choice ("scale", "Scale");
    choice ("key", "Key");              choice ("voiceIn", "Voice Input");
    knob ("pwm", "PWM"); knob ("detune", "Detune"); knob ("sub", "Sub"); knob ("noise", "Noise");
    knob ("octave", "Octave"); knob ("fine", "Fine"); knob ("bendRange", "Bend"); knob ("robotNote", "Robot Note");

    // play
    knob ("attack", "Attack"); knob ("decay", "Decay"); knob ("sustain", "Sustain"); knob ("release", "Release");
    knob ("glide", "Glide"); knob ("vibRate", "Vib Rate"); knob ("vibDepth", "Vib Depth"); knob ("vibDelay", "Vib Delay");
    knob ("accent", "Accent"); choice ("chord", "Chord Memory");
    toggle ("mono", "MONO"); toggle ("hold", "HOLD");

    // vocoder
    knob ("bands", "Bands"); knob ("loHz", "Low"); knob ("hiHz", "High"); knob ("width", "Width");
    choice ("filterMode", "Filters");
    knob ("envAtt", "Attack"); knob ("envRel", "Release"); knob ("formant", "Formant"); knob ("shift", "Band Shift");
    knob ("enhance", "Enhance");
    knob ("uvSens", "Sibilance"); knob ("uvLevel", "Sib. Level"); toggle ("flip", "FLIP");

    // mic & output
    knob ("inGain", "Mic Gain"); knob ("gate", "Gate"); knob ("dry", "Dry Voice");
    knob ("ensemble", "Ensemble"); knob ("spread", "Spread"); knob ("bleed", "Bleed");
    knob ("output", "Output");
    toggle ("freeze", "FREEZE");

    addAndMakeVisible (display);

    keyboard.setAvailableRange (24, 108);
    keyboard.setLowestVisibleKey (36);
    keyboard.setScrollButtonsVisible (true);
    addAndMakeVisible (keyboard);

    presetBox.addItemList (VX1010Processor::presetNames(), 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedItemIndex()); };
    prevBtn.onClick = [this] { presetBox.setSelectedItemIndex (juce::jmax (0, presetBox.getSelectedItemIndex() - 1)); };
    nextBtn.onClick = [this] { presetBox.setSelectedItemIndex (juce::jmin (presetBox.getNumItems() - 1, presetBox.getSelectedItemIndex() + 1)); };
    addAndMakeVisible (presetBox);
    addAndMakeVisible (prevBtn);
    addAndMakeVisible (nextBtn);

#if NORRSKEN_HAS_LOGO
    logo = juce::ImageCache::getFromMemory (BinaryData::norrsken_logo_png, BinaryData::norrsken_logo_pngSize);
#endif

    setSize (1180, 700);
}

VX1010Editor::~VX1010Editor()
{
    setLookAndFeel (nullptr);
}

void VX1010Editor::refreshPresetBox()
{
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), juce::dontSendNotification);
}

void VX1010Editor::paint (juce::Graphics& g)
{
    drawSky (g, getLocalBounds().toFloat());

    // header: logo + title
    auto h = headerArea.toFloat();
    auto logoArea = h.removeFromLeft (46.0f).withSizeKeepingCentre (42.0f, 42.0f);
    if (logo.isValid())
        g.drawImage (logo, logoArea, juce::RectanglePlacement::centred);
    else
        drawLogoMark (g, logoArea);

    h.removeFromLeft (12.0f);
    g.setColour (col::textDim);
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)).withExtraKerningFactor (0.45f));
    g.drawText ("NORRSKEN", h.withHeight (16.0f).withY (h.getY() + 6.0f), juce::Justification::centredLeft);

    auto titleArea = h.withTrimmedTop (18.0f).withWidth (190.0f);
    g.setGradientFill (auroraGradient (titleArea.getBottomLeft(), titleArea.getTopRight()));
    g.setFont (juce::Font (juce::FontOptions (28.0f, juce::Font::bold)).withExtraKerningFactor (0.06f));
    g.drawText ("VX-1010", titleArea, juce::Justification::centredLeft);
    g.setColour (col::text);
    g.setFont (juce::Font (juce::FontOptions (14.0f)).withExtraKerningFactor (0.35f));
    g.drawText ("VOCODER", h.withTrimmedTop (18.0f).withTrimmedLeft (140.0f).withWidth (140.0f), juce::Justification::centredLeft);

    drawPanel (g, carrierPanel.toFloat(), "Carrier");
    drawPanel (g, synthPanel.toFloat(),   "Play");
    drawPanel (g, vocoderPanel.toFloat(), "Vocoder");
    drawPanel (g, outputPanel.toFloat(),  "Mic & Output");
}

void VX1010Editor::resized()
{
    auto area = getLocalBounds().reduced (16, 0);
    headerArea = area.removeFromTop (62).reduced (0, 6);

    // preset selector in header
    {
        auto pr = headerArea.withTrimmedLeft (headerArea.getWidth() - 330).withSizeKeepingCentre (330, 28);
        nextBtn.setBounds (pr.removeFromRight (28));
        pr.removeFromRight (4);
        prevBtn.setBounds (pr.removeFromLeft (28));
        pr.removeFromLeft (4);
        presetBox.setBounds (pr);
    }

    display.setBounds (area.removeFromTop (186));
    area.removeFromTop (10);

    auto kb = area.removeFromBottom (82);
    area.removeFromBottom (10);
    keyboard.setBounds (kb.withTrimmedBottom (14));
    keyboard.setKeyWidth (juce::jmax (12.0f, (float) kb.getWidth() / 43.0f));

    auto panels = area;
    carrierPanel = panels.removeFromLeft (262); panels.removeFromLeft (10);
    synthPanel   = panels.removeFromLeft (300); panels.removeFromLeft (10);
    vocoderPanel = panels.removeFromLeft (340); panels.removeFromLeft (10);
    outputPanel  = panels;

    const int rowH = 84;
    auto place = [this] (juce::Rectangle<int> panel, int cols, int y, int h, int col, int span, const juce::String& id)
    {
        auto inner = panel.reduced (10, 0);
        const float cw = (float) inner.getWidth() / (float) cols;
        juce::Rectangle<int> r ((int) ((float) inner.getX() + cw * (float) col), y, (int) (cw * (float) span), h);
        if (auto* c = ctl[id]) c->setBounds (r.reduced (3, 0));
    };

    // ---- carrier: 2 cols of choices, then 4-col knobs
    {
        auto p = carrierPanel; int y = p.getY() + 30;
        place (p, 2, y, 42, 0, 1, "carrierSrc"); place (p, 2, y, 42, 1, 1, "pitchSrc"); y += 46;
        place (p, 2, y, 42, 0, 1, "wave");       place (p, 2, y, 42, 1, 1, "voiceIn");  y += 46;
        place (p, 2, y, 42, 0, 1, "scale");      place (p, 2, y, 42, 1, 1, "key");      y += 50;
        place (p, 4, y, 78, 0, 1, "pwm"); place (p, 4, y, 78, 1, 1, "detune"); place (p, 4, y, 78, 2, 1, "sub"); place (p, 4, y, 78, 3, 1, "noise"); y += 80;
        place (p, 4, y, 78, 0, 1, "octave"); place (p, 4, y, 78, 1, 1, "fine"); place (p, 4, y, 78, 2, 1, "bendRange"); place (p, 4, y, 78, 3, 1, "robotNote");
    }
    // ---- play
    {
        auto p = synthPanel; int y = p.getY() + 30;
        place (p, 4, y, rowH, 0, 1, "attack"); place (p, 4, y, rowH, 1, 1, "decay"); place (p, 4, y, rowH, 2, 1, "sustain"); place (p, 4, y, rowH, 3, 1, "release"); y += rowH + 4;
        place (p, 4, y, rowH, 0, 1, "glide"); place (p, 4, y, rowH, 1, 1, "vibRate"); place (p, 4, y, rowH, 2, 1, "vibDepth"); place (p, 4, y, rowH, 3, 1, "vibDelay"); y += rowH + 4;
        place (p, 4, y, rowH, 0, 1, "accent");
        place (p, 4, y + 4, 42, 1, 3, "chord");
        place (p, 4, y + 50, 30, 1, 1, "mono"); place (p, 4, y + 50, 30, 2, 1, "hold");
    }
    // ---- vocoder: 5 cols
    {
        auto p = vocoderPanel; int y = p.getY() + 30;
        place (p, 5, y, rowH, 0, 1, "bands"); place (p, 5, y, rowH, 1, 1, "loHz"); place (p, 5, y, rowH, 2, 1, "hiHz"); place (p, 5, y, rowH, 3, 1, "width"); place (p, 5, y, rowH, 4, 1, "enhance"); y += rowH + 4;
        place (p, 5, y, rowH, 0, 1, "envAtt"); place (p, 5, y, rowH, 1, 1, "envRel"); place (p, 5, y, rowH, 2, 1, "formant"); place (p, 5, y, rowH, 3, 1, "shift"); place (p, 5, y, rowH, 4, 1, "uvSens"); y += rowH + 4;
        place (p, 5, y, rowH, 0, 1, "uvLevel");
        place (p, 5, y + 4, 42, 1, 2, "filterMode");
        place (p, 5, y + 50, 30, 1, 1, "flip");
    }
    // ---- mic & output: 3 cols
    {
        auto p = outputPanel; int y = p.getY() + 30;
        place (p, 3, y, rowH, 0, 1, "inGain"); place (p, 3, y, rowH, 1, 1, "gate"); place (p, 3, y, rowH, 2, 1, "dry"); y += rowH + 4;
        place (p, 3, y, rowH, 0, 1, "ensemble"); place (p, 3, y, rowH, 1, 1, "spread"); place (p, 3, y, rowH, 2, 1, "bleed"); y += rowH + 4;
        place (p, 3, y, rowH, 0, 1, "output");
        place (p, 3, y + 18, 44, 1, 2, "freeze");
    }
}
