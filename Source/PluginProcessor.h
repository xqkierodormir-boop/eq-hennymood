#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

class EQProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numBands = 7;
    static constexpr int fifoSize = 2048;

    using Coeffs = juce::dsp::IIR::Coefficients<float>;

    EQProcessor();
    ~EQProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "EQ HENNYMOOD"; }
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

    // banda 0 = low shelf, 1..5 = campana, 6 = high shelf
    static Coeffs::Ptr makeCoeffs (int band, double sr, float freq, float gainDb, float q);

    void readFifo (float* dest) const;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::dsp::IIR::Filter<float> filters[2][numBands];
    std::atomic<float>* freqP[numBands];
    std::atomic<float>* gainP[numBands];
    std::atomic<float>* qP[numBands];
    float last[3][numBands];

    std::array<float, fifoSize> fifo {};
    std::atomic<int> fifoPos { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EQProcessor)
};
