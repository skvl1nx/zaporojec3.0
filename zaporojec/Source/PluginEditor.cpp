#include "PluginEditor.h"
#include "BinaryData.h"

static const juce::Colour kNeon (0xffb44dff);

//==============================================================================
void NeonLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (7.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    juce::Path track;
    track.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff241a33));
    g.strokePath (track, juce::PathStrokeType (4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path val;
    val.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, angle, true);
    g.setColour (kNeon.withAlpha (0.28f));
    g.strokePath (val, juce::PathStrokeType (11.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (kNeon);
    g.strokePath (val, juce::PathStrokeType (4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float br = r * 0.72f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4a56), c.x, c.y - br,
                                             juce::Colour (0xff0b0b10), c.x, c.y + br, false));
    g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.16f));
    g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.2f);

    juce::Path p;
    p.addRoundedRectangle (-2.0f, -br + 3.0f, 4.0f, br * 0.46f, 1.8f);
    p.applyTransform (juce::AffineTransform::rotation (angle).translated (c.x, c.y));
    g.setColour (juce::Colour (0xffe3bdff));
    g.fillPath (p);
}

//==============================================================================
ZaporojecAudioProcessorEditor::ZaporojecAudioProcessorEditor (ZaporojecAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    bg   = juce::ImageCache::getFromMemory (BinaryData::bg_png,   BinaryData::bg_pngSize);
    car  = juce::ImageCache::getFromMemory (BinaryData::car_png,  BinaryData::car_pngSize);
    logo = juce::ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);

    const char* ids[]   = { "bass", "drive", "window", "mix" };
    const char* names[] = { "BASS", "DRIVE", "WINDOW", "MIX" };
    const double defs[] = { 0.60, 0.35, 0.55, 1.00 };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.name = names[i];
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                      juce::MathConstants<float>::pi * 2.75f, true);
        k.slider.setLookAndFeel (&laf);
        k.slider.setPopupDisplayEnabled (true, true, this);
        k.slider.setDoubleClickReturnValue (true, defs[i]);
        k.slider.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + "%"; };
        addAndMakeVisible (k.slider);
        k.attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids[i], k.slider);
    }

    setResizable (true, true);
    setResizeLimits (640, 360, 1600, 900);
    getConstrainer()->setFixedAspectRatio (16.0 / 9.0);
    setSize (960, 540);

    startTimerHz (60);
}

ZaporojecAudioProcessorEditor::~ZaporojecAudioProcessorEditor()
{
    stopTimer();
    for (auto& k : knobs)
        k.slider.setLookAndFeel (nullptr);
}

//==============================================================================
void ZaporojecAudioProcessorEditor::timerCallback()
{
    const float dt = 1.0f / 60.0f;

    // огибающая: быстрая атака, медленный спад
    const float lv = juce::jlimit (0.0f, 1.0f, proc.level.load() * 2.2f);
    prevEnv = env;
    env = lv > env ? lv : env * 0.90f;

    // «играет музыка» -> плавно 0..1
    const float target = env > 0.01f ? 1.0f : 0.0f;
    active += (target - active) * (target > active ? 0.12f : 0.025f);

    // подпрыгивание на ударах (пружина)
    const float rise = juce::jmax (0.0f, env - prevEnv);
    bounceVel += rise * 2.6f;
    const float k = 420.0f, damping = 13.0f;
    bounceVel += (-k * bounceY - damping * bounceVel) * dt;
    bounceY += bounceVel * dt;
    bounceY = juce::jlimit (-0.04f, 0.04f, bounceY);

    // вибрация двигателя + покачивание вперёд-назад
    shake = (rng.nextFloat() - 0.5f) * 0.0035f * env * active;
    phase += dt * (0.55f + env * 1.6f);
    driveX = std::sin (phase) * 0.085f * active;
    tilt = juce::jlimit (-0.05f, 0.05f, bounceVel * 0.05f + std::cos (phase) * 0.012f * active);

    repaint();
}

void ZaporojecAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const float w = bounds.getWidth(), h = bounds.getHeight();

    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

    // фон
    g.drawImage (bg, bounds, juce::RectanglePlacement::fillDestination);

    // тень под машиной
    const float carW = w * 0.50f;
    const float carH = carW * (float) car.getHeight() / (float) car.getWidth();
    const float cx = w * 0.5f + driveX * w;
    const float floorY = h * 0.775f;

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (cx - carW * 0.47f, floorY - carH * 0.04f, carW * 0.94f, carH * 0.10f);

    // машина
    g.saveState();
    const float yOff = (bounceY + shake) * h;
    g.addTransform (juce::AffineTransform::rotation (tilt, cx, floorY));
    g.drawImage (car, juce::Rectangle<float> (cx - carW * 0.5f, floorY - carH + yOff, carW, carH),
                 juce::RectanglePlacement::stretchToFit);
    g.restoreState();

    // нижняя панель
    auto panel = juce::Rectangle<float> (w * 0.02f, h * 0.80f, w * 0.96f, h * 0.185f);
    g.setColour (juce::Colour (0xe0090610));
    g.fillRoundedRectangle (panel, 14.0f);
    g.setColour (kNeon.withAlpha (0.55f));
    g.drawRoundedRectangle (panel, 14.0f, 1.6f);

    // название (неон)
    const auto titleArea = juce::Rectangle<float> (w * 0.04f, h * 0.815f, w * 0.31f, h * 0.10f);
    g.setFont (juce::Font (juce::FontOptions ("Impact", h * 0.085f, juce::Font::bold)));
    g.setColour (kNeon.withAlpha (0.22f));
    g.drawText ("ZAPOROJEC", titleArea.translated (0.0f, 2.0f).expanded (2.0f), juce::Justification::centredLeft);
    g.setColour (kNeon.withAlpha (0.45f));
    g.drawText ("ZAPOROJEC", titleArea.expanded (1.0f), juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xfff0d8ff));
    g.drawText ("ZAPOROJEC", titleArea, juce::Justification::centredLeft);

    g.setFont (juce::Font (juce::FontOptions (h * 0.03f, juce::Font::plain)));
    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.drawText ("НИЗКИЕ · ДВИЖЕНИЕ · БРАТСТВО", juce::Rectangle<float> (w * 0.04f, h * 0.91f, w * 0.31f, h * 0.04f),
                juce::Justification::centredLeft);

    // подписи ручек
    g.setFont (juce::Font (juce::FontOptions (h * 0.034f, juce::Font::bold)));
    g.setColour (juce::Colour (0xffe3bdff));
    for (auto& kn : knobs)
    {
        auto sb = kn.slider.getBounds().toFloat();
        g.drawText (kn.name, juce::Rectangle<float> (sb.getX(), sb.getBottom() - 2.0f, sb.getWidth(), h * 0.04f),
                    juce::Justification::centred);
    }

    // водяной знак — верхний правый угол
    const float lw = w * 0.17f;
    const float lh = lw * (float) logo.getHeight() / (float) logo.getWidth();
    g.setOpacity (0.9f);
    g.drawImage (logo, juce::Rectangle<float> (w - lw - w * 0.01f, h * 0.01f, lw, lh),
                 juce::RectanglePlacement::stretchToFit);
}

void ZaporojecAudioProcessorEditor::resized()
{
    const float w = (float) getWidth(), h = (float) getHeight();
    const float cell = w * 0.155f;
    const float x0 = w * 0.37f;
    for (size_t i = 0; i < knobs.size(); ++i)
        knobs[i].slider.setBounds (juce::Rectangle<float> (x0 + (float) i * cell, h * 0.805f, cell, h * 0.135f).toNearestInt());
}
