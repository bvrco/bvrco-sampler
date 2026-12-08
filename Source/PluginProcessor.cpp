#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorEditor* AudioLinkProcessor::createEditor()
{
    return new AudioLinkEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AudioLinkProcessor();
}
