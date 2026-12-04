#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "ToolLookAndFeel.h"

using APVTS = juce::AudioProcessorValueTreeState;

//==============================================================================
class Knob : public juce::Component
{
public:
    Knob (APVTS&, const juce::String& id, juce::Colour accent, const juce::String& label, const juce::String& tooltip);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    juce::Slider slider;
    std::unique_ptr<APVTS::SliderAttachment> att;
    juce::String name;
};

// Segmented selector bound to a choice parameter.
class Segmented : public juce::Component
{
public:
    Segmented (APVTS&, const juce::String& id, juce::Colour accent);
    void resized() override;
private:
    juce::OwnedArray<juce::TextButton> buttons;
    std::unique_ptr<juce::ParameterAttachment> att;
};

// Polls a few raw parameter values at 20 Hz and repaints only when they changed.
class ParamView : public juce::Component, private juce::Timer
{
public:
    ParamView (APVTS&, juce::StringArray ids);
protected:
    float v (int i) const { return vals[(size_t) i]; }
private:
    void timerCallback() override;
    std::vector<std::atomic<float>*> raw; std::vector<float> vals;
};

class GrainView : public ParamView   // reverse grain envelope: crossfade + swell shape + length
{
public:
    explicit GrainView (APVTS& s);
    void paint (juce::Graphics&) override;
};

class SwellView : public ParamView   // swell-verb tap pattern
{
public:
    explicit SwellView (APVTS& s);
    void paint (juce::Graphics&) override;
};

//==============================================================================
class Content : public juce::Component
{
public:
    static constexpr int W = 1000, H = 680;
    explicit Content (ReversoVerbProcessor&);
    void paint (juce::Graphics&) override;
private:
    void renderBackground (float scale);
    ReversoVerbProcessor& proc;
    juce::Image bg; float bgScale = 0;
    juce::OwnedArray<Knob> knobs;
    juce::ToggleButton freeze { "Freeze" };
    std::unique_ptr<APVTS::ButtonAttachment> freezeAtt;
    Segmented routing;
    juce::ComboBox sync, preset;
    std::unique_ptr<APVTS::ComboBoxAttachment> syncAtt;
    GrainView grain; SwellView swell;
};

class ReversoVerbEditor : public juce::AudioProcessorEditor
{
public:
    explicit ReversoVerbEditor (ReversoVerbProcessor&);
    ~ReversoVerbEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (pal::ink); }
private:
    ToolLookAndFeel lnf;
    juce::TooltipWindow tips { this, 600 };
    Content content;
};
