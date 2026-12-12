#include "PluginEditor.h"

using namespace juce;

// ---------------------------------------------------------------- estilo
EQLookAndFeel::EQLookAndFeel()
{
    setColour (Slider::textBoxTextColourId, col::white);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId, col::node);
    setColour (Label::textColourId, col::grey);
}

void EQLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height,
                                      float pos, float startAngle, float endAngle, Slider& s)
{
    auto bounds = Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (6.0f);
    const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float thickness = 2.5f;
    const float arcR = radius - thickness * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (col::dark);
    g.strokePath (track, PathStrokeType (thickness, PathStrokeType::curved, PathStrokeType::rounded));

    const bool bipolar = s.getProperties().contains ("bipolar");
    const float from = bipolar ? startAngle + 0.5f * (endAngle - startAngle) : startAngle;
    Path value;
    value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, jmin (from, angle), jmax (from, angle), true);
    g.setColour (col::white);
    g.strokePath (value, PathStrokeType (thickness, PathStrokeType::curved, PathStrokeType::rounded));

    const float kr = arcR * 0.72f;
    g.setColour (col::black);
    g.fillEllipse (Rectangle<float> (kr * 2.0f, kr * 2.0f).withCentre (centre));
    g.setColour (col::grey);
    g.drawEllipse (Rectangle<float> (kr * 2.0f, kr * 2.0f).withCentre (centre), 1.0f);

    Line<float> mark (centre.x + kr * 0.4f * std::sin (angle), centre.y - kr * 0.4f * std::cos (angle),
                      centre.x + kr * 0.9f * std::sin (angle), centre.y - kr * 0.9f * std::cos (angle));
    g.setColour (col::white);
    g.drawLine (mark, 2.0f);
}

// ---------------------------------------------------------------- grafico
EQGraph::EQGraph (EQProcessor& p) : proc (p)
{
    for (int i = 0; i < EQProcessor::numBands; ++i)
    {
        const String n (i + 1);
        fP[i] = dynamic_cast<AudioParameterFloat*> (p.apvts.getParameter ("freq" + n));
        gP[i] = dynamic_cast<AudioParameterFloat*> (p.apvts.getParameter ("gain" + n));
        qP[i] = dynamic_cast<AudioParameterFloat*> (p.apvts.getParameter ("q" + n));
    }
    for (size_t i = 0; i < window.size(); ++i)
        window[i] = 0.5f - 0.5f * std::cos (2.0f * MathConstants<float>::pi * (float) i / (float) (window.size() - 1));

    startTimerHz (30);
}

void EQGraph::resized()
{
    plot = getLocalBounds().toFloat().withTrimmedLeft (38.0f).withTrimmedRight (14.0f)
                                     .withTrimmedTop (12.0f).withTrimmedBottom (24.0f);
}

float EQGraph::freqToX (float f) const { return plot.getX() + plot.getWidth() * std::log (f / 20.0f) / std::log (1000.0f); }
float EQGraph::xToFreq (float x) const { return 20.0f * std::pow (1000.0f, (x - plot.getX()) / plot.getWidth()); }
float EQGraph::gainToY (float db) const { return plot.getCentreY() - db / 18.0f * plot.getHeight() * 0.5f; }
float EQGraph::yToGain (float y) const { return (plot.getCentreY() - y) / (plot.getHeight() * 0.5f) * 18.0f; }

void EQGraph::timerCallback()
{
    float data[4096] = {};
    proc.readFifo (data);
    for (size_t i = 0; i < window.size(); ++i)
        data[i] *= window[i];
    fft.performFrequencyOnlyForwardTransform (data);

    for (size_t k = 0; k < spectrum.size(); ++k)
    {
        const float m = data[k] / (2048.0f * 0.25f);
        const float db = Decibels::gainToDecibels (m, -120.0f);
        const float target = jlimit (0.0f, 1.0f, (db + 96.0f) / 90.0f);
        spectrum[k] = target > spectrum[k] ? target : spectrum[k] * 0.85f + target * 0.15f;
    }
    repaint();
}

void EQGraph::paint (Graphics& g)
{
    g.setColour (col::panel);
    g.fillRect (getLocalBounds());
    g.setFont (Font (FontOptions (11.0f)));

    // rejilla de frecuencias
    const float fl[] = { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
    const char* fn[] = { "20", "50", "100", "200", "500", "1k", "2k", "5k", "10k", "20k" };
    for (int i = 0; i < 10; ++i)
    {
        const float x = freqToX (fl[i]);
        g.setColour (col::grid);
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (col::grey);
        g.drawText (fn[i], Rectangle<float> (x - 20.0f, plot.getBottom() + 4.0f, 40.0f, 14.0f), Justification::centred);
    }
    // rejilla de dB
    for (int db = -18; db <= 18; db += 6)
    {
        const float y = gainToY ((float) db);
        g.setColour (db == 0 ? col::dark.brighter (0.4f) : col::grid);
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (col::grey);
        g.drawText (String (db), Rectangle<float> (0.0f, y - 7.0f, 34.0f, 14.0f), Justification::centredRight);
    }

    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (plot.toNearestInt());

    // espectro (gris)
    double sr = proc.getSampleRate();
    if (sr <= 0.0) sr = 44100.0;
    {
        Path sp;
        sp.startNewSubPath (plot.getX(), plot.getBottom());
        for (float x = plot.getX(); x <= plot.getRight(); x += 2.0f)
        {
            const float f = xToFreq (x);
            const int bin = jlimit (0, 1023, (int) (f * 2048.0f / (float) sr));
            sp.lineTo (x, plot.getBottom() - spectrum[(size_t) bin] * plot.getHeight() * 0.9f);
        }
        sp.lineTo (plot.getRight(), plot.getBottom());
        sp.closeSubPath();
        g.setColour (col::node.withAlpha (0.35f));
        g.fillPath (sp);
    }

    // curva total (blanca)
    EQProcessor::Coeffs::Ptr c[EQProcessor::numBands];
    for (int b = 0; b < EQProcessor::numBands; ++b)
        c[b] = EQProcessor::makeCoeffs (b, sr, fP[b]->get(), gP[b]->get(), qP[b]->get());

    Path curve;
    bool first = true;
    for (float x = plot.getX(); x <= plot.getRight(); x += 2.0f)
    {
        const float f = xToFreq (x);
        double mag = 1.0;
        for (int b = 0; b < EQProcessor::numBands; ++b)
            mag *= c[b]->getMagnitudeForFrequency ((double) f, sr);
        const float db = jlimit (-30.0f, 30.0f, Decibels::gainToDecibels ((float) mag));
        const float y = gainToY (db);
        if (first) { curve.startNewSubPath (x, y); first = false; }
        else curve.lineTo (x, y);
    }
    Path fill (curve);
    fill.lineTo (plot.getRight(), gainToY (0.0f));
    fill.lineTo (plot.getX(), gainToY (0.0f));
    fill.closeSubPath();
    g.setColour (col::white.withAlpha (0.07f));
    g.fillPath (fill);
    g.setColour (col::white);
    g.strokePath (curve, PathStrokeType (2.0f));

    // puntos de las bandas (grises)
    g.reduceClipRegion (getLocalBounds());
    for (int b = 0; b < EQProcessor::numBands; ++b)
    {
        const float x = jlimit (plot.getX(), plot.getRight(), freqToX (fP[b]->get()));
        const float y = jlimit (plot.getY(), plot.getBottom(), gainToY (gP[b]->get()));
        const auto r = Rectangle<float> (18.0f, 18.0f).withCentre ({ x, y });
        const bool sel = (b == selected);
        g.setColour (sel ? col::white : col::node);
        g.fillEllipse (r);
        g.setColour (col::white);
        g.drawEllipse (r, 1.5f);
        g.setColour (sel ? col::black : col::white);
        g.drawText (String (b + 1), r, Justification::centred);
    }
}

int EQGraph::findNode (Point<float> p) const
{
    int best = -1;
    float bestDist = 16.0f;
    for (int b = 0; b < EQProcessor::numBands; ++b)
    {
        const Point<float> n (freqToX (fP[b]->get()), gainToY (gP[b]->get()));
        const float d = n.getDistanceFrom (p);
        if (d < bestDist) { bestDist = d; best = b; }
    }
    return best;
}

void EQGraph::setParam (AudioParameterFloat* p, float value)
{
    p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void EQGraph::mouseDown (const MouseEvent& e)
{
    const int n = findNode (e.position);
    if (n < 0) return;
    selected = n;
    dragging = true;
    fP[n]->beginChangeGesture();
    gP[n]->beginChangeGesture();
}

void EQGraph::mouseDrag (const MouseEvent& e)
{
    if (! dragging) return;
    setParam (fP[selected], jlimit (20.0f, 20000.0f, xToFreq (e.position.x)));
    setParam (gP[selected], jlimit (-18.0f, 18.0f, yToGain (e.position.y)));
}

void EQGraph::mouseUp (const MouseEvent&)
{
    if (! dragging) return;
    dragging = false;
    fP[selected]->endChangeGesture();
    gP[selected]->endChangeGesture();
}

void EQGraph::mouseDoubleClick (const MouseEvent& e)
{
    const int n = findNode (e.position);
    if (n < 0) return;
    gP[n]->beginChangeGesture();
    setParam (gP[n], 0.0f);
    gP[n]->endChangeGesture();
}

void EQGraph::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    int n = findNode (e.position);
    if (n < 0) n = selected;
    selected = n;
    qP[n]->beginChangeGesture();
    setParam (qP[n], jlimit (0.1f, 10.0f, qP[n]->get() * std::exp (w.deltaY * 2.0f)));
    qP[n]->endChangeGesture();
}

// ---------------------------------------------------------------- editor
EQEditor::EQEditor (EQProcessor& p)
    : AudioProcessorEditor (&p), processor (p), graph (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (graph);

    const char* ids[3] = { "gain", "freq", "q" };
    const char* rows[3] = { "GAIN", "FREQ", "Q" };

    for (int r = 0; r < 3; ++r)
    {
        rowLabels[r].setText (rows[r], dontSendNotification);
        rowLabels[r].setJustificationType (Justification::centredRight);
        rowLabels[r].setFont (Font (FontOptions (12.0f)));
        addAndMakeVisible (rowLabels[r]);

        for (int b = 0; b < EQProcessor::numBands; ++b)
        {
            auto& s = sliders[r][b];
            s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle (Slider::TextBoxBelow, false, 80, 16);
            s.setRotaryParameters (degreesToRadians (225.0f), degreesToRadians (495.0f), true);

            if (r == 0)
            {
                s.getProperties().set ("bipolar", true);
                s.textFromValueFunction = [] (double v) { return String (v > 0.049 ? "+" : "") + String (v, 1) + " dB"; };
                s.valueFromTextFunction = [] (const String& t) { return (double) t.getFloatValue(); };
            }
            else if (r == 1)
            {
                s.textFromValueFunction = [] (double v) { return v >= 1000.0 ? String (v / 1000.0, 2) + " kHz" : String (roundToInt (v)) + " Hz"; };
                s.valueFromTextFunction = [] (const String& t) { return (double) t.getFloatValue() * (t.containsIgnoreCase ("k") ? 1000.0 : 1.0); };
            }
            else
            {
                s.textFromValueFunction = [] (double v) { return String (v, 2); };
                s.valueFromTextFunction = [] (const String& t) { return (double) t.getFloatValue(); };
            }

            const String id = String (ids[r]) + String (b + 1);
            attachments.push_back (std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, id, s));
            if (auto* par = p.apvts.getParameter (id))
                s.setDoubleClickReturnValue (true, par->convertFrom0to1 (par->getDefaultValue()));
            addAndMakeVisible (s);
        }
    }

    for (int b = 0; b < EQProcessor::numBands; ++b)
    {
        colLabels[b].setText (String (b + 1), dontSendNotification);
        colLabels[b].setJustificationType (Justification::centred);
        colLabels[b].setFont (Font (FontOptions (12.0f, Font::bold)));
        colLabels[b].setColour (Label::textColourId, col::white);
        addAndMakeVisible (colLabels[b]);
    }

    setSize (900, 650);
}

EQEditor::~EQEditor()
{
    setLookAndFeel (nullptr);
}

void EQEditor::paint (Graphics& g)
{
    g.fillAll (col::black);
    g.setColour (col::white);
    g.setFont (Font (FontOptions (28.0f, Font::bold)));
    g.drawText ("EQ HENNYMOOD", getLocalBounds().removeFromTop (56), Justification::centred);
}

void EQEditor::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (56);
    graph.setBounds (area.removeFromTop (330).reduced (20, 0));
    area.removeFromTop (6);

    auto grid = area.reduced (20, 0);
    auto header = grid.removeFromTop (18);
    auto labelCol = grid.removeFromLeft (50);
    header.removeFromLeft (50);

    const int colW = grid.getWidth() / EQProcessor::numBands;
    const int rowH = grid.getHeight() / 3;

    for (int b = 0; b < EQProcessor::numBands; ++b)
        colLabels[b].setBounds (header.getX() + b * colW, header.getY(), colW, header.getHeight());

    for (int r = 0; r < 3; ++r)
    {
        rowLabels[r].setBounds (labelCol.getX(), grid.getY() + r * rowH, labelCol.getWidth() - 6, rowH - 16);
        for (int b = 0; b < EQProcessor::numBands; ++b)
            sliders[r][b].setBounds (Rectangle<int> (grid.getX() + b * colW, grid.getY() + r * rowH, colW, rowH)
                                         .withSizeKeepingCentre (colW - 10, rowH));
    }
}
