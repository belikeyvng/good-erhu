#include "PluginEditor.h"
#include <cmath>

using namespace erhuui;

namespace
{
constexpr float kCellW = (1044.0f - 30.0f) / 9.0f;      // 9 knob cells + a 30 px gap between groups
constexpr int kRowY[2] = { 294, 404 };

float colX (int row, int col)
{
    const int split = (row == 0) ? 6 : 4;
    return 28.0f + (float) col * kCellW + (col >= split ? 30.0f : 0.0f);
}
}

// ============================================================================ look and feel
ErhuLookAndFeel::ErhuLookAndFeel()
{
    setColour (juce::Label::textColourId, kCream);
    setColour (juce::TextButton::textColourOffId, kCream);
    setColour (juce::TextButton::textColourOnId, kTeal);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff0b2420));
    setColour (juce::ComboBox::textColourId, kTeal);
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff1f4a43));
    setColour (juce::ComboBox::arrowColourId, kTeal);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff0b2420));
    setColour (juce::PopupMenu::textColourId, kCream);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff1f4a43));
    setColour (juce::PopupMenu::highlightedTextColourId, kTeal);
    setColour (juce::Slider::trackColourId, kTeal);
    setColour (juce::Slider::thumbColourId, juce::Colour (0xffd6a56b));
    setColour (juce::Slider::backgroundColourId, juce::Colour (0xff2b1a0f));
}

void ErhuLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float a0, float a1, juce::Slider& s)
{
    const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = a0 + pos * (a1 - a0);

    // tick dots around the knob
    g.setColour (juce::Colour (0xff3d6b62));
    for (int i = 0; i <= 10; ++i)
    {
        const float t = a0 + (a1 - a0) * (float) i / 10.0f;
        g.fillEllipse (c.x + std::sin (t) * r * 1.0f - 1.0f, c.y - std::cos (t) * r * 1.0f - 1.0f, 2.0f, 2.0f);
    }

    // value ring
    const juce::PathStrokeType stroke (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path track, value;
    track.addCentredArc (c.x, c.y, r * 0.86f, r * 0.86f, 0.0f, a0, a1, true);
    value.addCentredArc (c.x, c.y, r * 0.86f, r * 0.86f, 0.0f, a0, angle, true);
    g.setColour (juce::Colour (0xff1b3a35));
    g.strokePath (track, stroke);
    g.setColour (s.isEnabled() ? kTeal : juce::Colour (0xff1b3a35));
    g.strokePath (value, stroke);

    // bronze disc
    const float dr = r * 0.66f;
    juce::ColourGradient disc (juce::Colour (0xffe0b27a), c.x - dr * 0.4f, c.y - dr * 0.5f,
                               juce::Colour (0xff6a3f1f), c.x + dr * 0.7f, c.y + dr * 0.8f, true);
    g.setGradientFill (disc);
    g.fillEllipse (c.x - dr, c.y - dr, dr * 2.0f, dr * 2.0f);
    g.setColour (juce::Colour (0xff3a2210));
    g.drawEllipse (c.x - dr, c.y - dr, dr * 2.0f, dr * 2.0f, 1.0f);

    // rotating dark square + red marker dot
    juce::Path sq;
    sq.addRoundedRectangle (-dr * 0.30f, -dr * 0.30f, dr * 0.60f, dr * 0.60f, 1.5f);
    g.setColour (juce::Colour (0xff22140a));
    g.fillPath (sq, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
    g.setColour (juce::Colour (0xffe0432f));
    g.fillEllipse (c.x + std::sin (angle) * dr * 0.80f - 2.0f, c.y - std::cos (angle) * dr * 0.80f - 2.0f, 4.0f, 4.0f);
}

void ErhuLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                            bool over, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    g.setColour (on ? juce::Colour (0xff0f2f2a) : juce::Colour (down ? 0xff4a2f1b : (over ? 0xff6a4528 : 0xff5a3b22)));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? kTeal : juce::Colour (0xff2b1a0f));
    g.drawRoundedRectangle (r, 6.0f, on ? 2.0f : 1.0f);
}

// ============================================================================ pitch display
void ErhuDisplay::push (float midi, float level)
{
    hist[(size_t) head] = { midi, level };
    head = (head + 1) % N;
    curMidi = midi;
    curLevel = level;
    repaint();
}

void ErhuDisplay::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff6b4a2e));                      // wooden frame
    g.fillRoundedRectangle (b, 6.0f);
    const auto inner = b.reduced (4.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0a1f1c), inner.getX(), inner.getY(),
                                             juce::Colour (0xff0f2b26), inner.getX(), inner.getBottom(), false));
    g.fillRoundedRectangle (inner, 4.0f);

    const float left = inner.getX() + 62.0f, right = inner.getRight() - 40.0f;
    const float top = inner.getY() + 10.0f, bottom = inner.getBottom() - 10.0f;
    auto yOf = [&] (float m) { return bottom - (m - 60.0f) / (99.0f - 60.0f) * (bottom - top); };

    // note grid: D major pentatonic, D4 .. D7
    static const int pc[5] = { 0, 2, 4, 7, 9 };
    static const char* const names[5] = { "D", "E", "F#", "A", "B" };
    const juce::String solfege[5] = { cn ({ 0x5BAB }), cn ({ 0x5546 }), cn ({ 0x89D2 }), cn ({ 0x5FB5 }), cn ({ 0x7FBD }) };
    for (int oct = 0; oct < 4; ++oct)
        for (int k = 0; k < 5; ++k)
        {
            const int m = 62 + 12 * oct + pc[k];
            if (m > 98) continue;
            const float y = yOf ((float) m);
            g.setColour (juce::Colour (k == 0 ? 0x55c8b898 : 0x30c8b898));
            g.drawLine (left, y, right, y, k == 0 ? 1.2f : 0.8f);
            g.setColour (juce::Colour (0xffa89878));
            g.setFont (cjkFont (8.5f));
            g.drawText (solfege[k], (int) (inner.getX() + 6.0f), (int) (y - 6.0f), 14, 12, juce::Justification::centred);
            g.setFont (uiFont (8.0f));
            g.drawText (juce::String (names[k]) + juce::String (m / 12 - 1), (int) (inner.getX() + 22.0f), (int) (y - 5.0f), 30, 10,
                        juce::Justification::centredRight);
        }

    // pitch trail
    const float dx = (right - left) / (float) (N - 1);
    for (int i = 0; i < N - 1; ++i)
    {
        const auto& s0 = hist[(size_t) ((head + i) % N)];
        const auto& s1 = hist[(size_t) ((head + i + 1) % N)];
        if (s0.level < 0.02f || s1.level < 0.02f) continue;
        const float age = (float) i / (float) (N - 1);
        const float x0 = left + (float) i * dx;
        g.setColour (juce::Colour (0xfff2d9a0).withAlpha (0.10f + 0.90f * age * age));
        g.drawLine (x0, yOf (s0.midi), x0 + dx, yOf (s1.midi), 1.2f + 2.0f * juce::jmin (1.0f, s1.level));
    }

    // marker at the current pitch + level meter
    if (curLevel > 0.02f)
    {
        const float y = yOf (curMidi);
        juce::Path tri;
        tri.addTriangle (right + 2.0f, y, right + 12.0f, y - 5.0f, right + 12.0f, y + 5.0f);
        g.setColour (kCream);
        g.fillPath (tri);
    }
    const float mh = (bottom - top) * curLevel;
    g.setColour (kTeal.withAlpha (0.8f));
    g.fillRoundedRectangle (inner.getRight() - 16.0f, bottom - mh, 6.0f, mh, 2.0f);
    g.setColour (juce::Colour (0xff1b3a35));
    g.drawRoundedRectangle (inner.getRight() - 16.0f, top, 6.0f, bottom - top, 2.0f, 1.0f);
}

// ============================================================================ articulation button
ArtButton::ArtButton (const juce::String& chinese, const juce::String& english, const juce::String& keyName)
    : juce::Button (english), cnName (chinese), enName (english), key (keyName) {}

void ArtButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (active ? juce::Colour (0xff0f2f2a) : juce::Colour (over ? 0xff6a4528 : 0xff5a3b22));
    g.fillRoundedRectangle (b, 6.0f);
    g.setColour (active ? kTeal : juce::Colour (0xff2b1a0f));
    g.drawRoundedRectangle (b, 6.0f, active ? 2.0f : 1.0f);

    const auto r = getLocalBounds().reduced (9, 4);
    g.setColour (active ? kTeal : juce::Colour (0xffb59876));
    g.setFont (uiFont (9.0f));
    g.drawText (key, r, juce::Justification::topRight);
    g.setColour (active ? juce::Colour (0xffeafff8) : kCream);
    g.setFont (cjkFont (16.0f));
    g.drawText (cnName, r, juce::Justification::topLeft);
    g.setColour (active ? kTeal : juce::Colour (0xffb59876));
    g.setFont (uiFont (9.0f));
    g.drawText (enName, r, juce::Justification::bottomLeft);
}

// ============================================================================ keyboard
void ErhuKeyboard::paintOverChildren (juce::Graphics& g)
{
    for (int n = 24; n <= 96; ++n)
    {
        const bool ks = n >= ErhuProcessor::kKeyswitchBase && n < ErhuProcessor::kKeyswitchBase + erhu::kNumArticulations;
        const bool playable = n >= 62 && n <= 93;
        if (! ks && playable) continue;

        auto r = getRectangleForKey (n);
        const bool black = ((1 << (n % 12)) & 0x54A) != 0;
        if (! black) r = r.withTop (r.getBottom() - r.getHeight() * 0.4f);   // keep the area under the black keys
        g.setColour (ks ? juce::Colour (0x667fd6c0) : juce::Colour (0x77000000));
        g.fillRect (r);
    }
}

// ============================================================================ editor
ErhuEditor::ErhuEditor (ErhuProcessor& p)
    : AudioProcessorEditor (&p), processor (p), keyboard (p.keyboardState)
{
    setLookAndFeel (&laf);

    // ---- header: presets
    for (int i = 0; i < processor.getNumPrograms(); ++i) presetBox.addItem (processor.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (processor.getCurrentProgram(), juce::dontSendNotification);
    presetBox.onChange = [this] { processor.setCurrentProgram (presetBox.getSelectedItemIndex()); };
    prevButton.onClick = [this]
    {
        const int n = presetBox.getNumItems();
        presetBox.setSelectedItemIndex ((presetBox.getSelectedItemIndex() + n - 1) % n, juce::sendNotificationSync);
    };
    nextButton.onClick = [this]
    {
        const int n = presetBox.getNumItems();
        presetBox.setSelectedItemIndex ((presetBox.getSelectedItemIndex() + 1) % n, juce::sendNotificationSync);
    };
    addAndMakeVisible (presetBox);
    addAndMakeVisible (prevButton);
    addAndMakeVisible (nextButton);

    // ---- display
    addAndMakeVisible (display);

    // ---- articulations (Chinese name, English name, keyswitch note in FL naming)
    const juce::String cnNames[erhu::kNumArticulations] = { cn ({ 0x957F, 0x5F13 }), cn ({ 0x98A4, 0x5F13 }), cn ({ 0x4E0A, 0x6ED1 }),
                                                            cn ({ 0x4E0B, 0x6ED1 }), cn ({ 0x987F, 0x5F13 }) };
    const char* const keyNames[erhu::kNumArticulations] = { "C2", "C#2", "D2", "D#2", "E2" };
    const char* const enNames[erhu::kNumArticulations] = { "SUSTAIN", "TREMOLO", "SCOOP", "FALL-OFF", "STACCATO" };
    for (int i = 0; i < erhu::kNumArticulations; ++i)
    {
        auto* b = artButtons.add (new ArtButton (cnNames[i], enNames[i], keyNames[i]));
        b->onClick = [this, i] { processor.uiArticulationRequest.store (i); };
        addAndMakeVisible (b);
    }

    // ---- knobs: row 0
    addKnob ("pressure",   cn ({ 0x5F13, 0x538B }), "PRESSURE",   fPlain3, 0, 0);
    addKnob ("bowPos",     cn ({ 0x5F13, 0x4F4D }), "BOW POS",    fPlain3, 0, 1);
    addKnob ("brightness", cn ({ 0x97F3, 0x8272 }), "BRIGHTNESS", fPercent, 0, 2);
    addKnob ("body",       cn ({ 0x5171, 0x9E23 }), "BODY",       fMult,   0, 3);
    addKnob ("noise",      cn ({ 0x677E, 0x9999 }), "BOW NOISE",  fMult,   0, 4);
    addKnob ("human",      cn ({ 0x4EBA, 0x5473 }), "HUMAN",      fPercent, 0, 5);
    addKnob ("vibAuto",    cn ({ 0x63C9, 0x5F26 }), "VIB DEPTH",  fCents,  0, 6);
    addKnob ("vibRate",    cn ({ 0x63C9, 0x901F }), "VIB RATE",   fHz,     0, 7);
    addKnob ("vibDelay",   cn ({ 0x5EF6, 0x8FDF }), "VIB DELAY",  fSec2,   0, 8);
    // row 1
    addKnob ("porta",      cn ({ 0x6ED1, 0x97F3 }), "PORTAMENTO", fSec2,   1, 0);
    addKnob ("scoopC",     cn ({ 0x6ED1, 0x6DF1 }), "SCOOP",      fCents,  1, 1);
    addKnob ("scoopT",     cn ({ 0x6ED1, 0x901F }), "SCOOP TIME", fSec2,   1, 2);
    addKnob ("bend",       cn ({ 0x5F2F, 0x97F3 }), "BEND RANGE", fSemis,  1, 3);
    addKnob ("trem",       cn ({ 0x98A4, 0x901F }), "TREM RATE",  fPerSec, 1, 4);
    addKnob ("attack",     cn ({ 0x8D77, 0x97F3 }), "ATTACK",     fMs,     1, 5);
    addKnob ("release",    cn ({ 0x6B62, 0x97F3 }), "RELEASE",    fSec2,   1, 6);
    addKnob ("master",     cn ({ 0x97F3, 0x91CF }), "OUTPUT",     fDb,     1, 7);

    legatoButton.setClickingTogglesState (true);
    addAndMakeVisible (legatoButton);
    legatoAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.apvts, "legato", legatoButton);

    // ---- keyboard + bend strip
    keyboard.setOctaveForMiddleC (5);                 // FL Studio naming: C5 = middle C
    keyboard.setAvailableRange (24, 96);
    keyboard.setLowestVisibleKey (24);
    keyboard.setScrollButtonsVisible (false);
    keyboard.setKeyWidth (1036.0f / 36.0f);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xfff0e6d2));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff1c1510));
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff8a7a62));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, juce::Colour (0xaa7fd6c0));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, juce::Colour (0x337fd6c0));
    addAndMakeVisible (keyboard);

    bendSlider.setSliderStyle (juce::Slider::LinearVertical);
    bendSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    bendSlider.setRange (-1.0, 1.0, 0.001);
    bendSlider.setValue (0.0, juce::dontSendNotification);
    bendSlider.setDoubleClickReturnValue (true, 0.0);
    bendSlider.onValueChange = [this] { processor.uiBend.store ((float) bendSlider.getValue()); };
    bendSlider.onDragEnd = [this] { bendSlider.setValue (0.0, juce::sendNotificationSync); };   // springs back
    addAndMakeVisible (bendSlider);
    bendLabel.setText ("BEND", juce::dontSendNotification);
    bendLabel.setJustificationType (juce::Justification::centred);
    bendLabel.setFont (uiFont (9.0f));
    addAndMakeVisible (bendLabel);

    setSize (1100, 620);
    startTimerHz (60);
    timerCallback();
}

ErhuEditor::~ErhuEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ErhuEditor::addKnob (const char* paramId, const juce::String& chinese, const char* english, Fmt fmt, int row, int column)
{
    auto k = std::make_unique<Knob>();
    k->row = row;
    k->column = column;

    switch (fmt)
    {
        case fPlain3:  k->format = [] (double v) { return juce::String (v, 3); }; break;
        case fPercent: k->format = [] (double v) { return juce::String ((int) std::lround (v * 100.0)) + " %"; }; break;
        case fMult:    k->format = [] (double v) { return juce::String (v, 2) + "x"; }; break;
        case fCents:   k->format = [] (double v) { return juce::String ((int) std::lround (v)) + " ct"; }; break;
        case fHz:      k->format = [] (double v) { return juce::String (v, 1) + " Hz"; }; break;
        case fSec2:    k->format = [] (double v) { return juce::String (v, 2) + " s"; }; break;
        case fSec3:    k->format = [] (double v) { return juce::String (v, 3) + " s"; }; break;
        case fMs:      k->format = [] (double v) { return juce::String ((int) std::lround (v * 1000.0)) + " ms"; }; break;
        case fDb:      k->format = [] (double v) { return juce::String (v, 1) + " dB"; }; break;
        case fPerSec:  k->format = [] (double v) { return juce::String (v, 1) + " /s"; }; break;
        case fSemis:   k->format = [] (double v) { return juce::String ((int) std::lround (v)) + " st"; }; break;
    }

    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k->slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    k->slider.setMouseDragSensitivity (170);

    k->cnLabel.setText (chinese, juce::dontSendNotification);
    k->cnLabel.setFont (cjkFont (14.0f));
    k->cnLabel.setColour (juce::Label::textColourId, kCream);
    k->enLabel.setText (english, juce::dontSendNotification);
    k->enLabel.setFont (uiFont (8.5f));
    k->enLabel.setColour (juce::Label::textColourId, juce::Colour (0xff8f8a78));
    k->valLabel.setFont (uiFont (9.5f));
    k->valLabel.setColour (juce::Label::textColourId, kTeal);
    for (auto* l : { &k->cnLabel, &k->enLabel, &k->valLabel })
    {
        l->setJustificationType (juce::Justification::centred);
        l->setInterceptsMouseClicks (false, false);
        addAndMakeVisible (l);
    }
    addAndMakeVisible (k->slider);

    k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, paramId, k->slider);
    auto* kp = k.get();
    k->slider.onValueChange = [kp] { kp->valLabel.setText (kp->format (kp->slider.getValue()), juce::dontSendNotification); };
    k->valLabel.setText (k->format (k->slider.getValue()), juce::dontSendNotification);
    knobs.push_back (std::move (k));
}

void ErhuEditor::timerCallback()
{
    display.push (processor.displayMidi.load(), processor.displayLevel.load());

    const int a = processor.activeArticulation.load();
    if (a != shownArticulation)
    {
        shownArticulation = a;
        for (int i = 0; i < artButtons.size(); ++i) artButtons[i]->setActive (i == a);
    }
}

void ErhuEditor::paint (juce::Graphics& g)
{
    const int w = getWidth();
    g.fillAll (juce::Colour (0xff1b130e));

    // wooden header with faint grain
    g.setGradientFill (juce::ColourGradient (kWoodHi, 0.0f, 0.0f, kWoodLo, 0.0f, 46.0f, false));
    g.fillRect (0, 0, w, 46);
    juce::uint32 seed = 12345u;
    for (int i = 0; i < 70; ++i)
    {
        seed = seed * 1664525u + 1013904223u;
        const float y = (float) ((seed >> 8) % 46u);
        g.setColour (juce::Colours::black.withAlpha (0.06f));
        g.drawLine (0.0f, y, (float) w, y, 1.0f);
    }
    g.setColour (juce::Colour (0xff2b1a0f));
    g.drawLine (0.0f, 46.5f, (float) w, 46.5f, 2.0f);

    // logo tile + title
    g.setColour (juce::Colour (0xffd0432f));
    g.fillRoundedRectangle (14.0f, 8.0f, 30.0f, 30.0f, 4.0f);
    g.setColour (juce::Colours::white);
    g.setFont (cjkFont (20.0f));
    g.drawText (cn ({ 0x80E1 }), 14, 8, 30, 30, juce::Justification::centred);
    g.setFont (uiFont (18.0f));
    g.drawText ("Good Erhu", 54, 4, 220, 22, juce::Justification::left);
    g.setColour (juce::Colour (0xffd9b98f));
    g.setFont (uiFont (8.5f));
    g.drawText ("PRESSPRAY AUDIO", 54, 27, 220, 10, juce::Justification::left);

    // knob panel
    g.setColour (kPanel);
    g.fillRoundedRectangle (14.0f, 288.0f, 1072.0f, 228.0f, 8.0f);
    g.setColour (juce::Colour (0xff1f4a43));
    g.drawRoundedRectangle (14.0f, 288.0f, 1072.0f, 228.0f, 8.0f, 1.0f);
    g.setColour (kTeal.withAlpha (0.75f));
    g.setFont (uiFont (9.0f));
    const struct { const char* t; int row, col; } titles[] = { { "BOW & TONE", 0, 0 }, { "VIBRATO", 0, 6 },
                                                               { "SLIDES", 1, 0 }, { "ENVELOPE", 1, 4 } };
    for (const auto& t : titles)
        g.drawText (t.t, (int) colX (t.row, t.col), kRowY[t.row] - 4, 200, 12, juce::Justification::left);

    // keyboard strip
    g.setColour (juce::Colour (0xff130d09));
    g.fillRect (0, 518, w, getHeight() - 518);
}

void ErhuEditor::resized()
{
    presetBox.setBounds (434, 9, 232, 28);
    prevButton.setBounds (400, 9, 28, 28);
    nextButton.setBounds (672, 9, 28, 28);

    display.setBounds (14, 54, 1072, 176);

    for (int i = 0; i < artButtons.size(); ++i)
        artButtons[i]->setBounds (14 + i * 140, 238, 130, 46);

    for (auto& k : knobs)
    {
        const int x = (int) colX (k->row, k->column), y = kRowY[k->row], cw = (int) kCellW;
        k->slider.setBounds (x + (cw - 56) / 2, y + 14, 56, 56);
        k->cnLabel.setBounds (x, y + 70, cw, 16);
        k->enLabel.setBounds (x, y + 85, cw, 11);
        k->valLabel.setBounds (x, y + 96, cw, 12);
    }
    legatoButton.setBounds ((int) colX (1, 8) + ((int) kCellW - 84) / 2, kRowY[1] + 30, 84, 30);

    bendSlider.setBounds (14, 524, 28, 72);
    bendLabel.setBounds (6, 598, 44, 12);
    keyboard.setBounds (50, 524, 1036, 90);
}
