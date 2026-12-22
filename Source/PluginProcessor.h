
#pragma once

#include <JuceHeader.h>

class VND_AMPSAudioProcessor : public juce::AudioProcessor
{
public:
    VND_AMPSAudioProcessor();
    ~VND_AMPSAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int) override;
    const juce::String getProgramName(int) override;
    void changeProgramName(int, const juce::String&) override;

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState parameters;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameters();

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gainSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> masterSmoother;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VND_AMPSAudioProcessor)
};
