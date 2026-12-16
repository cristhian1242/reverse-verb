#pragma once
#include "PluginProcessor.h"

// Vista de onda: arriba el sample (eliges el punto), abajo el efecto (se arrastra a FL Studio)
class WaveView : public juce::Component
{
public:
    WaveView (ReverseVerbAudioProcessor& p, bool isResultView) : proc (p), isResult (isResultView) {}
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override { handle (e); }
    void mouseDrag (const juce::MouseEvent& e) override { handle (e); }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

private:
    void handle (const juce::MouseEvent& e);
    ReverseVerbAudioProcessor& proc;
    bool isResult;
    bool dragging = false;
};

class ReverseVerbAudioProcessorEditor : public juce::AudioProcessorEditor,
                                        private juce::Timer
{
public:
    explicit ReverseVerbAudioProcessorEditor (ReverseVerbAudioProcessor&);
    ~ReverseVerbAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setupSlider (juce::Slider&, juce::Label&, const juce::String& name);

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    ReverseVerbAudioProcessor& proc;
    juce::LookAndFeel_V4 lnf;

    WaveView srcView { proc, false }, resView { proc, true };
    juce::TextButton capBtn { "CAPTURE" }, prevBtn { "PREVIEW" }, stopBtn { "STOP" }, openBtn { "ABRIR WAV" };
    juce::ComboBox lenBox, divBox;
    juce::ToggleButton lcBtn { "LOW CUT" };
    juce::Slider sSize, sTone, sWidth, sTrem, sOut;
    juce::Label lSize, lTone, lWidth, lTrem, lOut, lLen, lDiv, status, lSrc, lRes;

    std::unique_ptr<SliderAtt> aSize, aTone, aWidth, aTrem, aOut;
    std::unique_ptr<ComboAtt> aLen, aDiv;
    std::unique_ptr<ButtonAtt> aLc;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReverseVerbAudioProcessorEditor)
};
