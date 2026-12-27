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

/** A small card over the plugin: a name to type, or a yes/no question.

    While a name is typed, the card is a window of its own, in the same place. Many hosts look at every key that goes to
    a plugin's window and play notes or run shortcuts with it, before the plugin can do anything about it. Keys that go to
    another window are left alone. */
class PresetDialog : public juce::Component
{
public:
    /** Returns an empty string when done, or a message to show while the card stays open. */
    using Action = std::function<juce::String(const juce::String&)>;

    PresetDialog() : card(*this)
    {
        name.setInputRestrictions(40);
        name.setFont(uiFont(18));
        name.setJustification(juce::Justification::centredLeft);
        name.setColour(juce::TextEditor::backgroundColourId, colours::screen);
        name.setColour(juce::TextEditor::textColourId, juce::Colours::white);
        name.onReturnKey = [this] { accept(); };
        name.onEscapeKey = [this] { setVisible(false); };
        name.onTextChange = [this] { message = {}; ok.setButtonText(okText); replacing = false; card.repaint(); };
        ok.onClick = [this] { accept(); };
        cancel.onClick = [this] { setVisible(false); };
        for (auto* c : std::initializer_list<juce::Component*> { &name, &ok, &cancel }) card.addAndMakeVisible(c);
        name.setBounds(30, 70, cardWidth - 60, 38);
        cancel.setBounds(30, cardHeight - 56, 170, 36);
        ok.setBounds(cardWidth - 200, cardHeight - 56, 170, 36);
        card.setSize(cardWidth, cardHeight);
        addAndMakeVisible(card);
    }

    ~PresetDialog() override { window.reset(); }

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
        if (askName && isShowing())
        {
            window.reset();
            window = std::make_unique<Window>(*this);
            name.grabKeyboardFocus();
            name.selectAll();
        }
        repaint(); card.repaint();
    }

    /** Keeps the window of the card on its place when the plugin moves. Called for every frame. */
    void follow()
    {
        if (window == nullptr) return;
        if (! isShowing()) { setVisible(false); return; }
        window->place(*this);
    }

    /** For the tests: whether the card has its own window now. */
    juce::Component* ownWindow() const { return window.get(); }

    void paint(juce::Graphics& g) override { g.fillAll(juce::Colours::black.withAlpha(0.6f)); }

    void resized() override { if (window == nullptr) card.setTopLeftPosition(cardArea().getPosition()); }

    void visibilityChanged() override
    {
        if (isVisible() || window == nullptr) return;
        // Not now: this may be called by a key or a button inside that window
        window->setVisible(false);
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<PresetDialog>(this)]
        {
            if (safe == nullptr || safe->isVisible() || safe->window == nullptr) return;
            safe->addAndMakeVisible(safe->card);
            safe->card.setTransform({});
            safe->window.reset();
            safe->resized();
            if (safe->getParentComponent() != nullptr && safe->getParentComponent()->isShowing())
                if (auto* peer = safe->getParentComponent()->getPeer()) peer->toFront(true);       // the keyboard goes back to where it was
        });
    }

    void accept()
    {
        const auto typed = name.getText();
        if (name.isVisible() && ! replacing && taken != nullptr && taken(typed))
        {
            replacing = true;
            message = "A preset with this name exists. Press REPLACE to overwrite it.";
            ok.setButtonText("REPLACE");
            card.repaint();
            return;
        }
        message = action != nullptr ? action(typed) : juce::String();
        if (message.isEmpty()) setVisible(false);
        card.repaint();
    }

    juce::TextEditor name;
    juce::TextButton ok, cancel { "CANCEL" };

private:
    static constexpr int cardWidth = 430, cardHeight = 210;
    juce::Rectangle<int> cardArea() const { return getLocalBounds().withSizeKeepingCentre(cardWidth, cardHeight); }

    struct Card : juce::Component
    {
        explicit Card(PresetDialog& d) : dialog(d) {}

        void paint(juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat();
            g.setColour(juce::Colour(0xff161618)); g.fillRoundedRectangle(r, 18);
            g.setColour(juce::Colours::white.withAlpha(0.14f)); g.drawRoundedRectangle(r.reduced(0.5f), 18, 1);
            g.setColour(juce::Colours::white); g.setFont(uiFont(17, true, 0.04f));
            g.drawFittedText(dialog.title, getLocalBounds().reduced(24, 0).withHeight(70), juce::Justification::centred, 2);
            g.setColour(colours::amber); g.setFont(uiFont(13));
            g.drawFittedText(dialog.message, getLocalBounds().reduced(20, 0).withTrimmedTop(112).withHeight(30), juce::Justification::centred, 2);
        }

        // Whatever the name does not use stops here and never reaches the host
        bool keyPressed(const juce::KeyPress&) override { return dialog.name.isVisible(); }
        bool keyStateChanged(bool) override { return dialog.name.isVisible(); }

        PresetDialog& dialog;
    };

    struct Window : juce::Component
    {
        explicit Window(PresetDialog& d)
        {
            setOpaque(false);
            setAlwaysOnTop(true);
            setLookAndFeel(&d.getLookAndFeel());
            addAndMakeVisible(d.card);
            d.card.setTopLeftPosition(0, 0);
            place(d);
            addToDesktop(juce::ComponentPeer::windowIsTemporary);
            place(d);
            setVisible(true);
            toFront(true);
        }

        ~Window() override { setLookAndFeel(nullptr); }

        void place(PresetDialog& d)
        {
            // The plugin may be shown larger or smaller, so the card is scaled to what it covers on the screen
            if (const auto area = d.localAreaToGlobal(d.cardArea()); area != getBounds())
            {
                setBounds(area);
                d.card.setTransform(juce::AffineTransform::scale((float) area.getWidth() / (float) cardWidth, (float) area.getHeight() / (float) cardHeight));
            }
            // Never over another program
            if (const bool front = juce::Process::isForegroundProcess(); front != isAlwaysOnTop()) setAlwaysOnTop(front);
        }
    };

    Card card;
    std::unique_ptr<Window> window;
    juce::String title, okText, message;
    bool replacing = false;
    Action action;
    std::function<bool(const juce::String&)> taken;
};
