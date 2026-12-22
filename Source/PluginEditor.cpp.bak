#include "PluginEditor.h"

VND_AMPSAudioProcessorEditor::VND_AMPSAudioProcessorEditor(
    VND_AMPSAudioProcessor& processor)
    : AudioProcessorEditor(&processor), audioProcessor(processor)
{
    setSize(620, 420);

    masterSlider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    masterSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 24);
    masterSlider.setColour(juce::Slider::rotarySliderFillColourId,
                           juce::Colour(0xffd98a3b));
    masterSlider.setColour(juce::Slider::thumbColourId,
                           juce::Colour(0xfff0c477));

    addAndMakeVisible(masterSlider);

    masterLabel.setText("MASTER", juce::dontSendNotification);
    masterLabel.setJustificationType(juce::Justification::centred);
    masterLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(masterLabel);

    masterAttachment = std::make_unique<SliderAttachment>(
        audioProcessor.parameters, "master", masterSlider);
}

void VND_AMPSAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff17191b));

    g.setColour(juce::Colour(0xffd98a3b));
    g.fillRect(0, 0, getWidth(), 3);

    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(30.0f, juce::Font::bold));
    g.drawText("VND AMPS", 0, 35, getWidth(), 45,
               juce::Justification::centred);

    g.setColour(juce::Colour(0xffdfc16a));
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    g.drawText("GUITAR AMPLIFIER  |  DEVELOPMENT BUILD",
               0, 82, getWidth(), 24,
               juce::Justification::centred);
}

void VND_AMPSAudioProcessorEditor::resized()
{
    masterSlider.setBounds(220, 145, 180, 180);
    masterLabel.setBounds(220, 315, 180, 25);
}
