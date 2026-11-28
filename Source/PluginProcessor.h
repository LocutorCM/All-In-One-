#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "ChannelStripDSP.h"
#include <array>
#include <atomic>

class ChannelStripAudioProcessor : public juce::AudioProcessor
{
public:
    ChannelStripAudioProcessor();
    ~ChannelStripAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "All In One"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    ChannelStripDSP::Parameters getCurrentParameters() const;
    float getMagnitudeForFrequency(float frequency) const;
    float getGainReductionDb() const { return dsp.getGainReductionDb(); }
    float getAnalyserLevel(int bin) const
    {
        return analyserSpectrum[(size_t) juce::jlimit(0, analyserBins - 1, bin)].load(std::memory_order_relaxed);
    }

    static constexpr int analyserBins = 1024;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    void pushAnalyserSample(float sample) noexcept;
    void updateAnalyserFrame() noexcept;

    ChannelStripDSP dsp;
    juce::dsp::FFT analyserFFT { 11 };
    juce::dsp::WindowingFunction<float> analyserWindow { 2048, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, 4096> analyserFftData {};
    std::array<std::atomic<float>, analyserBins> analyserSpectrum {};
    int analyserWritePosition = 0;
    int analyserSamplesReady = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChannelStripAudioProcessor)
};
