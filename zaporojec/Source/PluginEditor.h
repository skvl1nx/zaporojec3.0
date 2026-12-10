#pragma once
#include "PluginProcessor.h"

// Неоновые ручки в стиле гаража
class NeonLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

class ZaporojecAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    explicit ZaporojecAudioProcessorEditor (ZaporojecAudioProcessor&);
    ~ZaporojecAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    ZaporojecAudioProcessor& proc;
    NeonLookAndFeel laf;

    juce::Image bg, car, logo;

    struct Knob
    {
        juce::Slider slider;
        juce::String name;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };
    std::array<Knob, 4> knobs;

    // анимация машины
    float env = 0.f, prevEnv = 0.f, active = 0.f;
    float bounceY = 0.f, bounceVel = 0.f;   // подпрыгивание на басу (в долях высоты окна)
    float phase = 0.f, driveX = 0.f;        // покачивание вперёд-назад
    float shake = 0.f, tilt = 0.f;
    juce::Random rng;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZaporojecAudioProcessorEditor)
};
