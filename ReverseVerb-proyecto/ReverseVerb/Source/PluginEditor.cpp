#include "PluginEditor.h"

static const juce::Colour kAccent (0xff9b5cf0);

// ---------------- WaveView ----------------
void WaveView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff0e0a17));
    g.fillRoundedRectangle (b, 10.0f);

    const bool data = proc.hasData (isResult);
    if (! data)
    {
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.setFont (14.0f);
        g.drawText (isResult ? "Aqui aparece el reverse" : "Pulsa CAPTURE y reproduce el audio",
                    getLocalBounds(), juce::Justification::centred);
    }
    else
    {
        g.setColour (juce::Colour (isResult ? 0xffc9a4ff : 0xff9b5cf0));
        auto pk = proc.getPeaks (isResult, getWidth());
        const float h = b.getHeight() * 0.5f;
        for (int x = 0; x < (int) pk.size(); ++x)
        {
            const float a = juce::jmax (1.0f, pk[(size_t) x] * h * 0.95f);
            g.drawVerticalLine (x, h - a, h + a);
        }
    }

    if (! isResult && data)
    {
        const float mx = proc.pointNorm.load() * (float) getWidth();
        g.setColour (juce::Colours::white);
        g.fillRect (mx - 1.0f, 0.0f, 2.0f, b.getHeight());
        juce::Path tri;
        tri.addTriangle (mx - 7.0f, 0.0f, mx + 7.0f, 0.0f, mx, 9.0f);
        g.setColour (juce::Colour (0xffc9a4ff));
        g.fillPath (tri);
    }

    g.setColour (isResult && data ? kAccent : juce::Colour (0xff2c2150));
    g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);
}

void WaveView::handle (const juce::MouseEvent& e)
{
    if (! isResult)
    {
        if (proc.isCapturing() || ! proc.hasData (false)) return;
        proc.pointNorm = juce::jlimit (0.0f, 0.98f, (float) e.x / (float) juce::jmax (1, getWidth()));
        proc.dirty = true;
        repaint();
    }
    else if (e.mouseWasDraggedSinceMouseDown() && ! dragging && proc.hasData (true))
    {
        auto f = proc.exportWav();
        if (f.existsAsFile())
        {
            dragging = true;
            juce::DragAndDropContainer::performExternalDragDropOfFiles (
                { f.getFullPathName() }, false, this, [this] { dragging = false; });
        }
    }
}

// ---------------- Editor ----------------
ReverseVerbAudioProcessorEditor::ReverseVerbAudioProcessorEditor (ReverseVerbAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    lnf.setColour (juce::Slider::rotarySliderFillColourId, kAccent);
    lnf.setColour (juce::Slider::thumbColourId, juce::Colour (0xffc9a4ff));
    lnf.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff2c2150));
    lnf.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1b1530));
    lnf.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1b1530));
    lnf.setColour (juce::ToggleButton::tickColourId, kAccent);
    setLookAndFeel (&lnf);

    addAndMakeVisible (srcView);
    addAndMakeVisible (resView);

    for (auto* l : { &lSrc, &lRes, &status })
    {
        addAndMakeVisible (*l);
        l->setColour (juce::Label::textColourId, juce::Colour (0xff8f84ad));
        l->setFont (juce::FontOptions (12.0f));
    }
    lSrc.setText ("SAMPLE  -  toca la onda para elegir el punto", juce::dontSendNotification);
    lRes.setText ("REVERSE  -  arrastra la onda al Playlist", juce::dontSendNotification);

    for (auto* b : { &capBtn, &prevBtn, &stopBtn, &openBtn })
        addAndMakeVisible (*b);
    capBtn.setColour (juce::TextButton::buttonColourId, kAccent);
    capBtn.onClick = [this] { if (proc.isCapturing()) proc.stopCapture(); else proc.startCapture(); };
    prevBtn.onClick = [this] { if (proc.hasData (true)) proc.startPreview(); };
    stopBtn.onClick = [this] { proc.stopPreview(); };
    openBtn.onClick = [this] { auto f = proc.exportWav(); if (f.existsAsFile()) f.revealToUser(); };

    lenBox.addItemList ({ "1/2 bar", "1 bar", "2 bars", "4 bars" }, 1);
    divBox.addItemList ({ "1/4", "1/8", "1/16" }, 1);
    addAndMakeVisible (lenBox);
    addAndMakeVisible (divBox);
    addAndMakeVisible (lcBtn);
    for (auto* l : { &lLen, &lDiv })
    {
        addAndMakeVisible (*l);
        l->setColour (juce::Label::textColourId, juce::Colour (0xffece6fa));
    }
    lLen.setText ("LENGTH", juce::dontSendNotification);
    lDiv.setText ("TREM SYNC", juce::dontSendNotification);
    lLen.attachToComponent (&lenBox, false);
    lDiv.attachToComponent (&divBox, false);

    setupSlider (sSize, lSize, "SIZE");
    setupSlider (sTone, lTone, "TONE");
    setupSlider (sWidth, lWidth, "WIDTH");
    setupSlider (sTrem, lTrem, "TREMOLO");
    setupSlider (sOut, lOut, "OUTPUT");

    aSize = std::make_unique<SliderAtt> (proc.apvts, "size", sSize);
    aTone = std::make_unique<SliderAtt> (proc.apvts, "tone", sTone);
    aWidth = std::make_unique<SliderAtt> (proc.apvts, "width", sWidth);
    aTrem = std::make_unique<SliderAtt> (proc.apvts, "trem", sTrem);
    aOut = std::make_unique<SliderAtt> (proc.apvts, "out", sOut);
    aLen = std::make_unique<ComboAtt> (proc.apvts, "length", lenBox);
    aDiv = std::make_unique<ComboAtt> (proc.apvts, "div", divBox);
    aLc = std::make_unique<ButtonAtt> (proc.apvts, "lowcut", lcBtn);

    setSize (640, 600);
    startTimerHz (10);
    proc.dirty = true;
}

ReverseVerbAudioProcessorEditor::~ReverseVerbAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ReverseVerbAudioProcessorEditor::setupSlider (juce::Slider& s, juce::Label& l, const juce::String& name)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 18);
    addAndMakeVisible (s);
    addAndMakeVisible (l);
    l.setText (name, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setColour (juce::Label::textColourId, juce::Colour (0xffece6fa));
    l.attachToComponent (&s, false);
}

void ReverseVerbAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff231a40), 0, 0,
                                             juce::Colour (0xff0f0b18), 0, (float) getHeight(), false));
    g.fillAll();
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    g.drawText ("R E V E R S E   V E R B", 20, 12, getWidth() - 40, 30, juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xff8f84ad));
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("Prod: Christian Chavez Eulogio", 20, 40, getWidth() - 40, 18, juce::Justification::centredLeft);
}

void ReverseVerbAudioProcessorEditor::resized()
{
    auto r = getLocalBounds().reduced (20);
    r.removeFromTop (48);

    lSrc.setBounds (r.removeFromTop (18));
    srcView.setBounds (r.removeFromTop (100));
    status.setBounds (r.removeFromTop (22));
    lRes.setBounds (r.removeFromTop (18));
    resView.setBounds (r.removeFromTop (100));
    r.removeFromTop (10);

    auto row = r.removeFromTop (34);
    const int bw = (row.getWidth() - 24) / 4;
    capBtn.setBounds (row.removeFromLeft (bw)); row.removeFromLeft (8);
    prevBtn.setBounds (row.removeFromLeft (bw)); row.removeFromLeft (8);
    stopBtn.setBounds (row.removeFromLeft (bw)); row.removeFromLeft (8);
    openBtn.setBounds (row);

    r.removeFromTop (34);
    auto row2 = r.removeFromTop (28);
    lenBox.setBounds (row2.removeFromLeft (120)); row2.removeFromLeft (16);
    divBox.setBounds (row2.removeFromLeft (120)); row2.removeFromLeft (16);
    lcBtn.setBounds (row2.removeFromLeft (110));

    r.removeFromTop (30);
    auto knobs = r.removeFromTop (110);
    const int kw = knobs.getWidth() / 5;
    for (auto* s : { &sSize, &sTone, &sWidth, &sTrem, &sOut })
        s->setBounds (knobs.removeFromLeft (kw).reduced (8, 0));
}

void ReverseVerbAudioProcessorEditor::timerCallback()
{
    const bool cap = proc.isCapturing();
    capBtn.setButtonText (cap ? "STOP CAPTURE" : "CAPTURE");
    if (proc.dirty.exchange (false) && ! cap)
        proc.render();

    const double s = proc.getCapturedSeconds();
    status.setText (cap ? "Grabando... reproduce el audio en FL Studio"
                        : (s > 0.0 ? "Captura: " + juce::String (s, 1) + " s. El reverse termina en el punto marcado."
                                   : "Pulsa CAPTURE y reproduce el audio"),
                    juce::dontSendNotification);
    srcView.repaint();
    resView.repaint();
}
