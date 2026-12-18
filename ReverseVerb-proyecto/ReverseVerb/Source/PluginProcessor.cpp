#include "PluginProcessor.h"
#include "PluginEditor.h"

static const char* const paramIds[] = { "size", "tone", "width", "trem", "out", "length", "div", "lowcut" };

juce::AudioProcessorValueTreeState::ParameterLayout ReverseVerbAudioProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "size", 1 }, "Size", 0.0f, 1.0f, 0.5f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "tone", 1 }, "Tone", 0.0f, 1.0f, 0.5f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "width", 1 }, "Width", 0.0f, 1.0f, 0.56f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "trem", 1 }, "Tremolo", 0.0f, 1.0f, 0.0f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "out", 1 }, "Output",
                                                        NormalisableRange<float> (-24.0f, 6.0f, 0.1f), -1.2f));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "length", 1 }, "Length",
                                                         StringArray { "1/2 bar", "1 bar", "2 bars", "4 bars" }, 1));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "div", 1 }, "Trem Sync",
                                                         StringArray { "1/4", "1/8", "1/16" }, 2));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "lowcut", 1 }, "Low Cut", false));
    return { p.begin(), p.end() };
}

ReverseVerbAudioProcessor::ReverseVerbAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (auto* id : paramIds) apvts.addParameterListener (id, this);
}

ReverseVerbAudioProcessor::~ReverseVerbAudioProcessor()
{
    for (auto* id : paramIds) apvts.removeParameterListener (id, this);
}

void ReverseVerbAudioProcessor::prepareToPlay (double sampleRate, int)
{
    const juce::SpinLock::ScopedLockType l (lock);
    const int needed = (int) (sampleRate * 60.0);   // hasta 60 s de captura
    if (captured.getNumSamples() < needed || sampleRate != currentSr.load())
    {
        captured.setSize (2, needed);
        captured.clear();
        capLen = 0;
        writePos = 0;
        capturing = false;
    }
    currentSr = sampleRate;
}

bool ReverseVerbAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainInputChannelSet() == l.getMainOutputChannelSet();
}

void ReverseVerbAudioProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto t = pos->getBpm())
                bpm = *t;

    const int n = b.getNumSamples();
    const int chs = b.getNumChannels();
    if (chs < 1) return;

    const juce::SpinLock::ScopedTryLockType l (lock);
    if (! l.isLocked()) return;

    if (capturing.load())
    {
        const int m = juce::jmin (n, captured.getNumSamples() - writePos);
        for (int c = 0; c < 2; ++c)
            if (m > 0) captured.copyFrom (c, writePos, b, juce::jmin (c, chs - 1), 0, m);
        writePos += juce::jmax (0, m);
        if (m < n)   // se llenó el buffer
        {
            capturing = false;
            capLen = writePos;
            dirty = true;
        }
    }

    int pp = previewPos.load();
    if (pp >= 0)
    {
        const int rl = result.getNumSamples();
        const int m = juce::jmin (n, rl - pp);
        for (int c = 0; c < chs; ++c)
            if (m > 0) b.addFrom (c, 0, result, juce::jmin (c, 1), pp, m);
        pp += juce::jmax (0, m);
        previewPos = (pp >= rl) ? -1 : pp;
    }
}

void ReverseVerbAudioProcessor::startCapture()
{
    const juce::SpinLock::ScopedLockType l (lock);
    writePos = 0;
    capLen = 0;
    pointNorm = 0.0f;
    capturing = true;
}

void ReverseVerbAudioProcessor::stopCapture()
{
    const juce::SpinLock::ScopedLockType l (lock);
    capturing = false;
    capLen = writePos;
    dirty = true;
}

double ReverseVerbAudioProcessor::getCapturedSeconds()
{
    const juce::SpinLock::ScopedLockType l (lock);
    return (capturing.load() ? writePos : capLen) / currentSr.load();
}

bool ReverseVerbAudioProcessor::hasData (bool fromResult)
{
    const juce::SpinLock::ScopedLockType l (lock);
    return fromResult ? result.getNumSamples() > 1 : (capturing.load() ? writePos : capLen) > 1;
}

std::vector<float> ReverseVerbAudioProcessor::getPeaks (bool fromResult, int bins)
{
    std::vector<float> pk ((size_t) juce::jmax (1, bins), 0.0f);
    const juce::SpinLock::ScopedLockType l (lock);
    auto& buf = fromResult ? result : captured;
    const int len = fromResult ? result.getNumSamples() : (capturing.load() ? writePos : capLen);
    if (len <= 1) return pk;
    const float* d = buf.getReadPointer (0);
    const int nb = (int) pk.size();
    for (int i = 0; i < nb; ++i)
    {
        const int s = (int) ((juce::int64) i * len / nb);
        const int e = (int) ((juce::int64) (i + 1) * len / nb);
        const int step = juce::jmax (1, (e - s) / 32);
        float m = 0.0f;
        for (int j = s; j < e; j += step) m = juce::jmax (m, std::abs (d[j]));
        pk[(size_t) i] = m;
    }
    return pk;
}

void ReverseVerbAudioProcessor::render()
{
    if (capturing.load()) return;

    juce::AudioBuffer<float> in;
    {
        const juce::SpinLock::ScopedLockType l (lock);
        if (capLen < 64) return;
        const int start = juce::jlimit (0, capLen - 32, (int) (pointNorm.load() * (float) capLen));
        in.setSize (2, capLen - start);
        for (int c = 0; c < 2; ++c) in.copyFrom (c, 0, captured, c, start, capLen - start);
    }

    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    const float size = P ("size"), tone = P ("tone"), width = P ("width") * 2.0f;
    const float trem = P ("trem"), outDb = P ("out");
    const int lenIdx = (int) P ("length"), divIdx = (int) P ("div");
    const bool lowCut = P ("lowcut") > 0.5f;
    const double barsTable[] = { 0.5, 1.0, 2.0, 4.0 };
    const int divTable[] = { 4, 8, 16 };

    const double sr = currentSr.load();
    const double bp = juce::jlimit (40.0, 300.0, bpm.load());
    const int n = in.getNumSamples();
    const int tail = (int) ((0.6 + size * 4.4) * sr);
    const int total = n + tail;

    // 1) invertir el audio y ponerle reverb
    juce::AudioBuffer<float> w (2, total);
    w.clear();
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < n; ++i)
            w.setSample (c, i, in.getSample (c, n - 1 - i));

    juce::Reverb rv;
    rv.setSampleRate (sr);
    juce::Reverb::Parameters rp;
    rp.roomSize = 0.4f + size * 0.6f;
    rp.damping = 1.0f - tone;
    rp.wetLevel = 1.0f;
    rp.dryLevel = 0.0f;
    rp.width = 1.0f;
    rp.freezeMode = 0.0f;
    rv.setParameters (rp);
    rv.processStereo (w.getWritePointer (0), w.getWritePointer (1), total);

    // 2) tono (filtro pasa bajos) y low cut
    const float lpFreq = (float) (400.0 * std::pow (2.0, (double) tone * 5.5));
    const float a1 = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * lpFreq / (float) sr);
    const float a2 = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 150.0f / (float) sr);
    for (int c = 0; c < 2; ++c)
    {
        float y = 0.0f, z = 0.0f;
        auto* d = w.getWritePointer (c);
        for (int i = 0; i < total; ++i)
        {
            y += a1 * (d[i] - y);
            float s = y;
            if (lowCut) { z += a2 * (s - z); s -= z; }
            d[i] = s;
        }
    }

    // 3) volver a invertir: el reverb ahora sube hasta el punto elegido
    w.reverse (0, total);

    // 4) recortar a Length, ancho, tremolo, fundidos
    const int len = juce::jmax (64, (int) (barsTable[juce::jlimit (0, 3, lenIdx)] * 240.0 / bp * sr));
    const int off = tail - len;
    const double f = bp / 60.0 * (double) divTable[juce::jlimit (0, 2, divIdx)] / 4.0;
    juce::AudioBuffer<float> o (2, len);
    float pk = 0.0f;
    for (int i = 0; i < len; ++i)
    {
        const int j = off + i;
        const float l = (j >= 0 && j < total) ? w.getSample (0, j) : 0.0f;
        const float r = (j >= 0 && j < total) ? w.getSample (1, j) : 0.0f;
        const float m = (l + r) * 0.5f, d = (l - r) * 0.5f * width;
        const float g = 1.0f - trem * (0.5f + 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * f * i / sr));
        const float fade = juce::jmin (1.0f, (float) i / (0.01f * (float) sr), (float) (len - i) / (0.005f * (float) sr));
        const float L = (m + d) * g * fade, R = (m - d) * g * fade;
        o.setSample (0, i, L);
        o.setSample (1, i, R);
        pk = juce::jmax (pk, std::abs (L), std::abs (R));
    }
    o.applyGain ((pk > 0.0f ? 0.9f / pk : 1.0f) * juce::Decibels::decibelsToGain (outDb));

    {
        const juce::SpinLock::ScopedLockType l (lock);
        result.makeCopyOf (o);
        wavStale = true;
    }
}

void ReverseVerbAudioProcessor::writeWav (const juce::AudioBuffer<float>& b, const juce::File& f)
{
    auto stream = std::make_unique<juce::FileOutputStream> (f);
    if (! stream->openedOk()) return;
    juce::WavAudioFormat fmt;
    std::unique_ptr<juce::AudioFormatWriter> w (
        fmt.createWriterFor (stream.get(), currentSr.load(), 2, 24, juce::StringPairArray(), 0));
    if (w != nullptr)
    {
        stream.release();   // el writer se queda con el stream
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
}

// Cada exportacion nueva usa un nombre distinto, asi FL Studio no reutiliza el sample anterior.
juce::File ReverseVerbAudioProcessor::exportWav()
{
    juce::AudioBuffer<float> copy;
    {
        const juce::SpinLock::ScopedLockType l (lock);
        if (result.getNumSamples() <= 1) return {};
        if (! wavStale && wavFile.existsAsFile()) return wavFile;
        copy.makeCopyOf (result);
        wavStale = false;
    }
    auto folder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Reverse Verb");
    folder.createDirectory();
    wavFile = folder.getChildFile ("ReverseVerb_" + juce::Time::getCurrentTime().formatted ("%Y%m%d_%H%M%S")
                                   + "_" + juce::String (++wavCounter) + ".wav");
    writeWav (copy, wavFile);
    return wavFile;
}

juce::AudioProcessorEditor* ReverseVerbAudioProcessor::createEditor()
{
    return new ReverseVerbAudioProcessorEditor (*this);
}

void ReverseVerbAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("point", (double) pointNorm.load(), nullptr);
    std::unique_ptr<juce::XmlElement> xml (s.createXml());
    copyXmlToBinary (*xml, dest);
}

void ReverseVerbAudioProcessor::setStateInformation (const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, size));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        auto t = juce::ValueTree::fromXml (*xml);
        pointNorm = (float) (double) t.getProperty ("point", 0.0);
        apvts.replaceState (t);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ReverseVerbAudioProcessor();
}
