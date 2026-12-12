#pragma once
#include "PluginProcessor.h"

namespace col
{
    inline const juce::Colour black  { 0xff0a0a0a };
    inline const juce::Colour panel  { 0xff101010 };
    inline const juce::Colour grid   { 0xff262626 };
    inline const juce::Colour dark   { 0xff2a2a2a };
    inline const juce::Colour grey   { 0xff8a8a8a };
    inline const juce::Colour node   { 0xff5c5c5c };
    inline const juce::Colour white  { 0xfff2f2f2 };
}

class EQLookAndFeel : public juce::LookAndFeel_V4
{
public:
    EQLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle,
                           juce::Slider&) override;
};

// Grafico de la curva con las 7 bandas arrastrables
class EQGraph : public juce::Component, private juce::Timer
{
public:
    explicit EQGraph (EQProcessor&);
    ~EQGraph() override { stopTimer(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override;
    float freqToX (float f) const;
    float xToFreq (float x) const;
    float gainToY (float db) const;
    float yToGain (float y) const;
    int findNode (juce::Point<float> p) const;
    static void setParam (juce::AudioParameterFloat* p, float value);

    EQProcessor& proc;
    juce::Rectangle<float> plot;
    juce::AudioParameterFloat* fP[EQProcessor::numBands];
    juce::AudioParameterFloat* gP[EQProcessor::numBands];
    juce::AudioParameterFloat* qP[EQProcessor::numBands];

    juce::dsp::FFT fft { 11 };
    std::array<float, 2048> window {};
    std::array<float, 1024> spectrum {};
    int selected = 0;
    bool dragging = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EQGraph)
};

class EQEditor : public juce::AudioProcessorEditor
{
public:
    explicit EQEditor (EQProcessor&);
    ~EQEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    EQProcessor& processor;
    EQLookAndFeel lnf;
    EQGraph graph;

    juce::Slider sliders[3][EQProcessor::numBands]; // 0 = gain, 1 = freq, 2 = q
    juce::Label rowLabels[3];
    juce::Label colLabels[EQProcessor::numBands];
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EQEditor)
};
