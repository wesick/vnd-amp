
#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class VND_AMPSAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit VND_AMPSAudioProcessorEditor(VND_AMPSAudioProcessor&);
    ~VND_AMPSAudioProcessorEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    VND_AMPSAudioProcessor& audioProcessor;

    juce::Slider gainSlider;
    juce::Slider masterSlider;

    juce::Label gainLabel;
    juce::Label masterLabel;

    using SliderAttachment =
        juce::AudioProcessorValueTreeState::SliderAttachment;

    std::unique_ptr<SliderAttachment> gainAttachment;
    std::unique_ptr<SliderAttachment> masterAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(
        VND_AMPSAudioProcessorEditor)
};
