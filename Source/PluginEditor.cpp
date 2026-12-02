#include "PluginEditor.h"

namespace
{
const juce::Colour kBg      { 0xff0d1219 };
const juce::Colour kPanel   { 0xff141b24 };
const juce::Colour kAccent  { 0xff2e9bff };
const juce::Colour kDim     { 0xff2a3745 };
const juce::Colour kText    { 0xffaab6c3 };
const juce::Colour kBright  { 0xffe6edf5 };

// keyswitch note names in FL Studio's convention (C5 = MIDI 60)
const char* const kKeyNames[erhu::kNumArticulations] = { "C2", "C#2", "D2", "D#2", "E2" };
}

ErhuLookAndFeel::ErhuLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, kText);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, kText);
    setColour (juce::ToggleButton::textColourId, kText);
    setColour (juce::ToggleButton::tickColourId, kAccent);
    setColour (juce::TextButton::textColourOffId, kText);
    setColour (juce::TextButton::textColourOnId, kBright);
}

void ErhuLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float a0, float a1, juce::Slider& s)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = a0 + pos * (a1 - a0);

    g.setColour (juce::Colour (0xff1a232e));
    g.fillEllipse (c.x - r * 0.78f, c.y - r * 0.78f, r * 1.56f, r * 1.56f);

    const juce::PathStrokeType stroke (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path track;
    track.addCentredArc (c.x, c.y, r, r, 0.0f, a0, a1, true);
    g.setColour (kDim);
    g.strokePath (track, stroke);

    juce::Path value;
    value.addCentredArc (c.x, c.y, r, r, 0.0f, a0, angle, true);
    g.setColour (s.isEnabled() ? kAccent : kDim);
    g.strokePath (value, stroke);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -r * 0.72f, 3.0f, r * 0.40f, 1.5f);
    g.setColour (kBright);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

// ---------------------------------------------------------------------------------------------

ErhuEditor::ErhuEditor (ErhuProcessor& p) : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&laf);

    // row 1: bow & tone
    addKnob ("pressure",   "PRESSURE");
    addKnob ("bowPos",     "BOW POS");
    addKnob ("brightness", "BRIGHT");
    addKnob ("body",       "BODY");
    addKnob ("noise",      "BOW NOISE");
    addKnob ("human",      "HUMAN");
    // row 2: vibrato & slides
    addKnob ("vibAuto",    "VIB DEPTH (ct)");
    addKnob ("vibRate",    "VIB RATE (Hz)");
    addKnob ("vibDelay",   "VIB DELAY (s)");
    addKnob ("porta",      "PORTAMENTO (s)");
    addKnob ("scoopC",     "SCOOP (ct)");
    addKnob ("scoopT",     "SCOOP TIME (s)");
    // row 3: articulation & envelope
    addKnob ("trem",       "TREMOLO (/s)");
    addKnob ("bend",       "BEND (st)");
    addKnob ("attack",     "ATTACK (s)");
    addKnob ("release",    "RELEASE (s)");
    addKnob ("master",     "MASTER (dB)");

    addAndMakeVisible (legatoButton);
    legatoAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, "legato", legatoButton);

    for (int i = 0; i < erhu::kNumArticulations; ++i)
    {
        auto* b = artButtons.add (new juce::TextButton (juce::String (erhu::kArticulationNames[i]).toUpperCase()
                                                        + "   [" + kKeyNames[i] + "]"));
        b->onClick = [this, i] { processor.uiArticulationRequest.store (i); };
        addAndMakeVisible (b);
    }

    setSize (960, 700);
    startTimerHz (30);
    timerCallback();
}

ErhuEditor::~ErhuEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ErhuEditor::addKnob (const char* paramId, const char* text)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 16);
    k->slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    k->label.setText (text, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (juce::Font (juce::FontOptions (12.0f)));
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, paramId, k->slider);
    knobs.push_back (std::move (k));
}

void ErhuEditor::timerCallback()
{
    const int a = processor.activeArticulation.load();
    if (a == shownArticulation) return;
    shownArticulation = a;
    for (int i = 0; i < artButtons.size(); ++i)
    {
        artButtons[i]->setColour (juce::TextButton::buttonColourId, i == a ? kAccent : kPanel);
        artButtons[i]->setColour (juce::TextButton::textColourOffId, i == a ? kBright : kText);
    }
    repaint();
}

void ErhuEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);

    // banner
    juce::ColourGradient grad (juce::Colour (0xff1a2531), 0.0f, 0.0f, kBg, 0.0f, 120.0f, false);
    g.setGradientFill (grad);
    g.fillRect (0, 0, getWidth(), 120);

    g.setColour (kBright);
    g.setFont (juce::Font (juce::FontOptions (26.0f)));
    g.drawText ("ERHU  PHYSICAL", 0, 10, getWidth(), 34, juce::Justification::centred);
    g.setColour (kText);
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.drawText ("physical-modelling bowed string", 0, 42, getWidth(), 16, juce::Justification::centred);

    // stylised erhu: neck, pegs, strings, python-skin body
    const float cy = 88.0f;
    g.setColour (juce::Colour (0xff3a2a22));
    g.fillRoundedRectangle (150.0f, cy - 4.0f, 560.0f, 8.0f, 3.0f);
    g.setColour (juce::Colour (0xff6b5646));
    g.fillEllipse (130.0f, cy - 9.0f, 14.0f, 18.0f);
    g.fillEllipse (150.0f, cy - 12.0f, 10.0f, 14.0f);
    juce::Path hex;
    hex.addPolygon (juce::Point<float> (745.0f, cy), 6, 30.0f, juce::MathConstants<float>::pi / 6.0f);
    g.setColour (juce::Colour (0xff4a3a2e));
    g.fillPath (hex);
    g.setColour (juce::Colour (0xff8a7a62));
    g.strokePath (hex, juce::PathStrokeType (2.0f));
    g.setColour (juce::Colour (0x88c8d4e0));
    g.drawLine (155.0f, cy - 1.5f, 745.0f, cy - 1.5f, 1.0f);
    g.drawLine (155.0f, cy + 1.5f, 745.0f, cy + 1.5f, 1.0f);

    // group headings
    g.setColour (kText);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.drawText ("ARTICULATION  (keyswitch notes, or click)", 24, 128, 400, 14, juce::Justification::left);
    g.drawText ("BOW & TONE", 24, 228, 300, 14, juce::Justification::left);
    g.drawText ("VIBRATO & SLIDES", 24, 378, 300, 14, juce::Justification::left);
    g.drawText ("ARTICULATION & ENVELOPE", 24, 528, 300, 14, juce::Justification::left);
}

void ErhuEditor::resized()
{
    // articulation buttons
    {
        auto row = juce::Rectangle<int> (24, 146, getWidth() - 48, 40);
        const int w = row.getWidth() / erhu::kNumArticulations;
        for (auto* b : artButtons) b->setBounds (row.removeFromLeft (w).reduced (4, 0));
    }

    // three rows of six knobs
    const int colW = (getWidth() - 48) / 6;
    const int rowTop[3] = { 246, 396, 546 };
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const int r = (int) i / 6, c = (int) i % 6;
        juce::Rectangle<int> cell (24 + c * colW, rowTop[r], colW, 132);
        knobs[i]->label.setBounds (cell.removeFromTop (16));
        knobs[i]->slider.setBounds (cell);
    }
    legatoButton.setBounds (24 + 5 * colW + 30, rowTop[2] + 50, colW - 40, 30);
}
