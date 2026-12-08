#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"

/** Pass-through audio processor: the plugin only hosts the downloader/analyser/drag UI. */
class AudioLinkProcessor : public juce::AudioProcessor
{
public:
    AudioLinkProcessor()
        : AudioProcessor(BusesProperties()
                             .withInput("Input", juce::AudioChannelSet::stereo(), true)
                             .withOutput("Output", juce::AudioChannelSet::stereo(), true))
    {
    }

    ~AudioLinkProcessor() override { engine.cancel(); }

    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override {} // untouched audio

    bool isBusesLayoutSupported(const BusesLayout& l) const override
    {
        return l.getMainInputChannelSet() == l.getMainOutputChannelSet()
               && (l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
                   || l.getMainOutputChannelSet() == juce::AudioChannelSet::mono());
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Audio Link Sampler"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& dest) override
    {
        if (auto x = engine.toXml()) copyXmlToBinary(*x, dest);
    }

    void setStateInformation(const void* data, int size) override
    {
        if (auto x = getXmlFromBinary(data, size))
            if (x->hasTagName("ALS")) engine.restore(*x);
    }

    Engine engine;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioLinkProcessor)
};
