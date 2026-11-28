#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>

class ChannelStripDSP
{
public:
    static constexpr int numEqBands = 8;

    struct Parameters
    {
        float deEssThreshDb = -18.0f;
        float deEssAmount = 0.0f;
        std::array<float, numEqBands> eqFreqs { 30.0f, 100.0f, 300.0f, 1000.0f, 2500.0f, 5000.0f, 10000.0f, 18000.0f };
        std::array<float, numEqBands> eqGains {};
        std::array<float, numEqBands> eqQs { 0.71f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.71f };
        float compThreshDb = -15.0f;
        float compRatio = 3.0f;
        float compAttackMs = 15.0f;
        float compReleaseMs = 120.0f;
        float compMakeupDb = 0.0f;
        float satDrive = 0.0f;
        float satMix = 100.0f;
        float airFreqHz = 16000.0f;
        float airGainDb = 0.0f;
    };

    void prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate;
        for (int ch = 0; ch < 2; ++ch)
        {
            deEssDetector[ch].reset();
            airFilter[ch].reset();
            for (auto& filter : eqFilters[ch])
                filter.reset();
        }
        deEssEnvelope = compressorEnvelope = 0.0f;
        gainReductionDb.store(0.0f);
        prepared = true;
    }

    void process(juce::AudioBuffer<float>& buffer, const Parameters& p)
    {
        if (!prepared || buffer.getNumSamples() == 0)
            return;

        const int channels = juce::jmin(2, buffer.getNumChannels());
        const int samples = buffer.getNumSamples();
        updateFilters(p);

        const float deEssAttack = timeCoefficient(1.5f);
        const float deEssRelease = timeCoefficient(40.0f);
        const float compAttack = timeCoefficient(p.compAttackMs);
        const float compRelease = timeCoefficient(p.compReleaseMs);
        const float makeup = juce::Decibels::decibelsToGain(p.compMakeupDb);
        const float ratio = juce::jmax(1.0f, p.compRatio);
        const float wet = juce::jlimit(0.0f, 1.0f, p.satMix / 100.0f);
        const float drive = 1.0f + juce::jlimit(0.0f, 100.0f, p.satDrive) * 0.06f;
        const float normaliser = std::tanh(drive);
        float maxReduction = 0.0f;

        for (int i = 0; i < samples; ++i)
        {
            float s[2] { buffer.getSample(0, i), channels > 1 ? buffer.getSample(1, i) : buffer.getSample(0, i) };

            float sibL = deEssDetector[0].processSample(s[0]);
            float sibR = channels > 1 ? deEssDetector[1].processSample(s[1]) : sibL;
            const float sibLevel = juce::jmax(std::abs(sibL), std::abs(sibR));
            const float deEssCoeff = sibLevel > deEssEnvelope ? deEssAttack : deEssRelease;
            deEssEnvelope = deEssCoeff * deEssEnvelope + (1.0f - deEssCoeff) * sibLevel;
            const float sibDb = juce::Decibels::gainToDecibels(deEssEnvelope + 1.0e-9f);
            const float over = juce::jmax(0.0f, sibDb - p.deEssThreshDb);
            const float deEssGain = juce::Decibels::decibelsToGain(-over * 0.75f * p.deEssAmount / 100.0f);
            s[0] *= deEssGain;
            s[1] *= deEssGain;

            for (int ch = 0; ch < channels; ++ch)
                for (int band = 0; band < numEqBands; ++band)
                    s[ch] = eqFilters[ch][band].processSample(s[ch]);

            const float detector = juce::jmax(std::abs(s[0]), std::abs(s[1]));
            const float compCoeff = detector > compressorEnvelope ? compAttack : compRelease;
            compressorEnvelope = compCoeff * compressorEnvelope + (1.0f - compCoeff) * detector;
            const float levelDb = juce::Decibels::gainToDecibels(compressorEnvelope + 1.0e-9f);
            const float reduction = -juce::jmax(0.0f, levelDb - p.compThreshDb) * (1.0f - 1.0f / ratio);
            maxReduction = juce::jmin(maxReduction, reduction);
            const float compGain = juce::Decibels::decibelsToGain(reduction) * makeup;
            s[0] *= compGain;
            s[1] *= compGain;

            if (p.satDrive > 0.001f)
                for (int ch = 0; ch < channels; ++ch)
                {
                    const float saturated = std::tanh(s[ch] * drive) / normaliser;
                    s[ch] = s[ch] * (1.0f - wet) + saturated * wet;
                }

            for (int ch = 0; ch < channels; ++ch)
            {
                s[ch] = airFilter[ch].processSample(s[ch]);
                buffer.setSample(ch, i, s[ch]);
            }
        }
        gainReductionDb.store(maxReduction);
    }

    float getGainReductionDb() const { return gainReductionDb.load(); }

    float getMagnitudeForFrequency(float frequency, const Parameters& p) const
    {
        if (sampleRate <= 0.0)
            return 0.0f;
        double magnitude = 1.0;
        const double nyquist = sampleRate * 0.5;
        const float f = juce::jlimit(20.0f, static_cast<float>(nyquist * 0.95), frequency);
        for (int band = 0; band < numEqBands; ++band)
        {
            const float centre = juce::jlimit(20.0f, static_cast<float>(nyquist * 0.95), p.eqFreqs[(size_t) band]);
            const float q = juce::jlimit(0.2f, 10.0f, p.eqQs[(size_t) band]);
            juce::dsp::IIR::Coefficients<float>::Ptr coeff;
            if (band == 0)
                coeff = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, centre, q);
            else if (band == numEqBands - 1)
                coeff = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, centre, q);
            else
                coeff = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, centre, q,
                    juce::Decibels::decibelsToGain(p.eqGains[(size_t) band]));
            magnitude *= coeff->getMagnitudeForFrequency(f, sampleRate);
        }
        auto air = juce::dsp::IIR::Coefficients<float>::makeHighShelf(sampleRate,
            juce::jlimit(20.0f, static_cast<float>(nyquist * 0.95), p.airFreqHz), 0.55f,
            juce::Decibels::decibelsToGain(p.airGainDb));
        magnitude *= air->getMagnitudeForFrequency(f, sampleRate);
        return juce::Decibels::gainToDecibels(static_cast<float>(magnitude));
    }

private:
    double sampleRate = 44100.0;
    bool prepared = false;
    float deEssEnvelope = 0.0f, compressorEnvelope = 0.0f;
    std::atomic<float> gainReductionDb { 0.0f };
    juce::dsp::IIR::Filter<float> deEssDetector[2];
    std::array<juce::dsp::IIR::Filter<float>, numEqBands> eqFilters[2];
    juce::dsp::IIR::Filter<float> airFilter[2];

    float timeCoefficient(float milliseconds) const
    {
        const float seconds = juce::jmax(0.0001f, milliseconds * 0.001f);
        return std::exp(-1.0f / (seconds * static_cast<float>(sampleRate)));
    }

    void updateFilters(const Parameters& p)
    {
        auto detector = juce::dsp::IIR::Coefficients<float>::makeBandPass(sampleRate, 6500.0f, 2.5f);
        for (int ch = 0; ch < 2; ++ch)
            deEssDetector[ch].coefficients = detector;

        const float nyquistLimit = static_cast<float>(sampleRate * 0.45);
        for (int band = 0; band < numEqBands; ++band)
        {
            const float frequency = juce::jlimit(20.0f, nyquistLimit, p.eqFreqs[(size_t) band]);
            const float q = juce::jlimit(0.2f, 10.0f, p.eqQs[(size_t) band]);
            juce::dsp::IIR::Coefficients<float>::Ptr coefficients;
            if (band == 0)
                coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, frequency, q);
            else if (band == numEqBands - 1)
                coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, frequency, q);
            else
                coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, frequency, q,
                    juce::Decibels::decibelsToGain(p.eqGains[(size_t) band]));
            for (int ch = 0; ch < 2; ++ch)
                eqFilters[ch][(size_t) band].coefficients = coefficients;
        }

        auto air = juce::dsp::IIR::Coefficients<float>::makeHighShelf(sampleRate,
            juce::jlimit(20.0f, nyquistLimit, p.airFreqHz), 0.55f,
            juce::Decibels::decibelsToGain(p.airGainDb));
        for (int ch = 0; ch < 2; ++ch)
            airFilter[ch].coefficients = air;
    }
};
