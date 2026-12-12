#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

EQProcessor::Coeffs::Ptr EQProcessor::makeCoeffs (int band, double sr, float f, float gDb, float q)
{
    f = jlimit (20.0f, (float) (sr * 0.45), f);
    q = jmax (0.05f, q);
    const float gain = Decibels::decibelsToGain (gDb);
    if (band == 0)             return Coeffs::makeLowShelf (sr, f, q, gain);
    if (band == numBands - 1)  return Coeffs::makeHighShelf (sr, f, q, gain);
    return Coeffs::makePeakFilter (sr, f, q, gain);
}

AudioProcessorValueTreeState::ParameterLayout EQProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;
    const float defFreq[numBands] = { 60.0f, 150.0f, 400.0f, 1000.0f, 2500.0f, 6000.0f, 12000.0f };

    for (int i = 0; i < numBands; ++i)
    {
        const String n (i + 1);

        NormalisableRange<float> fr (20.0f, 20000.0f, 0.0f);
        fr.setSkewForCentre (632.0f);
        NormalisableRange<float> qr (0.1f, 10.0f, 0.01f);
        qr.setSkewForCentre (1.0f);

        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "freq" + n, 1 }, "Band " + n + " Freq", fr, defFreq[i]));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "gain" + n, 1 }, "Band " + n + " Gain",
                                                           NormalisableRange<float> (-18.0f, 18.0f, 0.1f), 0.0f));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "q" + n, 1 }, "Band " + n + " Q", qr,
                                                           (i == 0 || i == numBands - 1) ? 0.71f : 1.0f));
    }
    return layout;
}

EQProcessor::EQProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (int i = 0; i < numBands; ++i)
    {
        const String n (i + 1);
        freqP[i] = apvts.getRawParameterValue ("freq" + n);
        gainP[i] = apvts.getRawParameterValue ("gain" + n);
        qP[i]    = apvts.getRawParameterValue ("q" + n);
    }
    for (auto& row : last)
        for (auto& v : row)
            v = -1.0e9f;
}

bool EQProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void EQProcessor::prepareToPlay (double, int)
{
    for (auto& ch : filters)
        for (auto& f : ch)
            f.reset();
    for (auto& row : last)
        for (auto& v : row)
            v = -1.0e9f;
}

void EQProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

    const int numCh = jmin (2, buffer.getNumChannels());
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, n);

    const double sr = getSampleRate() > 0 ? getSampleRate() : 44100.0;

    for (int b = 0; b < numBands; ++b)
    {
        const float f = freqP[b]->load(), g = gainP[b]->load(), q = qP[b]->load();
        if (f != last[0][b] || g != last[1][b] || q != last[2][b])
        {
            last[0][b] = f; last[1][b] = g; last[2][b] = q;
            auto c = makeCoeffs (b, sr, f, g, q);
            for (int ch = 0; ch < 2; ++ch)
                filters[ch][b].coefficients = c;
        }
    }

    for (int ch = 0; ch < numCh; ++ch)
    {
        float* d = buffer.getWritePointer (ch);
        for (int i = 0; i < n; ++i)
        {
            float x = d[i];
            for (int b = 0; b < numBands; ++b)
                x = filters[ch][b].processSample (x);
            d[i] = x;
        }
    }

    // para el analizador de espectro
    if (numCh > 0)
    {
        int pos = fifoPos.load();
        for (int i = 0; i < n; ++i)
        {
            float s = 0.0f;
            for (int ch = 0; ch < numCh; ++ch)
                s += buffer.getSample (ch, i);
            fifo[(size_t) pos] = s / (float) numCh;
            pos = (pos + 1) & (fifoSize - 1);
        }
        fifoPos.store (pos);
    }
}

void EQProcessor::readFifo (float* dest) const
{
    const int pos = fifoPos.load();
    for (int i = 0; i < fifoSize; ++i)
        dest[i] = fifo[(size_t) ((pos + i) & (fifoSize - 1))];
}

AudioProcessorEditor* EQProcessor::createEditor()
{
    return new EQEditor (*this);
}

void EQProcessor::getStateInformation (MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void EQProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EQProcessor();
}
