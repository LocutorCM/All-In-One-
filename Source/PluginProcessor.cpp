#include "PluginProcessor.h"
#include "PluginEditor.h"

ChannelStripAudioProcessor::ChannelStripAudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    for (auto& level : analyserSpectrum)
        level.store(-100.0f, std::memory_order_relaxed);
}

juce::AudioProcessorValueTreeState::ParameterLayout ChannelStripAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> parameters;
    auto addFloat = [&parameters](const juce::String& id, const juce::String& name,
                                  float min, float max, float initial, float step = 0.01f)
    {
        parameters.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float>(min, max, step), initial));
    };

    addFloat("deEssThresh", "De-Esser Threshold", -40.0f, 0.0f, -18.0f);
    addFloat("deEssAmount", "De-Esser Amount", 0.0f, 100.0f, 0.0f);
    const float defaults[8] { 30.0f, 100.0f, 300.0f, 1000.0f, 2500.0f, 5000.0f, 10000.0f, 18000.0f };
    for (int i = 0; i < 8; ++i)
    {
        const auto index = juce::String(i);
        parameters.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "eqFreq" + index, 1 }, "EQ Frequency " + juce::String(i + 1),
            juce::NormalisableRange<float>(20.0f, 20000.0f, 1.0f, 0.25f), defaults[i]));
        addFloat("eqGain" + index, "EQ Gain " + juce::String(i + 1), -18.0f, 18.0f, 0.0f);
        addFloat("eqQ" + index, "EQ Q " + juce::String(i + 1), 0.3f, 8.0f, i == 0 || i == 7 ? 0.71f : 1.0f);
    }
    addFloat("compThresh", "Compressor Threshold", -48.0f, 0.0f, -15.0f);
    addFloat("compRatio", "Compressor Ratio", 1.0f, 12.0f, 3.0f);
    addFloat("compAttack", "Compressor Attack", 0.5f, 100.0f, 15.0f);
    addFloat("compRelease", "Compressor Release", 10.0f, 500.0f, 120.0f);
    addFloat("compMakeup", "Compressor Makeup", 0.0f, 24.0f, 0.0f);
    addFloat("satDrive", "Saturation Drive", 0.0f, 100.0f, 0.0f);
    addFloat("satMix", "Saturation Mix", 0.0f, 100.0f, 100.0f);
    parameters.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "airFreq", 1 }, "Air Frequency",
        juce::StringArray { "16 kHz", "20 kHz" }, 0));
    addFloat("airGain", "Air Gain", 0.0f, 12.0f, 0.0f);
    return { parameters.begin(), parameters.end() };
}

ChannelStripDSP::Parameters ChannelStripAudioProcessor::getCurrentParameters() const
{
    ChannelStripDSP::Parameters p;
    const auto get = [this](const juce::String& id) { return apvts.getRawParameterValue(id)->load(); };
    p.deEssThreshDb = get("deEssThresh");
    p.deEssAmount = get("deEssAmount");
    for (int i = 0; i < 8; ++i)
    {
        const auto index = juce::String(i);
        p.eqFreqs[(size_t) i] = get("eqFreq" + index);
        p.eqGains[(size_t) i] = get("eqGain" + index);
        p.eqQs[(size_t) i] = get("eqQ" + index);
    }
    p.compThreshDb = get("compThresh");
    p.compRatio = get("compRatio");
    p.compAttackMs = get("compAttack");
    p.compReleaseMs = get("compRelease");
    p.compMakeupDb = get("compMakeup");
    p.satDrive = get("satDrive");
    p.satMix = get("satMix");
    p.airFreqHz = get("airFreq") < 0.5f ? 16000.0f : 20000.0f;
    p.airGainDb = get("airGain");
    return p;
}

float ChannelStripAudioProcessor::getMagnitudeForFrequency(float frequency) const
{
    return dsp.getMagnitudeForFrequency(frequency, getCurrentParameters());
}

void ChannelStripAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(samplesPerBlock),
                                  static_cast<juce::uint32>(getTotalNumOutputChannels()) };
    dsp.prepare(spec);
    analyserWritePosition = 0;
    analyserSamplesReady = 0;
    analyserFftData.fill(0.0f);
    for (auto& level : analyserSpectrum)
        level.store(-100.0f, std::memory_order_relaxed);
}

void ChannelStripAudioProcessor::pushAnalyserSample(float sample) noexcept
{
    constexpr int fftSize = 2048;
    analyserFftData[(size_t) analyserWritePosition] = sample;
    ++analyserWritePosition;
    if (analyserWritePosition >= fftSize)
    {
        analyserWritePosition = 0;
        analyserSamplesReady = fftSize;
    }
    else if (analyserSamplesReady < fftSize)
    {
        ++analyserSamplesReady;
    }

    if (analyserSamplesReady == fftSize && analyserWritePosition == 0)
        updateAnalyserFrame();
}

void ChannelStripAudioProcessor::updateAnalyserFrame() noexcept
{
    constexpr int fftSize = 2048;
    analyserWindow.multiplyWithWindowingTable(analyserFftData.data(), fftSize);
    analyserFFT.performFrequencyOnlyForwardTransform(analyserFftData.data());

    for (int bin = 0; bin < analyserBins; ++bin)
    {
        const float magnitude = (analyserFftData[(size_t) bin] * 2.0f) / static_cast<float>(fftSize);
        const float db = juce::Decibels::gainToDecibels(magnitude, -100.0f);
        const float previous = analyserSpectrum[(size_t) bin].load(std::memory_order_relaxed);
        const float smoothing = db > previous ? 0.62f : 0.18f;
        analyserSpectrum[(size_t) bin].store(previous + (db - previous) * smoothing, std::memory_order_relaxed);
    }
}

bool ChannelStripAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo();
}

void ChannelStripAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    dsp.process(buffer, getCurrentParameters());

    const int channels = buffer.getNumChannels();
    const int samples = buffer.getNumSamples();
    for (int i = 0; i < samples; ++i)
    {
        const float left = buffer.getSample(0, i);
        const float right = channels > 1 ? buffer.getSample(1, i) : left;
        pushAnalyserSample((left + right) * 0.5f);
    }
}

juce::AudioProcessorEditor* ChannelStripAudioProcessor::createEditor()
{
    return new ChannelStripAudioProcessorEditor(*this);
}

void ChannelStripAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void ChannelStripAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChannelStripAudioProcessor();
}
