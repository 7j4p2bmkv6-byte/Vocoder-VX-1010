// Norrsken look & feel - shared aurora style for the Norrsken instrument suite
#pragma once
#include <JuceHeader.h>

namespace norrsken
{
namespace col
{
    const juce::Colour skyTop    { 0xff070b18 };
    const juce::Colour skyBottom { 0xff111a33 };
    const juce::Colour panel     { 0x0fffffff };
    const juce::Colour panelEdge { 0x2a7fe7d0 };
    const juce::Colour green     { 0xff3df5a6 };
    const juce::Colour teal      { 0xff2ec4e6 };
    const juce::Colour violet    { 0xff9b6bff };
    const juce::Colour pink      { 0xffff6fb5 };
    const juce::Colour text      { 0xffdde6ff };
    const juce::Colour textDim   { 0xff8492b8 };
    const juce::Colour knobBody  { 0xff1a2444 };
}

inline juce::ColourGradient auroraGradient (juce::Point<float> a, juce::Point<float> b)
{
    juce::ColourGradient g (col::green, a, col::violet, b, false);
    g.addColour (0.5, col::teal);
    return g;
}

class Look : public juce::LookAndFeel_V4
{
public:
    Look()
    {
        setColour (juce::ResizableWindow::backgroundColourId, col::skyTop);
        setColour (juce::Label::textColourId, col::text);
        setColour (juce::Slider::textBoxTextColourId, col::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, col::teal.withAlpha (0.4f));
        setColour (juce::ComboBox::backgroundColourId, col::knobBody);
        setColour (juce::ComboBox::textColourId, col::text);
        setColour (juce::ComboBox::outlineColourId, col::panelEdge);
        setColour (juce::ComboBox::arrowColourId, col::green);
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff0d1428));
        setColour (juce::PopupMenu::textColourId, col::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::teal.withAlpha (0.35f));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::TextButton::buttonColourId, col::knobBody);
        setColour (juce::TextButton::buttonOnColourId, col::green.withAlpha (0.85f));
        setColour (juce::TextButton::textColourOffId, col::text);
        setColour (juce::TextButton::textColourOnId, juce::Colour (0xff04110b));
        setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, col::green.withAlpha (0.7f));
        setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, col::teal.withAlpha (0.3f));
        setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffe9eefb));
        setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff0d1428));
        setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff6d7896));
        setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::black.withAlpha (0.4f));
        setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, col::knobBody);
        setColour (juce::MidiKeyboardComponent::upDownButtonArrowColourId, col::green);
    }

    juce::Font getLabelFont (juce::Label&) override        { return juce::Font (juce::FontOptions (11.5f)); }
    juce::Font getComboBoxFont (juce::ComboBox&) override  { return juce::Font (juce::FontOptions (13.0f)); }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override
    {
        return juce::Font (juce::FontOptions (juce::jmin (13.0f, (float) h * 0.55f), juce::Font::bold));
    }
    juce::Font getPopupMenuFont() override                 { return juce::Font (juce::FontOptions (14.0f)); }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
        const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto c = bounds.getCentre();
        const float angle = startAngle + pos * (endAngle - startAngle);
        const float track = juce::jmax (2.5f, r * 0.13f);

        // glow behind knob
        g.setColour (col::teal.withAlpha (s.isMouseOverOrDragging() ? 0.16f : 0.07f));
        g.fillEllipse (juce::Rectangle<float> (r * 2.2f, r * 2.2f).withCentre (c));

        // background track
        juce::Path bg;
        bg.addCentredArc (c.x, c.y, r - track, r - track, 0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colours::white.withAlpha (0.09f));
        g.strokePath (bg, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // value arc (bipolar params start from the centre)
        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r - track, r - track, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setGradientFill (auroraGradient ({ c.x - r, c.y + r }, { c.x + r, c.y - r }));
        g.strokePath (arc, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // knob body
        const float kr = r - track * 2.2f;
        juce::ColourGradient body (juce::Colour (0xff2a3866), c.x, c.y - kr, juce::Colour (0xff10182f), c.x, c.y + kr, false);
        g.setGradientFill (body);
        g.fillEllipse (juce::Rectangle<float> (kr * 2, kr * 2).withCentre (c));
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawEllipse (juce::Rectangle<float> (kr * 2, kr * 2).withCentre (c), 1.0f);

        // pointer
        const juce::Point<float> tip (c.x + (kr - 3.0f) * std::sin (angle), c.y - (kr - 3.0f) * std::cos (angle));
        const juce::Point<float> mid (c.x + kr * 0.35f * std::sin (angle), c.y - kr * 0.35f * std::cos (angle));
        g.setColour (col::green);
        g.drawLine (juce::Line<float> (mid, tip), 2.2f);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        g.setColour (findColour (juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (box.hasKeyboardFocus (true) ? col::teal : col::panelEdge.withAlpha (0.6f));
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        juce::Path p;
        const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
        p.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
        g.setColour (col::green);
        g.fillPath (p);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (6, 1, box.getWidth() - 24, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool on = b.getToggleState();
        if (on)
        {
            g.setColour (col::green.withAlpha (0.18f));
            g.fillRoundedRectangle (r.expanded (2.0f), 8.0f);
            g.setGradientFill (auroraGradient (r.getBottomLeft(), r.getTopRight()));
        }
        else
            g.setColour (col::knobBody.brighter (over ? 0.25f : 0.0f).darker (down ? 0.2f : 0.0f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (on ? juce::Colours::white.withAlpha (0.4f) : col::panelEdge.withAlpha (0.7f));
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
    }
};

// Panel with a caps title
inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title)
{
    g.setColour (col::panel);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (col::panelEdge);
    g.drawRoundedRectangle (r, 10.0f, 1.0f);

    auto t = r.removeFromTop (24.0f).reduced (12.0f, 0.0f);
    g.setGradientFill (auroraGradient (t.getTopLeft(), t.getTopRight()));
    g.fillRect (t.withHeight (2.0f).withY (t.getBottom() - 2.0f).withWidth (34.0f));
    g.setColour (col::text);
    g.setFont (juce::Font (juce::FontOptions (12.5f, juce::Font::bold)).withExtraKerningFactor (0.18f));
    g.drawText (title.toUpperCase(), t, juce::Justification::centredLeft);
}

// Night sky + aurora ribbons
inline void drawSky (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setGradientFill (juce::ColourGradient (col::skyTop, r.getX(), r.getY(), col::skyBottom, r.getX(), r.getBottom(), false));
    g.fillRect (r);

    juce::Random rnd (2026);
    for (int i = 0; i < 90; ++i)
    {
        const float x = r.getX() + rnd.nextFloat() * r.getWidth();
        const float y = r.getY() + rnd.nextFloat() * r.getHeight() * 0.55f;
        const float s = 0.6f + rnd.nextFloat() * 1.3f;
        g.setColour (juce::Colours::white.withAlpha (0.15f + rnd.nextFloat() * 0.45f));
        g.fillEllipse (x, y, s, s);
    }

    const juce::Colour ribbons[] = { col::green, col::teal, col::violet };
    for (int k = 0; k < 3; ++k)
    {
        juce::Path p;
        const float baseY = r.getY() + 30.0f + (float) k * 18.0f;
        p.startNewSubPath (r.getX(), baseY + 40.0f);
        for (float x = 0; x <= r.getWidth(); x += 20.0f)
            p.lineTo (r.getX() + x, baseY + 22.0f * std::sin (x * 0.006f + (float) k * 1.7f) + 10.0f * std::sin (x * 0.017f + (float) k));
        p.lineTo (r.getRight(), baseY + 110.0f);
        p.lineTo (r.getX(), baseY + 110.0f);
        p.closeSubPath();
        g.setGradientFill (juce::ColourGradient (ribbons[k].withAlpha (0.20f), r.getX(), baseY,
                                                 ribbons[k].withAlpha (0.0f), r.getX(), baseY + 110.0f, false));
        g.fillPath (p);
    }
}

// Vector Norrsken mark (used when no PNG logo is bundled)
inline void drawLogoMark (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (juce::Colour (0xff0d1428));
    g.fillRoundedRectangle (r, r.getHeight() * 0.22f);
    for (int k = 0; k < 3; ++k)
    {
        juce::Path p;
        const float y0 = r.getY() + r.getHeight() * (0.38f + 0.13f * (float) k);
        p.startNewSubPath (r.getX() + r.getWidth() * 0.15f, y0 + r.getHeight() * 0.12f);
        p.quadraticTo (r.getCentreX(), y0 - r.getHeight() * 0.28f, r.getRight() - r.getWidth() * 0.15f, y0 + r.getHeight() * 0.04f);
        const juce::Colour cc[] = { col::green, col::teal, col::violet };
        g.setColour (cc[k]);
        g.strokePath (p, juce::PathStrokeType (r.getHeight() * 0.075f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}
} // namespace norrsken
