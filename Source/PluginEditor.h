#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <functional>
#include "PluginProcessor.h"

namespace erhuui
{
// build a string from unicode code points (independent of the source file encoding)
inline juce::String cn (std::initializer_list<unsigned int> codePoints)
{
    juce::String s;
    for (auto c : codePoints) s += juce::String::charToString ((juce::juce_wchar) c);
    return s;
}
inline juce::Font uiFont (float h)  { return juce::Font (juce::FontOptions (h)); }
inline juce::Font cjkFont (float h) { return juce::Font (juce::FontOptions ("Microsoft YaHei", h, juce::Font::plain)); }

inline const juce::Colour kTeal   { 0xff7fd6c0 };
inline const juce::Colour kCream  { 0xfff0dcc0 };
inline const juce::Colour kWoodLo { 0xff4a2e19 };
inline const juce::Colour kWoodHi { 0xff6a4527 };
inline const juce::Colour kPanel  { 0xff0a1f1c };

// icons that show what a control does
enum Icon { iSustain, iTremolo, iScoop, iFall, iStaccato,
            iPressure, iBowPos, iBright, iBody, iNoise, iHuman,
            iVibDepth, iVibRate, iVibDelay,
            iPorta, iScoopTime, iBend,
            iTremRate, iAttack, iRelease, iOutput };
void drawIcon (juce::Graphics&, juce::Rectangle<float> area, int icon, juce::Colour colour);
}

class IconComp : public juce::Component
{
public:
    void setIcon (int i) { icon = i; repaint(); }
    void paint (juce::Graphics& g) override { erhuui::drawIcon (g, getLocalBounds().toFloat().reduced (1.0f), icon, erhuui::kCream); }
private:
    int icon = 0;
};

class ErhuLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ErhuLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
};

// scrolling pitch display: note grid on the left, live pitch trail, current-pitch marker
class ErhuDisplay : public juce::Component
{
public:
    void push (float midi, float level);
    void paint (juce::Graphics&) override;

private:
    static constexpr int N = 420;               // ~7 s at 60 Hz
    struct Sample { float midi = 69.0f, level = 0.0f; };
    std::array<Sample, N> hist {};
    int head = 0;
    float curMidi = 69.0f, curLevel = 0.0f;
};

// articulation button: Chinese name, English name, keyswitch note
class ArtButton : public juce::Button
{
public:
    ArtButton (int iconId, const juce::String& english, const juce::String& keyName);
    void setActive (bool a) { if (a != active) { active = a; repaint(); } }
    void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;

private:
    int icon;
    juce::String enName, key;
    bool active = false;
};

// keyboard that tints keyswitch keys green and dims keys outside the erhu's range
class ErhuKeyboard : public juce::MidiKeyboardComponent
{
public:
    explicit ErhuKeyboard (juce::MidiKeyboardState& s)
        : juce::MidiKeyboardComponent (s, juce::MidiKeyboardComponent::horizontalKeyboard) {}
    void paintOverChildren (juce::Graphics&) override;
};

class ErhuEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ErhuEditor (ErhuProcessor&);
    ~ErhuEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    enum Fmt { fPlain3, fPercent, fMult, fCents, fHz, fSec2, fSec3, fMs, fDb, fPerSec, fSemis };

    struct Knob
    {
        juce::Slider slider;
        IconComp icon;
        juce::Label enLabel, valLabel;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
        std::function<juce::String (double)> format;
        int row = 0, column = 0;     // column counts cells including the gap between groups
    };

    void timerCallback() override;
    void addKnob (const char* paramId, int iconId, const char* english, Fmt fmt, int row, int column);

    ErhuProcessor& processor;
    ErhuLookAndFeel laf;

    std::vector<std::unique_ptr<Knob>> knobs;
    ErhuDisplay display;
    juce::OwnedArray<ArtButton> artButtons;
    juce::TextButton legatoButton { "LEGATO" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> legatoAttachment;
    juce::TextButton prevButton { "<" }, nextButton { ">" };
    juce::ComboBox presetBox;
    ErhuKeyboard keyboard;
    juce::Slider bendSlider;
    juce::Label bendLabel;
    int shownArticulation = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ErhuEditor)
};
