// Dark obsidian / sandstone / smoked-glass look. Palette inspired by the band Tool's album-era colours
// (black, burnished gold, copper, verdigris, oxblood, bone) - geometry only, no logos or artwork.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace pal
{
const juce::Colour ink       { 0xff0b0908 };
const juce::Colour obsidian  { 0xff15110e };
const juce::Colour gold      { 0xffc9a24f };
const juce::Colour copper    { 0xffc07a45 };
const juce::Colour verdigris { 0xff5aa597 };
const juce::Colour bone      { 0xffe9dec8 };
const juce::Colour oxblood   { 0xff9a2222 };
const juce::Colour dim       { 0xff8f8170 };
}

namespace ui
{
juce::Font font (float size, bool bold = false, float kerning = 0.0f);
juce::Image sandstone (int w, int h);                       // procedurally generated, cached per size
juce::Path heptagram (juce::Rectangle<float> r);             // {7/3} star in a circle
void glassPanel (juce::Graphics&, juce::Rectangle<float> r, juce::Colour accent, const juce::String& title);
}

class ToolLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ToolLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return ui::font (13.0f, false, 0.06f); }
    juce::Font getPopupMenuFont() override { return ui::font (14.0f); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
};
