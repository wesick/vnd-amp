#pragma once

#include "Controls.h"
#include "AmpList.h"

/** Asked once, when the plugin is new: which instrument is this one for? */
class StartScreen : public juce::Component
{
public:
    StartScreen()
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        stage::Pictures photos;
        picture[0] = photos.get("amp10");
        picture[1] = photos.get("amp13");
    }

    std::function<void(int)> onChoose;      // 0 guitar, 1 bass

    void paint(juce::Graphics& g) override
    {
        g.fillAll(colours::ground);
        g.setColour(colours::text); g.setFont(uiFont(30));
        g.drawText("What do you play?", card(0).getY() > 90 ? getLocalBounds().withHeight(card(0).getY()) : getLocalBounds().withHeight(90), juce::Justification::centred);
        for (int i = 0; i < 2; ++i)
        {
            const auto r = card(i).toFloat();
            g.setColour(juce::Colour(i == hovered ? 0xff2a2a2c : 0xff1d1d1e)); g.fillRoundedRectangle(r, 12);
            g.setColour(i == hovered ? colours::amber : colours::line); g.drawRoundedRectangle(r, 12, 1.5f);
            g.setOpacity(i == hovered ? 1.0f : 0.85f);
            g.drawImage(picture[i], r.reduced(16).withTrimmedBottom(84), juce::RectanglePlacement::centred);
            g.setColour(colours::text); g.setFont(uiFont(28, true, 0.12f));
            g.drawText(i == 0 ? "GUITAR" : "BASS", r.withTrimmedTop(r.getHeight() - 92).withHeight(40), juce::Justification::centred);
            g.setColour(colours::dim); g.setFont(uiFont(14, false));
            g.drawText(i == 0 ? "6 amps" : "4 amps", r.withTrimmedTop(r.getHeight() - 50).withHeight(24), juce::Justification::centred);
        }
    }

    void mouseMove(const juce::MouseEvent& e) override { hover(cardAt(e.getPosition())); }
    void mouseExit(const juce::MouseEvent&) override { hover(-1); }
    void mouseUp(const juce::MouseEvent& e) override
    {
        if (const int i = cardAt(e.getPosition()); i >= 0 && onChoose != nullptr) onChoose(i);
    }

private:
    juce::Rectangle<int> card(int i) const
    {
        constexpr int w = 520, h = 380, gap = 40;
        return { getWidth() / 2 - w - gap / 2 + i * (w + gap), (getHeight() - h) / 2 + 20, w, h };
    }
    int cardAt(juce::Point<int> p) const { return card(0).contains(p) ? 0 : card(1).contains(p) ? 1 : -1; }
    void hover(int i) { if (i != hovered) { hovered = i; repaint(); } }

    juce::Image picture[2];
    int hovered = -1;
};

/** The bass cabinets, always at hand on the right of the stage. */
class CabColumn : public juce::Component
{
public:
    static constexpr int width = 126;

    CabColumn() { setMouseCursor(juce::MouseCursor::PointingHandCursor); }

    std::function<void(int)> onChoose;

    void show(int newChosen, juce::Colour newAccent)
    {
        if (newChosen == chosen && newAccent == accent) return;
        chosen = newChosen; accent = newAccent;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const auto panel = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour(juce::Colour(0xc8141416)); g.fillRoundedRectangle(panel, 22);
        g.setColour(juce::Colours::white.withAlpha(0.13f)); g.drawRoundedRectangle(panel, 22, 1);
        g.setColour(colours::text); g.setFont(uiFont(13, true, 0.04f));
        g.drawText("CABINET", 0, 0, getWidth(), 45, juce::Justification::centred);
        static const char* const names[] { "8 x 10", "4 x 10", "1 x 15", "DI" };
        for (int i = 0; i < 4; ++i)
        {
            const auto r = tile(i).toFloat();
            const bool on = i == chosen;
            g.setColour(on ? accent.withAlpha(0.18f) : juce::Colour(0xff222223)); g.fillRoundedRectangle(r, 6);
            if (on) { g.setColour(accent); g.drawRoundedRectangle(r.reduced(0.5f), 6, 1.2f); }
            g.setColour(on ? colours::text : colours::dim);
            const auto art = r.withTrimmedBottom(28).reduced(18, 10);
            const auto speaker = [&g](float x, float y, float d) { g.drawEllipse(x - d / 2, y - d / 2, d, d, 1.4f); };
            const float cx = art.getCentreX(), cy = art.getCentreY();
            if (i == 0) for (int row = 0; row < 4; ++row) for (int col = 0; col < 2; ++col) speaker(cx - 11 + 22.0f * (float) col, cy - 31.5f + 21.0f * (float) row, 18);
            if (i == 1) for (int row = 0; row < 2; ++row) for (int col = 0; col < 2; ++col) speaker(cx - 17 + 34.0f * (float) col, cy - 17 + 34.0f * (float) row, 30);
            if (i == 2) speaker(cx, cy, 64);
            if (i == 3) { g.fillRect(cx - 14, cy - 4, 28.0f, 3.0f); for (int k = 0; k < 3; ++k) g.fillRect(cx - 14 + 11.0f * (float) k, cy + 3, 6.0f, 3.0f); }
            g.setFont(uiFont(13));
            g.drawText(names[i], tile(i).removeFromBottom(28), juce::Justification::centred);
        }
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        for (int i = 0; i < 4; ++i) if (tile(i).contains(e.getPosition()) && onChoose != nullptr) onChoose(i);
    }

private:
    juce::Rectangle<int> tile(int i) const
    {
        const int h = (getHeight() - 58) / 4;
        return { 10, 54 + i * h, getWidth() - 20, h - 8 };
    }

    int chosen = -1;
    juce::Colour accent { colours::amber };
};
