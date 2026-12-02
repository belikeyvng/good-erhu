#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class ErhuLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ErhuLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;
};

class ErhuEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ErhuEditor (ErhuProcessor&);
    ~ErhuEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void addKnob (const char* paramId, const char* text);

    ErhuProcessor& processor;
    ErhuLookAndFeel laf;
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::OwnedArray<juce::TextButton> artButtons;
    juce::ToggleButton legatoButton { "LEGATO" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> legatoAttachment;
    int shownArticulation = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ErhuEditor)
};
