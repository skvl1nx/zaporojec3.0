#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

//==============================================================================
static constexpr double kPi = 3.14159265358979323846;

void Biquad::lowPass (double sr, double f, double q) noexcept
{
    const double w = 2.0 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
    set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
}
void Biquad::highPass (double sr, double f, double q) noexcept
{
    const double w = 2.0 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
    set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
}
void Biquad::lowShelf (double sr, double f, double q, double gainDb) noexcept
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w = 2.0 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
    const double t = 2.0 * std::sqrt (A) * al;
    set (A * ((A + 1) - (A - 1) * c + t),
         2 * A * ((A - 1) - (A + 1) * c),
         A * ((A + 1) - (A - 1) * c - t),
         (A + 1) + (A - 1) * c + t,
         -2 * ((A - 1) + (A + 1) * c),
         (A + 1) + (A - 1) * c - t);
}
void Biquad::peak (double sr, double f, double q, double gainDb) noexcept
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w = 2.0 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
    set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout ZaporojecAudioProcessor::createLayout()
{
    using P = juce::AudioParameterFloat;
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; };
    auto attrs = juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct);

    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<P> (juce::ParameterID { "bass",   1 }, "Bass",   juce::NormalisableRange<float> (0.f, 1.f), 0.60f, attrs));
    layout.add (std::make_unique<P> (juce::ParameterID { "drive",  1 }, "Drive",  juce::NormalisableRange<float> (0.f, 1.f), 0.35f, attrs));
    layout.add (std::make_unique<P> (juce::ParameterID { "window", 1 }, "Window", juce::NormalisableRange<float> (0.f, 1.f), 0.55f, attrs));
    layout.add (std::make_unique<P> (juce::ParameterID { "mix",    1 }, "Mix",    juce::NormalisableRange<float> (0.f, 1.f), 1.00f, attrs));
    return layout;
}

ZaporojecAudioProcessor::ZaporojecAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "ZAPOROJEC", createLayout())
{
}

bool ZaporojecAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return in == out;
}

void ZaporojecAudioProcessor::updateFilters (float bassDb, float window)
{
    // WINDOW: 0 = окно закрыто (срез высоких с ~180 Гц), 1 = окно открыто (~20 кГц)
    const double cutoff = juce::jmin (0.45 * sr, 180.0 * std::pow (20000.0 / 180.0, (double) window));
    const double closed = 1.0 - (double) window;
    const double q1 = 0.707 + 0.9 * closed; // чем закрытее окно, тем «бубнивее» резонанс

    for (int c = 0; c < maxCh; ++c)
    {
        hp[(size_t) c].highPass (sr, 32.0, 0.707);
        shelf[(size_t) c].lowShelf (sr, 85.0, 0.8, bassDb);
        cabin[(size_t) c].peak (sr, 95.0, 1.1, 6.0 * closed);
        lp1[(size_t) c].lowPass (sr, cutoff, q1);
        lp2[(size_t) c].lowPass (sr, cutoff, 0.707);
    }
}

void ZaporojecAudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    const double ramp = 0.03;
    sBass.reset (sr, ramp);   sBass.setCurrentAndTargetValue   (*apvts.getRawParameterValue ("bass"));
    sDrive.reset (sr, ramp);  sDrive.setCurrentAndTargetValue  (*apvts.getRawParameterValue ("drive"));
    sWindow.reset (sr, 0.05); sWindow.setCurrentAndTargetValue (*apvts.getRawParameterValue ("window"));
    sMix.reset (sr, ramp);    sMix.setCurrentAndTargetValue    (*apvts.getRawParameterValue ("mix"));

    for (int c = 0; c < maxCh; ++c)
    {
        hp[(size_t) c].reset(); shelf[(size_t) c].reset(); cabin[(size_t) c].reset();
        lp1[(size_t) c].reset(); lp2[(size_t) c].reset();
    }
    lastBassDb = lastWindow = -1000.f;
    updateFilters (sBass.getTargetValue() * 18.f, sWindow.getTargetValue());
}

void ZaporojecAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (buffer.getNumChannels(), maxCh);
    const int n = buffer.getNumSamples();
    if (n <= 0) return;

    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);

    sBass.setTargetValue   (apvts.getRawParameterValue ("bass")->load());
    sDrive.setTargetValue  (apvts.getRawParameterValue ("drive")->load());
    sWindow.setTargetValue (apvts.getRawParameterValue ("window")->load());
    sMix.setTargetValue    (apvts.getRawParameterValue ("mix")->load());

    // фильтры обновляем раз в блок (значения сглажены)
    const float bassAtBlock = sBass.getNextValue();   sBass.skip (n - 1);
    const float winAtBlock  = sWindow.getNextValue(); sWindow.skip (n - 1);
    const float bassDb = bassAtBlock * 18.0f;
    if (std::abs (bassDb - lastBassDb) > 0.01f || std::abs (winAtBlock - lastWindow) > 0.0005f)
    {
        updateFilters (bassDb, winAtBlock);
        lastBassDb = bassDb; lastWindow = winAtBlock;
    }
    const float bassComp = std::pow (10.0f, -bassDb * 0.55f / 20.0f);

    float sumSq = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const float drive = sDrive.getNextValue();
        const float mix   = sMix.getNextValue();
        const float gain  = 1.0f + drive * 26.0f;          // до ~ +28 дБ
        const float bias  = 0.12f * drive;                  // асимметрия -> чётные гармоники
        const float biasOut = std::tanh (bias);
        const float makeup = 1.0f / (0.55f + 0.45f * std::sqrt (gain));

        for (int c = 0; c < numCh; ++c)
        {
            float* d = buffer.getWritePointer (c);
            const float dry = d[i];
            sumSq += dry * dry;

            float x = hp[(size_t) c].process (dry);
            x = shelf[(size_t) c].process (x);
            x = cabin[(size_t) c].process (x);
            x = std::tanh (x * gain + bias) - biasOut;      // жёсткое «убивание» звука
            x *= makeup * bassComp * 1.25f;
            x = lp1[(size_t) c].process (x);
            x = lp2[(size_t) c].process (x);

            d[i] = dry * (1.0f - mix) + x * mix;
        }
    }

    // уровень для анимации
    const float rms = std::sqrt (sumSq / (float) juce::jmax (1, n * numCh));
    level.store (rms);
}

juce::AudioProcessorEditor* ZaporojecAudioProcessor::createEditor()
{
    return new ZaporojecAudioProcessorEditor (*this);
}

void ZaporojecAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void ZaporojecAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ZaporojecAudioProcessor();
}
