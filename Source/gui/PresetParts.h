#pragma once

#include "Controls.h"

/** The preset list. It is filled again each time it opens: another open amp may have saved something. */
struct PresetBox : juce::ComboBox
{
    std::function<void()> onOpen;
    void showPopup() override
    {
        if (onOpen != nullptr) onOpen();
        juce::ComboBox::showPopup();
    }
};

/** A small card over the plugin: a name to type, or a yes/no question. */
class PresetDialog : public juce::Component
{
public:
    /** Returns an empty string when done, or a message to show while the card stays open. */
    using Action = std::function<juce::String(const juce::String&)>;

    PresetDialog()
    {
        name.setInputRestrictions(40);
        name.setFont(uiFont(18));
        name.setJustification(juce::Justification::centredLeft);
        name.setColour(juce::TextEditor::backgroundColourId, colours::screen);
        name.setColour(juce::TextEditor::textColourId, juce::Colours::white);
        name.onReturnKey = [this] { accept(); };
        name.onEscapeKey = [this] { setVisible(false); };
        name.onTextChange = [this] { message = {}; ok.setButtonText(okText); replacing = false; repaint(); };
        ok.onClick = [this] { accept(); };
        cancel.onClick = [this] { setVisible(false); };
        for (auto* c : std::initializer_list<juce::Component*> { &name, &ok, &cancel }) addAndMakeVisible(c);
    }

    /** With askName, the box starts with `start` in it. `exists` asks before something is replaced. */
    void open(const juce::String& heading, const juce::String& button, bool askName, const juce::String& start,
              Action what, std::function<bool(const juce::String&)> exists = {})
    {
        title = heading; okText = button; action = std::move(what); taken = std::move(exists);
        message = {}; replacing = false;
        ok.setButtonText(okText);
        name.setVisible(askName);
        name.setText(start, false);
        setVisible(true);
        toFront(false);
        repaint();
        if (askName && isShowing()) { name.grabKeyboardFocus(); name.selectAll(); }
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colours::black.withAlpha(0.6f));
        const auto card = cardArea().toFloat();
        g.setColour(juce::Colour(0xf2161618)); g.fillRoundedRectangle(card, 18);
        g.setColour(juce::Colours::white.withAlpha(0.14f)); g.drawRoundedRectangle(card, 18, 1);
        g.setColour(juce::Colours::white); g.setFont(uiFont(17, true, 0.04f));
        g.drawFittedText(title, cardArea().reduced(24, 0).withHeight(70), juce::Justification::centred, 2);
        g.setColour(colours::amber); g.setFont(uiFont(13));
        g.drawFittedText(message, cardArea().reduced(20, 0).withTrimmedTop(112).withHeight(30), juce::Justification::centred, 2);
    }

    void resized() override
    {
        const auto card = cardArea();
        name.setBounds(card.getX() + 30, card.getY() + 70, card.getWidth() - 60, 38);
        cancel.setBounds(card.getX() + 30, card.getBottom() - 56, 170, 36);
        ok.setBounds(card.getRight() - 200, card.getBottom() - 56, 170, 36);
    }

    void accept()
    {
        const auto typed = name.getText();
        if (name.isVisible() && ! replacing && taken != nullptr && taken(typed))
        {
            replacing = true;
            message = "A preset with this name exists. Press REPLACE to overwrite it.";
            ok.setButtonText("REPLACE");
            repaint();
            return;
        }
        message = action != nullptr ? action(typed) : juce::String();
        if (message.isEmpty()) setVisible(false);
        repaint();
    }

    juce::TextEditor name;
    juce::TextButton ok, cancel { "CANCEL" };

private:
    juce::Rectangle<int> cardArea() const { return getLocalBounds().withSizeKeepingCentre(430, 210); }

    juce::String title, okText, message;
    bool replacing = false;
    Action action;
    std::function<bool(const juce::String&)> taken;
};
