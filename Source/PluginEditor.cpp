#include "PluginEditor.h"

namespace
{
    const juce::Colour background { 0xff0b1018 };
    const juce::Colour panel { 0xff141e2b };
    const juce::Colour panelEdge { 0xff263548 };
    const juce::Colour accent { 0xff39c6f4 };
    const juce::Colour accent2 { 0xffa78bfa };
    const juce::Colour textMain { 0xfff1f5f9 };
    const juce::Colour muted { 0xff91a4b8 };
    constexpr float pi = juce::MathConstants<float>::pi;
}

void AllInOneLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                            float sliderPos, float startAngle, float endAngle,
                                            juce::Slider& slider)
{
    auto area = juce::Rectangle<float>((float) x, (float) y, (float) width, (float) height);
    const float box = juce::jmin(area.getWidth(), area.getHeight() - 23.0f);
    const float diameter = juce::jmax(30.0f, box - 8.0f);
    auto knob = area.withSizeKeepingCentre(diameter, diameter).translated(0.0f, -8.0f);
    const auto centre = knob.getCentre();
    const float radius = diameter * 0.5f;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    g.setColour(juce::Colour(0xff080d14));
    g.fillEllipse(knob.expanded(2.0f));
    g.setColour(juce::Colour(0xff202d3d));
    g.fillEllipse(knob);
    g.setColour(juce::Colour(0xff34465b));
    g.drawEllipse(knob, 1.2f);

    juce::Path track;
    track.addCentredArc(centre.x, centre.y, radius - 5.0f, radius - 5.0f,
                        0.0f, startAngle, endAngle, true);
    g.setColour(juce::Colour(0xff3a4a5e));
    g.strokePath(track, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path valueArc;
    valueArc.addCentredArc(centre.x, centre.y, radius - 5.0f, radius - 5.0f,
                           0.0f, startAngle, angle, true);
    g.setColour(slider.isEnabled() ? accent : muted);
    g.strokePath(valueArc, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float pointerRadius = radius * 0.56f;
    juce::Path pointer;
    pointer.startNewSubPath(centre.x, centre.y);
    pointer.lineTo(centre.x + std::cos(angle - pi * 0.5f) * pointerRadius,
                   centre.y + std::sin(angle - pi * 0.5f) * pointerRadius);
    g.setColour(textMain);
    g.strokePath(pointer, juce::PathStrokeType(2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(juce::Colour(0xff0a111a));
    g.fillEllipse(centre.x - 3.0f, centre.y - 3.0f, 6.0f, 6.0f);
}

void EqCurveDisplay::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour(panel);
    g.fillRoundedRectangle(bounds, 13.0f);
    g.setColour(panelEdge);
    g.drawRoundedRectangle(bounds, 13.0f, 1.0f);

    auto inner = bounds.reduced(48.0f, 16.0f);
    inner.removeFromTop(4.0f);
    constexpr float minDb = -90.0f;
    constexpr float maxDb = 6.0f;
    auto dbToY = [&inner](float db)
    {
        return juce::jmap(juce::jlimit(minDb, maxDb, db), minDb, maxDb, inner.getBottom(), inner.getY());
    };
    const float sampleRate = juce::jmax(22050.0f, (float) processor.getSampleRate());
    const float nyquist = sampleRate * 0.5f;

    for (float db : { -80.0f, -60.0f, -40.0f, -20.0f, 0.0f })
    {
        const float yy = dbToY(db);
        g.setColour(db == 0.0f ? juce::Colours::white.withAlpha(0.20f) : juce::Colours::white.withAlpha(0.075f));
        g.drawHorizontalLine((int) yy, inner.getX(), inner.getRight());
        g.setColour(muted.withAlpha(0.75f));
        g.setFont(juce::FontOptions(10.0f));
        g.drawText(juce::String((int) db), 5, (int) yy - 7, 36, 14, juce::Justification::right);
    }

    const float ticks[] { 20.0f, 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f };
    const char* labels[] { "20", "50", "100", "200", "500", "1k", "2k", "5k", "10k", "20k" };
    for (int i = 0; i < 10; ++i)
    {
        const float norm = std::log(ticks[i] / 20.0f) / std::log(1000.0f);
        const float xx = inner.getX() + norm * inner.getWidth();
        g.setColour(juce::Colours::white.withAlpha(0.09f));
        g.drawVerticalLine((int) xx, inner.getY(), inner.getBottom());
        g.setColour(muted);
        g.setFont(juce::FontOptions(10.5f));
        g.drawText(labels[i], (int) xx - 18, (int) inner.getBottom() + 2, 36, 13, juce::Justification::centred);
    }

    // Live post-processing spectrum, read from lock-free FFT values supplied by the audio thread.
    juce::Path spectrum;
    spectrum.startNewSubPath(inner.getX(), inner.getBottom());
    const int graphWidth = juce::jmax(1, (int) inner.getWidth());
    for (int x = 0; x <= graphWidth; ++x)
    {
        const float norm = (float) x / (float) graphWidth;
        const float frequency = 20.0f * std::pow(1000.0f, norm);
        const int bin = juce::jlimit(1, ChannelStripAudioProcessor::analyserBins - 1,
            (int) std::round(frequency * 2048.0f / sampleRate));
        const float level = processor.getAnalyserLevel(bin);
        const float yy = dbToY(level);
        spectrum.lineTo(inner.getX() + (float) x, yy);
    }
    spectrum.lineTo(inner.getRight(), inner.getBottom());
    spectrum.closeSubPath();
    juce::ColourGradient fill(accent.withAlpha(0.30f), 0.0f, inner.getY(),
                              accent2.withAlpha(0.015f), 0.0f, inner.getBottom(), false);
    g.setGradientFill(fill);
    g.fillPath(spectrum);

    juce::Path spectrumLine;
    for (int x = 0; x <= graphWidth; ++x)
    {
        const float norm = (float) x / (float) graphWidth;
        const float frequency = 20.0f * std::pow(1000.0f, norm);
        const int bin = juce::jlimit(1, ChannelStripAudioProcessor::analyserBins - 1,
            (int) std::round(frequency * 2048.0f / sampleRate));
        const float yy = dbToY(processor.getAnalyserLevel(bin));
        if (x == 0) spectrumLine.startNewSubPath(inner.getX(), yy);
        else spectrumLine.lineTo(inner.getX() + (float) x, yy);
    }
    g.setColour(accent.withAlpha(0.95f));
    g.strokePath(spectrumLine, juce::PathStrokeType(1.7f));

    // EQ response overlay.
    juce::Path eqCurve;
    for (int x = 0; x <= graphWidth; ++x)
    {
        const float norm = (float) x / (float) graphWidth;
        const float frequency = 20.0f * std::pow(1000.0f, norm);
        const float db = processor.getMagnitudeForFrequency(frequency);
        const float yy = juce::jmap(juce::jlimit(-18.0f, 18.0f, db), -18.0f, 18.0f,
                                    inner.getBottom(), inner.getY());
        if (x == 0) eqCurve.startNewSubPath(inner.getX(), yy);
        else eqCurve.lineTo(inner.getX() + (float) x, yy);
    }
    g.setColour(juce::Colour(0xffffc46b));
    g.strokePath(eqCurve, juce::PathStrokeType(2.0f));

    g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
    g.setColour(accent);
    g.drawText("LIVE SPECTRUM", 58, 7, 112, 16, juce::Justification::left);
    g.setColour(juce::Colour(0xffffc46b));
    g.drawText("EQ RESPONSE", 174, 7, 100, 16, juce::Justification::left);
}

ChannelStripAudioProcessorEditor::ChannelStripAudioProcessorEditor(ChannelStripAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p), eqDisplay(p)
{
    setLookAndFeel(&customLookAndFeel);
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
    airFreqBox.setColour(juce::ComboBox::backgroundColourId, panel);
    airFreqBox.setColour(juce::ComboBox::textColourId, textMain);
    airFreqBox.setColour(juce::ComboBox::outlineColourId, panelEdge);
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

    setSize(1180, 770);
    startTimerHz(24);
}

void ChannelStripAudioProcessorEditor::setupKnob(juce::Slider& slider, const juce::String& suffix)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 82, 22);
    slider.setTextValueSuffix(suffix);
    slider.setColour(juce::Slider::rotarySliderFillColourId, accent);
    slider.setColour(juce::Slider::thumbColourId, textMain);
    slider.setColour(juce::Slider::textBoxTextColourId, textMain);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, panel);
    slider.setColour(juce::Slider::textBoxOutlineColourId, panelEdge);
    addAndMakeVisible(slider);
}

void ChannelStripAudioProcessorEditor::drawSection(juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title)
{
    g.setColour(panel);
    g.fillRoundedRectangle(area.toFloat(), 12.0f);
    g.setColour(panelEdge);
    g.drawRoundedRectangle(area.toFloat(), 12.0f, 1.0f);
    g.setColour(textMain);
    g.setFont(juce::FontOptions(13.5f, juce::Font::bold));
    g.drawText(title, area.getX() + 14, area.getY() + 8, area.getWidth() - 28, 20, juce::Justification::centredLeft);
}

void ChannelStripAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(background);
    g.setColour(textMain);
    g.setFont(juce::FontOptions(25.0f, juce::Font::bold));
    g.drawText("ALL IN ONE", 22, 15, 270, 34, juce::Justification::left);
    g.setColour(muted);
    g.setFont(juce::FontOptions(12.0f));
    g.drawText("EC AUDIO  •  CHANNEL STRIP", 24, 48, 280, 18, juce::Justification::left);

    const float gr = juce::jlimit(-24.0f, 0.0f, audioProcessor.getGainReductionDb());
    g.setColour(muted);
    g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
    g.drawText("COMPRESSOR GAIN REDUCTION", 865, 15, 285, 17, juce::Justification::right);
    g.setColour(panel);
    g.fillRoundedRectangle(875.0f, 38.0f, 275.0f, 12.0f, 6.0f);
    g.setColour(juce::Colour(0xffffb454));
    g.fillRoundedRectangle(875.0f, 38.0f, 275.0f * (-gr / 24.0f), 12.0f, 6.0f);

    drawSection(g, { 18, 72, 1144, 275 }, "EQUALIZER  •  8 BAND");
    const char* names[] { "HIGH PASS", "LOW", "LOW MID", "MID", "HIGH MID", "PRESENCE", "BRILLIANCE", "LOW PASS" };
    for (int i = 0; i < 8; ++i)
    {
        const int x = 20 + i * 142;
        g.setColour(i == 0 || i == 7 ? muted : textMain);
        g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        g.drawText(names[i], x, 352, 138, 18, juce::Justification::centred);
        g.setColour(muted);
        g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.drawText("GAIN", x, 444, 138, 15, juce::Justification::centred);
        g.drawText("FREQUENCY", x, 536, 138, 15, juce::Justification::centred);
    }

    drawSection(g, { 18, 565, 225, 188 }, "DE-ESSER");
    drawSection(g, { 255, 565, 480, 188 }, "COMPRESSOR");
    drawSection(g, { 747, 565, 205, 188 }, "SATURATION");
    drawSection(g, { 964, 565, 198, 188 }, "AIR");
    g.setColour(muted);
    g.setFont(juce::FontOptions(10.5f));
    g.drawText("THRESHOLD", 25, 590, 100, 16, juce::Justification::centred);
    g.drawText("AMOUNT", 133, 590, 100, 16, juce::Justification::centred);
    const char* compLabels[] { "THRESHOLD", "RATIO", "ATTACK", "RELEASE", "MAKEUP" };
    for (int i = 0; i < 5; ++i)
        g.drawText(compLabels[i], 263 + i * 94, 590, 92, 16, juce::Justification::centred);
    g.drawText("DRIVE", 755, 590, 90, 16, juce::Justification::centred);
    g.drawText("MIX", 855, 590, 90, 16, juce::Justification::centred);
    g.drawText("FREQUENCY", 977, 590, 170, 16, juce::Justification::centred);
    g.drawText("AIR GAIN", 1000, 682, 125, 16, juce::Justification::centred);
}

void ChannelStripAudioProcessorEditor::resized()
{
    eqDisplay.setBounds(18, 72, 1144, 275);
    for (int i = 0; i < 8; ++i)
    {
        const int x = 20 + i * 142;
        eqGainSliders[(size_t) i].setBounds(x + 26, 365, 86, 78);
        eqFreqSliders[(size_t) i].setBounds(x + 26, 458, 86, 78);
    }

    deEssThresh.setBounds(34, 606, 90, 128);
    deEssAmount.setBounds(137, 606, 90, 128);
    compThresh.setBounds(264, 606, 90, 128);
    compRatio.setBounds(358, 606, 90, 128);
    compAttack.setBounds(452, 606, 90, 128);
    compRelease.setBounds(546, 606, 90, 128);
    compMakeup.setBounds(640, 606, 90, 128);
    satDrive.setBounds(765, 606, 86, 128);
    satMix.setBounds(858, 606, 86, 128);
    airFreqBox.setBounds(990, 610, 145, 28);
    airGain.setBounds(1018, 650, 90, 95);
}
