
#include "PluginEditor.h"

VND_AMPSAudioProcessorEditor::VND_AMPSAudioProcessorEditor(
    VND_AMPSAudioProcessor& processor)
    : AudioProcessorEditor(&processor), audioProcessor(processor)
{
    setSize(620, 420);

    auto setupKnob = [](juce::Slider& slider)
    {
        slider.setSliderStyle(
            juce::Slider::RotaryHorizontalVerticalDrag);

        slider.setTextBoxStyle(
            juce::Slider::TextBoxBelow, false, 80, 24);

        slider.setColour(
            juce::Slider::rotarySliderFillColourId,
            juce::Colour(0xffd98a3b));

        slider.setColour(
            juce::Slider::thumbColourId,
            juce::Colour(0xfff0c477));
    };

    setupKnob(gainSlider);
    setupKnob(masterSlider);

    addAndMakeVisible(gainSlider);
    addAndMakeVisible(masterSlider);

    gainLabel.setText("GAIN", juce::dontSendNotification);
    gainLabel.setJustificationType(juce::Justification::centred);
    gainLabel.setColour(
        juce::Label::textColourId, juce::Colours::white);

    masterLabel.setText("MASTER", juce::dontSendNotification);
    masterLabel.setJustificationType(juce::Justification::centred);
    masterLabel.setColour(
        juce::Label::textColourId, juce::Colours::white);

    addAndMakeVisible(gainLabel);
    addAndMakeVisible(masterLabel);

    gainAttachment =
        std::make_unique<SliderAttachment>(
            audioProcessor.parameters, "gain", gainSlider);

    masterAttachment =
        std::make_unique<SliderAttachment>(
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
    g.drawText("HIGH GAIN PREAMP  |  DEVELOPMENT BUILD",
               0, 82, getWidth(), 24,
               juce::Justification::centred);
}

void VND_AMPSAudioProcessorEditor::resized()
{
    gainSlider.setBounds(125, 145, 180, 180);
    gainLabel.setBounds(125, 315, 180, 25);

    masterSlider.setBounds(315, 145, 180, 180);
    masterLabel.setBounds(315, 315, 180, 25);
}
