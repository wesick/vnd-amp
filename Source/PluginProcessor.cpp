
#include "PluginProcessor.h"
#include "PluginEditor.h"

VND_AMPSAudioProcessor::VND_AMPSAudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "VND_PARAMS", createParameters())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout
VND_AMPSAudioProcessor::createParameters()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"gain", 1},
        "Gain",
        juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f),
        5.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{"master", 1},
        "Master",
        juce::NormalisableRange<float>(0.0f, 1.5f, 0.001f),
        0.8f));

    return layout;
}

void VND_AMPSAudioProcessor::prepareToPlay(double sampleRate, int)
{
    gainSmoother.reset(sampleRate, 0.02);
    masterSmoother.reset(sampleRate, 0.02);

    gainSmoother.setCurrentAndTargetValue(
        parameters.getRawParameterValue("gain")->load());

    masterSmoother.setCurrentAndTargetValue(
        parameters.getRawParameterValue("master")->load());
}

void VND_AMPSAudioProcessor::releaseResources()
{
}
bool VND_AMPSAudioProcessor::isBusesLayoutSupported(
    const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();

    return output == juce::AudioChannelSet::mono()
        || output == juce::AudioChannelSet::stereo();
}

void VND_AMPSAudioProcessor::processBlock(
    juce::AudioBuffer<float>& buffer,
    juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const float gainTarget =
        parameters.getRawParameterValue("gain")->load();

    const float masterTarget =
        parameters.getRawParameterValue("master")->load();

    gainSmoother.setTargetValue(gainTarget);
    masterSmoother.setTargetValue(masterTarget);

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const float gain = gainSmoother.getNextValue();
        const float master = masterSmoother.getNextValue();

        // Preamp drive
        const float drive = 1.0f + gain * 4.0f;

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            const float input = buffer.getSample(channel, sample);

            // Normalized soft saturation
            const float saturated =
                std::tanh(input * drive) / std::tanh(drive);

            buffer.setSample(channel, sample, saturated * master);
        }
    }
}

juce::AudioProcessorEditor* VND_AMPSAudioProcessor::createEditor()
{
    return new VND_AMPSAudioProcessorEditor(*this);
}

bool VND_AMPSAudioProcessor::hasEditor() const { return true; }

const juce::String VND_AMPSAudioProcessor::getName() const
{
    return "VND AMPS";
}

bool VND_AMPSAudioProcessor::acceptsMidi() const { return false; }
bool VND_AMPSAudioProcessor::producesMidi() const { return false; }
bool VND_AMPSAudioProcessor::isMidiEffect() const { return false; }

double VND_AMPSAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int VND_AMPSAudioProcessor::getNumPrograms() { return 1; }
int VND_AMPSAudioProcessor::getCurrentProgram() { return 0; }
void VND_AMPSAudioProcessor::setCurrentProgram(int) {}

const juce::String VND_AMPSAudioProcessor::getProgramName(int)
{
    return {};
}

void VND_AMPSAudioProcessor::changeProgramName(int, const juce::String&)
{
}

void VND_AMPSAudioProcessor::getStateInformation(
    juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void VND_AMPSAudioProcessor::setStateInformation(
    const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(
        getXmlFromBinary(data, sizeInBytes));

    if (xml != nullptr && xml->hasTagName(parameters.state.getType()))
        parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VND_AMPSAudioProcessor();
}

