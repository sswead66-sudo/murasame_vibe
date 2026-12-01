#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout MurasameVibeProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto range = juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f);

    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "vibe", 1 },  "Vibe",  range, 0.5f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "air", 1 },   "Air",   range, 0.35f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "space", 1 }, "Space", range, 0.3f));

    return { params.begin(), params.end() };
}

MurasameVibeProcessor::MurasameVibeProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

bool MurasameVibeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (in != out)
        return false;

    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void MurasameVibeProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    juce::dsp::ProcessSpec spec { sampleRate,
                                  (juce::uint32) samplesPerBlock,
                                  (juce::uint32) juce::jmax (1, getTotalNumOutputChannels()) };

    highPass.prepare (spec);
    mudCut.prepare (spec);
    presence.prepare (spec);
    airShelf.prepare (spec);
    compressor.prepare (spec);
    reverb.prepare (spec);
    delay.prepare (spec);

    highPass.reset();
    mudCut.reset();
    presence.reset();
    airShelf.reset();
    compressor.reset();
    reverb.reset();
    delay.reset();
}

void MurasameVibeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    for (int i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, numSamples);

    const float v     = apvts.getRawParameterValue ("vibe")->load();
    const float air   = apvts.getRawParameterValue ("air")->load();
    const float space = apvts.getRawParameterValue ("space")->load();

    const double sr = currentSampleRate;

    // ---- EQ: cut the low end and the mud, add presence and air ----
    *highPass.state = *Coeff::makeHighPass (sr, 40.0f + 110.0f * v);
    *mudCut.state   = *Coeff::makePeakFilter (sr, 320.0f, 0.9f,
                                              juce::Decibels::decibelsToGain (-3.5f * v));
    *presence.state = *Coeff::makePeakFilter (sr, 3800.0f, 0.8f,
                                              juce::Decibels::decibelsToGain (2.5f * v + 1.5f * air));
    *airShelf.state = *Coeff::makeHighShelf (sr, 10000.0f, 0.7f,
                                             juce::Decibels::decibelsToGain (1.0f * v + 7.0f * air));

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);

    highPass.process (context);
    mudCut.process (context);
    presence.process (context);
    airShelf.process (context);

    // ---- Compression ----
    compressor.setThreshold (-12.0f - 12.0f * v);
    compressor.setRatio (1.5f + 3.0f * v);
    compressor.setAttack (8.0f);
    compressor.setRelease (90.0f);
    compressor.process (context);

    buffer.applyGain (juce::Decibels::decibelsToGain (4.0f * v));

    // ---- Soft saturation ----
    const float drive = 1.0f + 2.5f * v;
    const float satAmount = 0.4f * v;

    if (satAmount > 0.0001f)
    {
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto* d = buffer.getWritePointer (ch);

            for (int i = 0; i < numSamples; ++i)
            {
                const float x = d[i];
                const float s = std::tanh (x * drive) / drive;
                d[i] = x * (1.0f - satAmount) + s * satAmount;
            }
        }
    }

    // ---- Short delay ----
    const float delaySamples = (float) (0.23 * sr);
    const float delayMix = 0.25f * space;
    const float feedback = 0.35f;

    delay.setDelay (delaySamples);

    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* d = buffer.getWritePointer (ch);

        for (int i = 0; i < numSamples; ++i)
        {
            const float in  = d[i];
            const float wet = delay.popSample (ch, delaySamples, true);
            delay.pushSample (ch, in + wet * feedback);
            d[i] = in + wet * delayMix;
        }
    }

    // ---- Reverb ----
    juce::dsp::Reverb::Parameters rp;
    rp.roomSize   = 0.5f + 0.25f * v;
    rp.damping    = 0.5f;
    rp.wetLevel   = 0.3f * space;
    rp.dryLevel   = 1.0f - 0.15f * space;
    rp.width      = 1.0f;
    rp.freezeMode = 0.0f;
    reverb.setParameters (rp);
    reverb.process (context);
}

juce::AudioProcessorEditor* MurasameVibeProcessor::createEditor()
{
    return new MurasameVibeEditor (*this);
}

void MurasameVibeProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void MurasameVibeProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));

    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MurasameVibeProcessor();
}
