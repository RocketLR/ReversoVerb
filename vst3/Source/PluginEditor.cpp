#include "PluginEditor.h"

using namespace juce;

//==============================================================================
Knob::Knob (APVTS& s, const String& id, Colour accent, const String& label, const String& tooltip)
{
    auto* p = s.getParameter (id);
    name = label.toUpperCase();
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.22f, MathConstants<float>::pi * 2.78f, true);
    slider.setColour (Slider::rotarySliderFillColourId, accent);
    slider.setMouseDragSensitivity (220);
    slider.setVelocityBasedMode (false);
    slider.setTooltip (tooltip);
    addAndMakeVisible (slider);
    att = std::make_unique<APVTS::SliderAttachment> (s, id, slider);
    slider.setDoubleClickReturnValue (true, (double) p->convertFrom0to1 (p->getDefaultValue()));
    slider.onValueChange = [this] { repaint (0, slider.getBottom(), getWidth(), getHeight() - slider.getBottom()); };
}

void Knob::resized()
{
    auto r = getLocalBounds();
    const int d = jmin (r.getWidth(), r.getHeight() - 32);
    slider.setBounds (r.removeFromTop (d).withSizeKeepingCentre (d, d));
}

void Knob::paint (Graphics& g)
{
    auto r = getLocalBounds().withTop (slider.getBottom() + 2);
    g.setColour (pal::bone.withAlpha (0.85f));
    g.setFont (ui::font (10.5f, true, 0.22f));
    g.drawText (name, r.removeFromTop (14), Justification::centred, false);
    g.setColour (pal::dim);
    g.setFont (ui::font (11.0f));
    g.drawText (slider.getTextFromValue (slider.getValue()), r.removeFromTop (14), Justification::centred, false);
}

//==============================================================================
Segmented::Segmented (APVTS& s, const String& id, Colour accent)
{
    auto* p = dynamic_cast<AudioParameterChoice*> (s.getParameter (id));
    jassert (p != nullptr);
    for (int i = 0; i < p->choices.size(); ++i)
    {
        auto* b = buttons.add (new TextButton (p->choices[i]));
        b->setColour (TextButton::buttonOnColourId, accent);
        b->onClick = [this, i] { att->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    att = std::make_unique<ParameterAttachment> (*p, [this] (float v)
    {
        for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (i == roundToInt (v), dontSendNotification);
    });
    att->sendInitialUpdate();
}

void Segmented::resized()
{
    auto r = getLocalBounds();
    const int w = r.getWidth() / jmax (1, buttons.size());
    for (auto* b : buttons) b->setBounds (r.removeFromLeft (w).reduced (3, 0));
}

//==============================================================================
ParamView::ParamView (APVTS& s, StringArray ids)
{
    for (auto& id : ids) raw.push_back (s.getRawParameterValue (id));
    vals.assign (raw.size(), -1e9f);
    setInterceptsMouseClicks (false, false);
    timerCallback();
    startTimerHz (20);
}

void ParamView::timerCallback()
{
    bool changed = false;
    for (size_t i = 0; i < raw.size(); ++i)
    {
        const float x = raw[i]->load();
        if (std::abs (x - vals[i]) > 0.0f) { vals[i] = x; changed = true; }
    }
    if (changed) repaint();
}

//==============================================================================
GrainView::GrainView (APVTS& s) : ParamView (s, { ids::revXf, ids::revSwell, ids::revLen, ids::revSync, ids::revMix }) {}

void GrainView::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (pal::verdigris.withAlpha (0.18f));
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);

    const float xf = v (0) * 0.01f, sw = v (1) * 0.01f, mixAmt = v (4) * 0.01f;
    const auto plot = r.reduced (12.0f, 12.0f).withTrimmedTop (12.0f);
    const float grainW = plot.getWidth() / 3.6f;      // three grains, period = L

    // envelope of one head as function of age k/L (same law as the DSP: equal-power fades * swell)
    auto env = [&] (float u) -> float     // u in [0, 1 + xf]
    {
        const float hp = MathConstants<float>::halfPi;
        float gg = (xf > 0 && u < xf) ? std::sin (hp * u / xf) : 1.0f;
        if (u >= 1.0f) gg *= std::cos (hp * jmin (1.0f, (u - 1.0f) / jmax (xf, 1e-4f)));
        const float t = jmin (u, 1.0f);
        return gg * (1.0f - sw + sw * t * t);
    };

    for (int gi = 0; gi < 3; ++gi)
    {
        const float x0 = plot.getX() + (float) gi * grainW;
        Path p; p.startNewSubPath (x0, plot.getBottom());
        const int steps = 80;
        for (int k = 0; k <= steps; ++k)
        {
            const float u = (1.0f + xf) * (float) k / (float) steps;
            p.lineTo (x0 + u * grainW, plot.getBottom() - env (u) * plot.getHeight());
        }
        p.lineTo (x0 + (1.0f + xf) * grainW, plot.getBottom());
        p.closeSubPath();
        g.setGradientFill (ColourGradient (pal::verdigris.withAlpha (0.10f + 0.30f * mixAmt), 0, plot.getY(),
                                           pal::verdigris.withAlpha (0.02f), 0, plot.getBottom(), false));
        g.fillPath (p);
        g.setColour (pal::verdigris.withAlpha (0.85f));
        g.strokePath (p, PathStrokeType (1.4f));
        // "reversed" arrow inside the grain
        const float ay = plot.getBottom() - 10.0f, ax0 = x0 + grainW * 0.75f, ax1 = x0 + grainW * 0.30f;
        g.setColour (pal::bone.withAlpha (0.35f));
        g.drawArrow (Line<float> (ax0, ay, ax1, ay), 1.0f, 6.0f, 6.0f);
    }

    const bool synced = v (3) > 0.5f;
    g.setColour (pal::dim);
    g.setFont (ui::font (10.5f, false, 0.1f));
    g.drawText (synced ? "grain = " + kSyncNames[jlimit (0, kSyncNames.size() - 1, roundToInt (v (3)))] + " note"
                       : "grain = " + String (roundToInt (v (2))) + " ms",
                r.reduced (10, 5), Justification::topLeft);
}

//==============================================================================
SwellView::SwellView (APVTS& s) : ParamView (s, { ids::swCurve, ids::swLen, ids::swBlend }) {}

void SwellView::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (pal::copper.withAlpha (0.18f));
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);

    const auto plot = r.reduced (14.0f, 12.0f);
    const int nt = 24;
    const float curve = v (0), alpha = 0.35f + 0.65f * v (2) * 0.01f;
    for (int i = 0; i < nt; ++i)
    {
        const float t = (float) (i + 1) / (float) nt;
        const float x = plot.getX() + t * plot.getWidth() * 0.94f;
        const float hgt = std::pow (t, curve) * plot.getHeight();
        g.setColour (pal::copper.withAlpha (alpha * (0.45f + 0.55f * t)));
        g.fillRoundedRectangle (x - 2.0f, plot.getBottom() - hgt, 4.0f, hgt, 1.5f);
    }
    // abrupt cut-off marker
    const float cx = plot.getX() + plot.getWidth() * 0.965f;
    g.setColour (pal::bone.withAlpha (0.4f));
    for (float y = plot.getY(); y < plot.getBottom(); y += 6) g.drawVerticalLine ((int) cx, y, y + 3);
    g.setColour (pal::dim);
    g.setFont (ui::font (10.5f, false, 0.1f));
    g.drawText (String (roundToInt (v (1))) + " ms", r.reduced (10, 6), Justification::topLeft);
}

//==============================================================================
namespace layout
{
const Rectangle<float> reverb  { 20, 84, 600, 256 };
const Rectangle<float> swell   { 636, 84, 344, 256 };
const Rectangle<float> reverse { 20, 356, 600, 304 };
const Rectangle<float> output  { 636, 356, 344, 304 };
}

Content::Content (ReversoVerbProcessor& p)
    : proc (p), routing (p.apvts, ids::route, pal::verdigris), grain (p.apvts), swell (p.apvts)
{
    auto& s = p.apvts;
    auto add = [&] (const String& id, Colour c, Rectangle<int> b, const String& label, const String& tip)
    {
        auto* k = knobs.add (new Knob (s, id, c, label, tip));
        k->setBounds (b);
        addAndMakeVisible (k);
    };
    auto cell = [] (int x, int y, int w, int h) { return Rectangle<int> (x, y, w, h).reduced (6, 0); };

    // REVERB (4 x 2)
    const int rx = 30, cw = 145;
    add (ids::predelay,  pal::gold, cell (rx + 0 * cw, 118, cw, 104), "Pre-delay", "Gap between the note and the room");
    add (ids::size,      pal::gold, cell (rx + 1 * cw, 118, cw, 104), "Size", "Room size (glides smoothly)");
    add (ids::decay,     pal::gold, cell (rx + 2 * cw, 118, cw, 104), "Decay", "RT60 decay time");
    add (ids::damp,      pal::gold, cell (rx + 3 * cw, 118, cw, 104), "Damping", "How fast highs die in the tail (max = off)");
    add (ids::diffusion, pal::gold, cell (rx + 0 * cw, 226, cw, 104), "Diffusion", "Low = grainy echoes, high = smooth wash");
    add (ids::modDepth,  pal::gold, cell (rx + 1 * cw, 226, cw, 104), "Mod Depth", "Chorus in the tail");
    add (ids::modRate,   pal::gold, cell (rx + 2 * cw, 226, cw, 104), "Mod Rate", "Chorus speed");
    freeze.setTooltip ("Infinite sustain of what is in the reverb");
    freeze.setBounds (rx + 3 * cw + 22, 250, cw - 44, 32);
    addAndMakeVisible (freeze);
    freezeAtt = std::make_unique<APVTS::ButtonAttachment> (s, ids::freeze, freeze);

    // SWELL
    swell.setBounds (652, 116, 312, 92);
    addAndMakeVisible (swell);
    add (ids::swBlend, pal::copper, cell (650, 220, 105, 108), "Blend", "0 = hall, 100 = reverse-envelope swell verb");
    add (ids::swLen,   pal::copper, cell (755, 220, 105, 108), "Length", "Time until the swell is cut off");
    add (ids::swCurve, pal::copper, cell (860, 220, 105, 108), "Curve", "Low = even, high = silent then crescendo");

    // REVERSE
    routing.setBounds (34, 388, 572, 30);
    addAndMakeVisible (routing);
    grain.setBounds (40, 428, 440, 92);
    addAndMakeVisible (grain);
    sync.addItemList (kSyncNames, 1);
    sync.setTooltip ("Lock the grain length to the project tempo");
    sync.setBounds (494, 466, 106, 28);
    addAndMakeVisible (sync);
    syncAtt = std::make_unique<APVTS::ComboBoxAttachment> (s, ids::revSync, sync);
    const int vx = 34, vw = 95;
    add (ids::revMix,   pal::verdigris, cell (vx + 0 * vw, 532, vw, 110), "Mix", "0 = forward only, 100 = reversed only");
    add (ids::revLen,   pal::verdigris, cell (vx + 1 * vw, 532, vw, 110), "Length", "Length of each reversed grain");
    add (ids::revFb,    pal::verdigris, cell (vx + 2 * vw, 532, vw, 110), "Feedback", "Repeats (direction flips each pass)");
    add (ids::revXf,    pal::verdigris, cell (vx + 3 * vw, 532, vw, 110), "Crossfade", "Low = rhythmic/choppy, high = flowing");
    add (ids::revSwell, pal::verdigris, cell (vx + 4 * vw, 532, vw, 110), "Swell", "Each grain fades in and 'sucks' into the note");
    add (ids::revOff,   pal::verdigris, cell (vx + 5 * vw, 532, vw, 110), "Offset", "Offsets the right channel's grains");

    // OUTPUT
    add (ids::mix,     pal::bone, cell (650, 390, 105, 112), "Mix", "Dry stays full up to 50 %");
    add (ids::outDb,   pal::bone, cell (755, 390, 105, 112), "Output", "Output level");
    add (ids::width,   pal::bone, cell (860, 390, 105, 112), "Width", "0 = mono, 200 = extra wide");
    add (ids::lowCut,  pal::gold, cell (648, 524, 79, 104), "Low Cut", "Remove mud from the wet signal");
    add (ids::highCut, pal::gold, cell (727, 524, 79, 104), "High Cut", "Remove fizz from the wet signal");
    add (ids::duck,    pal::gold, cell (806, 524, 79, 104), "Ducking", "Lower the wet while you play");
    add (ids::duckRel, pal::gold, cell (885, 524, 79, 104), "Release", "How fast the wet comes back");

    // presets
    for (int i = 0; i < proc.getNumPrograms(); ++i) preset.addItem (proc.getProgramName (i), i + 1);
    preset.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    preset.onChange = [this] { proc.setCurrentProgram (preset.getSelectedId() - 1); };
    preset.setBounds (744, 24, 236, 30);
    addAndMakeVisible (preset);
}

void Content::renderBackground (float scale)
{
    bgScale = scale;
    const int pw = roundToInt (W * scale), ph = roundToInt (H * scale);
    bg = Image (Image::RGB, pw, ph, true);
    Graphics g (bg);
    g.addTransform (AffineTransform::scale (scale));

    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (ui::sandstone (W, H), Rectangle<float> (0, 0, (float) W, (float) H));   // generated once, design size

    // header
    const auto logo = Rectangle<float> (24, 16, 42, 42);
    g.setColour (pal::gold.withAlpha (0.18f));
    g.strokePath (ui::heptagram (logo.expanded (2)), PathStrokeType (4.0f));
    g.setColour (pal::gold);
    g.strokePath (ui::heptagram (logo), PathStrokeType (1.1f));
    g.setColour (pal::bone);
    g.setFont (ui::font (27.0f, false, 0.42f));
    g.drawText ("REVERSOVERB", Rectangle<float> (80, 13, 420, 32), Justification::centredLeft);
    g.setColour (pal::gold.withAlpha (0.8f));
    g.setFont (ui::font (10.5f, true, 0.55f));
    g.drawText ("REVERSE  ECHO  REVERB", Rectangle<float> (82, 44, 420, 14), Justification::centredLeft);
    g.setColour (pal::dim);
    g.setFont (ui::font (10.5f, true, 0.3f));
    g.drawText ("PRESET", Rectangle<float> (672, 24, 64, 30), Justification::centredRight);
    g.setGradientFill (ColourGradient (pal::gold.withAlpha (0.0f), 20, 0, pal::gold.withAlpha (0.35f), 500, 0, false));
    g.fillRect (Rectangle<float> (20, 70, 480, 1));
    g.setGradientFill (ColourGradient (pal::gold.withAlpha (0.35f), 500, 0, pal::gold.withAlpha (0.0f), 980, 0, false));
    g.fillRect (Rectangle<float> (500, 70, 480, 1));

    ui::glassPanel (g, layout::reverb,  pal::gold,      "Reverb");
    ui::glassPanel (g, layout::swell,   pal::copper,    "Swell Verb");
    ui::glassPanel (g, layout::reverse, pal::verdigris, "Reverse");
    ui::glassPanel (g, layout::output,  pal::bone,      "Output");

    g.setColour (pal::dim);
    g.setFont (ui::font (10.5f, true, 0.22f));
    g.drawText ("TEMPO SYNC", Rectangle<float> (494, 446, 106, 16), Justification::centred);
}

void Content::paint (Graphics& g)
{
    const float scale = (float) g.getInternalContext().getPhysicalPixelScaleFactor();
    if (bg.isNull() || std::abs (scale - bgScale) > 0.01f) renderBackground (scale);
    g.drawImage (bg, getLocalBounds().toFloat());
}

//==============================================================================
ReversoVerbEditor::ReversoVerbEditor (ReversoVerbProcessor& p)
    : AudioProcessorEditor (&p), content (p)
{
    setLookAndFeel (&lnf);
    content.setOpaque (true);
    addAndMakeVisible (content);
    setResizable (true, true);
    setResizeLimits (Content::W / 2, Content::H / 2, Content::W * 2, Content::H * 2);
    getConstrainer()->setFixedAspectRatio ((double) Content::W / Content::H);
    setSize (Content::W, Content::H);
}

ReversoVerbEditor::~ReversoVerbEditor()
{
    setLookAndFeel (nullptr);
}

void ReversoVerbEditor::resized()
{
    const float s = (float) getWidth() / (float) Content::W;
    content.setBounds (0, 0, Content::W, Content::H);
    content.setTransform (AffineTransform::scale (s));
}
