#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>

// Лёгкий biquad (RBJ), без выделения памяти в аудиопотоке
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;

    inline float process (float xf) noexcept
    {
        const double x = xf;
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }
    void reset() noexcept { z1 = z2 = 0; }
    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2) noexcept
    {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0;
        a1 = na1 / na0; a2 = na2 / na0;
    }
    void lowPass  (double sr, double f, double q) noexcept;
    void highPass (double sr, double f, double q) noexcept;
    void lowShelf (double sr, double f, double q, double gainDb) noexcept;
    void peak     (double sr, double f, double q, double gainDb) noexcept;
};

class ZaporojecAudioProcessor : public juce::AudioProcessor
{
public:
    ZaporojecAudioProcessor();
    ~ZaporojecAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ZAPOROJEC"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Уровень сигнала для анимации машины (читает редактор)
    std::atomic<float> level { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void updateFilters (float bassDb, float window);

    static constexpr int maxCh = 2;
    std::array<Biquad, maxCh> hp, shelf, cabin, lp1, lp2;

    juce::SmoothedValue<float> sBass, sDrive, sWindow, sMix;
    double sr = 44100.0;
    float lastBassDb = -1000.f, lastWindow = -1000.f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZaporojecAudioProcessor)
};
