#include "PluginEditor.h"

namespace
{
    const juce::Colour background { 0xff11151d };
    const juce::Colour panel { 0xff1b2230 };
    const juce::Colour accent { 0xff38bdf8 };
    const juce::Colour muted { 0xff94a3b8 };
}

void EqCurveDisplay::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour(panel);
    g.fillRoundedRectangle(bounds, 10.0f);
    g.setColour(juce::Colour(0xff303b4d));
    g.drawRoundedRectangle(bounds, 10.0f, 1.0f);

    const auto inner = bounds.reduced(10.0f);
    for (int db = -18; db <= 18; db += 6)
    {
        const float y = juce::jmap(static_cast<float>(db), -20.0f, 20.0f, inner.getBottom(), inner.getY());
        g.setColour(db == 0 ? juce::Colours::white.withAlpha(0.24f) : juce::Colours::white.withAlpha(0.07f));
        g.drawHorizontalLine(static_cast<int>(y), inner.getX(), inner.getRight());
    }
    g.setColour(juce::Colours::white.withAlpha(0.08f));
    for (int i = 1; i < 10; ++i)
        g.drawVerticalLine(static_cast<int>(inner.getX() + inner.getWidth() * i / 10.0f), inner.getY(), inner.getBottom());

    juce::Path curve;
    const int width = juce::jmax(1, static_cast<int>(inner.getWidth()));
    for (int x = 0; x <= width; ++x)
    {
        const float normal = static_cast<float>(x) / static_cast<float>(width);
        const float frequency = 20.0f * std::pow(1000.0f, normal);
        const float db = juce::jlimit(-20.0f, 20.0f, processor.getMagnitudeForFrequency(frequency));
        const float y = juce::jmap(db, -20.0f, 20.0f, inner.getBottom(), inner.getY());
        if (x == 0) curve.startNewSubPath(inner.getX(), y);
        else curve.lineTo(inner.getX() + static_cast<float>(x), y);
    }
    g.setColour(accent);
    g.strokePath(curve, juce::PathStrokeType(2.2f));
}

ChannelStripAudioProcessorEditor::ChannelStripAudioProcessorEditor(ChannelStripAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p), eqDisplay(p)
{
    addAndMakeVisible(eqDisplay);
    for (int i = 0; i < 8; ++i)
    {
        setupKnob(eqFreqSliders[(size_t) i], " Hz");
        setupKnob(eqGainSliders[(size_t) i], " dB");
        eqFreqAtt[(size_t) i] = std::make_unique<SAtt>(audioProcessor.apvts, "eqFreq" + juce::String(i), eqFreqSliders[(size_t) i]);
        eqGainAtt[(size_t) i] = std::make_unique<SAtt>(audioProcessor.apvts, "eqGain" + juce::String(i), eqGainSliders[(size_t) i]);
    }
    eqGainSliders[0].setEnabled(false);
    eqGainSliders[7].setEnabled(false);

    setupKnob(deEssThresh, " dB"); setupKnob(deEssAmount, " %");
    setupKnob(compThresh, " dB"); setupKnob(compRatio, ":1");
    setupKnob(compAttack, " ms"); setupKnob(compRelease, " ms"); setupKnob(compMakeup, " dB");
    setupKnob(satDrive, " %"); setupKnob(satMix, " %"); setupKnob(airGain, " dB");

    airFreqBox.addItemList({ "16 kHz", "20 kHz" }, 1);
    addAndMakeVisible(airFreqBox);

    deEssThreshAtt = std::make_unique<SAtt>(audioProcessor.apvts, "deEssThresh", deEssThresh);
    deEssAmountAtt = std::make_unique<SAtt>(audioProcessor.apvts, "deEssAmount", deEssAmount);
    compThreshAtt = std::make_unique<SAtt>(audioProcessor.apvts, "compThresh", compThresh);
    compRatioAtt = std::make_unique<SAtt>(audioProcessor.apvts, "compRatio", compRatio);
    compAttackAtt = std::make_unique<SAtt>(audioProcessor.apvts, "compAttack", compAttack);
    compReleaseAtt = std::make_unique<SAtt>(audioProcessor.apvts, "compRelease", compRelease);
    compMakeupAtt = std::make_unique<SAtt>(audioProcessor.apvts, "compMakeup", compMakeup);
    satDriveAtt = std::make_unique<SAtt>(audioProcessor.apvts, "satDrive", satDrive);
    satMixAtt = std::make_unique<SAtt>(audioProcessor.apvts, "satMix", satMix);
    airGainAtt = std::make_unique<SAtt>(audioProcessor.apvts, "airGain", airGain);
    airFreqAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        audioProcessor.apvts, "airFreq", airFreqBox);

    setSize(1040, 570);
    startTimerHz(20);
}

void ChannelStripAudioProcessorEditor::setupKnob(juce::Slider& slider, const juce::String& suffix)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 66, 17);
    slider.setTextValueSuffix(suffix);
    slider.setColour(juce::Slider::rotarySliderFillColourId, accent);
    slider.setColour(juce::Slider::thumbColourId, juce::Colours::white);
    slider.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, panel);
    addAndMakeVisible(slider);
}

void ChannelStripAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(background);
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    g.drawText("CHANNEL STRIP PRO", 22, 12, 340, 30, juce::Justification::left);
    g.setColour(muted);
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText("8-BAND EQ  /  DE-ESSER  /  COMPRESSOR  /  HARMONIC SATURATION  /  AIR", 24, 42, 700, 18, juce::Justification::left);

    g.setColour(muted);
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText("EQUALIZER", 22, 73, 150, 18, juce::Justification::left);
    const char* names[] { "HPF", "LOW", "LOW MID", "MID", "HIGH MID", "PRESENCE", "BRILLIANCE", "LPF" };
    for (int i = 0; i < 8; ++i)
        g.drawText(names[i], 18 + i * 126, 235, 120, 16, juce::Justification::centred);

    g.drawText("DE-ESSER", 24, 390, 150, 18, juce::Justification::centred);
    g.drawText("COMPRESSOR", 205, 390, 420, 18, juce::Justification::centred);
    g.drawText("SATURATION", 650, 390, 160, 18, juce::Justification::centred);
    g.drawText("AIR", 835, 390, 170, 18, juce::Justification::centred);

    const float gr = juce::jlimit(-24.0f, 0.0f, audioProcessor.getGainReductionDb());
    g.setColour(panel);
    g.fillRoundedRectangle(810.0f, 20.0f, 200.0f, 12.0f, 6.0f);
    g.setColour(juce::Colour(0xffffb454));
    g.fillRoundedRectangle(810.0f, 20.0f, 200.0f * (-gr / 24.0f), 12.0f, 6.0f);
    g.setColour(muted);
    g.setFont(juce::FontOptions(9.0f));
    g.drawText("GAIN REDUCTION", 810, 35, 200, 14, juce::Justification::centred);
}

void ChannelStripAudioProcessorEditor::resized()
{
    eqDisplay.setBounds(20, 95, 1000, 125);
    const int colWidth = 125;
    for (int i = 0; i < 8; ++i)
    {
        const int x = 18 + i * colWidth + 28;
        eqGainSliders[(size_t) i].setBounds(x, 255, 70, 78);
        eqFreqSliders[(size_t) i].setBounds(x, 320, 70, 66);
    }

    deEssThresh.setBounds(24, 418, 75, 90);
    deEssAmount.setBounds(104, 418, 75, 90);
    compThresh.setBounds(205, 418, 75, 90);
    compRatio.setBounds(286, 418, 75, 90);
    compAttack.setBounds(367, 418, 75, 90);
    compRelease.setBounds(448, 418, 75, 90);
    compMakeup.setBounds(529, 418, 75, 90);
    satDrive.setBounds(655, 418, 75, 90);
    satMix.setBounds(736, 418, 75, 90);
    airFreqBox.setBounds(855, 423, 130, 26);
    airGain.setBounds(880, 452, 80, 82);
}
