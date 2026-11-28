#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include <array>

class AllInOneLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider(juce::Graphics&, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider&) override;
};

class EqCurveDisplay : public juce::Component, private juce::Timer
{
public:
    explicit EqCurveDisplay(ChannelStripAudioProcessor& p) : processor(p) { startTimerHz(30); }
    void paint(juce::Graphics& g) override;
private:
    void timerCallback() override { repaint(); }
    ChannelStripAudioProcessor& processor;
};

class ChannelStripAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ChannelStripAudioProcessorEditor(ChannelStripAudioProcessor&);
    ~ChannelStripAudioProcessorEditor() override = default;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { repaint(); }
    void setupKnob(juce::Slider&, const juce::String& suffix);
    void drawSection(juce::Graphics&, juce::Rectangle<int>, const juce::String&);
    ChannelStripAudioProcessor& audioProcessor;
    AllInOneLookAndFeel customLookAndFeel;
    EqCurveDisplay eqDisplay;
    std::array<juce::Slider, 8> eqFreqSliders, eqGainSliders;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 8> eqFreqAtt, eqGainAtt;
    juce::Slider deEssThresh, deEssAmount;
    juce::Slider compThresh, compRatio, compAttack, compRelease, compMakeup;
    juce::Slider satDrive, satMix, airGain;
    juce::ComboBox airFreqBox;
    using SAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<SAtt> deEssThreshAtt, deEssAmountAtt, compThreshAtt, compRatioAtt,
        compAttackAtt, compReleaseAtt, compMakeupAtt, satDriveAtt, satMixAtt, airGainAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> airFreqAtt;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChannelStripAudioProcessorEditor)
};
