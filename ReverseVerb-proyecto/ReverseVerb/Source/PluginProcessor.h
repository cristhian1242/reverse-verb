#pragma once
#include <JuceHeader.h>

class ReverseVerbAudioProcessor : public juce::AudioProcessor,
                                  private juce::AudioProcessorValueTreeState::Listener
{
public:
    ReverseVerbAudioProcessor();
    ~ReverseVerbAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Reverse Verb"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- Funciones del efecto (las usa la interfaz) ---
    void startCapture();
    void stopCapture();
    bool isCapturing() const { return capturing.load(); }
    double getCapturedSeconds();
    void render();                       // crea el efecto reversa
    void startPreview() { previewPos = 0; }
    void stopPreview()  { previewPos = -1; }
    std::vector<float> getPeaks (bool fromResult, int bins);
    bool hasData (bool fromResult);
    juce::File exportWav();   // guarda un WAV nuevo (nombre unico) y devuelve su ruta

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> pointNorm { 0.0f };   // punto elegido (0..1)
    std::atomic<bool> dirty { false };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String&, float) override { dirty = true; }
    void writeWav (const juce::AudioBuffer<float>& b, const juce::File& f);

    juce::SpinLock lock;
    juce::AudioBuffer<float> captured { 2, 1 }, result { 2, 1 };
    int capLen = 0, writePos = 0;
    std::atomic<bool> capturing { false };
    std::atomic<int> previewPos { -1 };
    std::atomic<double> currentSr { 44100.0 };
    std::atomic<double> bpm { 120.0 };
    juce::File wavFile;
    bool wavStale = true;
    int wavCounter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReverseVerbAudioProcessor)
};
