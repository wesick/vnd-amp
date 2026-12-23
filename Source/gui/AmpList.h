#pragma once

#include "Controls.h"
#include "../dsp/AmpModel.h"

struct AmpEntry { int model; const char* name; const char* style; juce::uint32 colour; };

/** Every amp, in the order of the list. The first six are the V amps, the rest the VND style. */
inline const std::vector<AmpEntry>& ampEntries()
{
    static const std::vector<AmpEntry> all
    {
        { vnd::vClean,    "CLEAN",      "American glass",   0xffe6cb8c },
        { vnd::vrunch,    "VRUNCH",     "British seventies", 0xffe0713c },
        { vnd::varshal,   "VARSHAL",    "British rock",     0xffe3b552 },
        { vnd::veavy,     "VEAVY",      "American metal",   0xfff08a2c },
        { vnd::vesa,      "VESA",       "Modern wall",      0xff6aa8ea },
        { vnd::voldano,   "VOLDANO",    "Super lead",       0xffee6f3a },
        { vnd::clean,     "CLEAN",      "Glass hall",       0xff6fb7e0 },
        { vnd::brit,      "BRIT",       "Classic rock",     0xffe8b04a },
        { vnd::solo,      "SOLO",       "Singing lead",     0xffe8803c },
        { vnd::us51,      "US 51",      "Tight rhythm",     0xffe0953f },
        { vnd::rectified, "RECTIFIED",  "Wide and heavy",   0xffe0513f },
        { vnd::prog,      "PROG",       "Clear high gain",  0xffa98be8 },
        { vnd::bassGrind, "BASS GRIND", "Bass, two paths",  0xff57c08a },
    };
    return all;
}

inline juce::Colour ampColour(int model)
{
    for (const auto& a : ampEntries()) if (a.model == model) return juce::Colour(a.colour);
    return colours::amber;
}

/** The amps, on the left of the stage. Two pages: V AMPS and VND STYLE. */
class AmpList : public juce::Component
{
public:
    AmpList()
    {
        for (int i = 0; i < 2; ++i)
        {
            tabs[i].getProperties().set("tab", true);
            tabs[i].onClick = [this, i] { page = i; hovered = -1; refresh(); };
            addAndMakeVisible(tabs[i]);
        }
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        stage::Pictures photos;
        for (const auto& a : ampEntries()) thumbs.push_back(photos.get("thumb" + juce::String(a.model)));
        refresh();
    }

    std::function<void(int)> onChoose;

    void setModel(int newModel)
    {
        model = newModel;
        page = model >= vnd::firstCircuit ? 0 : 1;
        refresh();
    }

    void resized() override
    {
        const int half = getWidth() / 2;
        tabs[0].setBounds(0, 0, half, 46); tabs[1].setBounds(half, 0, getWidth() - half, 46);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(colours::bar);
        g.setColour(colours::line); g.fillRect(getWidth() - 1, 0, 1, getHeight()); g.fillRect(0, 45, getWidth(), 1);
        for (int i = 0; i < count(); ++i)
        {
            const auto& a = ampEntries()[(size_t) (first() + i)];
            const auto r = row(i).toFloat().reduced(6, 3);
            const bool on = a.model == model, over = i == hovered;
            const juce::Colour colour(a.colour);
            if (on || over)
            {
                g.setGradientFill(juce::ColourGradient(on ? colour.withAlpha(0.26f) : juce::Colours::white.withAlpha(0.05f), r.getX(), 0,
                                                       juce::Colours::white.withAlpha(on ? 0.04f : 0.02f), r.getRight(), 0, false));
                g.fillRoundedRectangle(r, 6);
            }
            if (on) { g.setColour(colour); g.fillRoundedRectangle(r.withWidth(3), 1.5f); }

            const auto photo = (page == 0 ? juce::Rectangle<float>(108, 52) : juce::Rectangle<float>(94, 45)).withCentre({ r.getRight() - (page == 0 ? 59.0f : 52.0f), r.getCentreY() });
            {
                const juce::Graphics::ScopedSaveState state(g);
                juce::Path frame; frame.addRoundedRectangle(photo, 4); g.reduceClipRegion(frame);
                g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
                g.setOpacity(on ? 1.0f : over ? 0.9f : 0.72f);
                g.drawImage(thumbs[(size_t) (first() + i)], photo, juce::RectanglePlacement::fillDestination);
            }
            const float x = r.getX() + 13, w = photo.getX() - x - 4;
            g.setColour(on || over ? colours::text : colours::text.withAlpha(0.72f)); g.setFont(uiFont(14.5f, true, 0.04f));
            g.drawFittedText(a.name, juce::Rectangle<float>(x, r.getCentreY() - 18, w, 20).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
            g.setColour(on ? colour : colours::dim); g.setFont(uiFont(11, false));
            g.drawFittedText(a.style, juce::Rectangle<float>(x, r.getCentreY() + 2, w, 15).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        }
    }

    void mouseMove(const juce::MouseEvent& e) override { hover(rowAt(e.getPosition())); }
    void mouseExit(const juce::MouseEvent&) override { hover(-1); }
    void mouseDown(const juce::MouseEvent& e) override
    {
        if (const int i = rowAt(e.getPosition()); i >= 0 && onChoose != nullptr) onChoose(ampEntries()[(size_t) (first() + i)].model);
    }

private:
    int first() const { return page == 0 ? 0 : vnd::numCircuits; }
    int count() const { return page == 0 ? (int) vnd::numCircuits : (int) vnd::firstCircuit; }
    juce::Rectangle<int> row(int i) const { const int h = (getHeight() - 58) / count(); return { 0, 52 + i * h, getWidth(), h }; }
    int rowAt(juce::Point<int> p) const { for (int i = 0; i < count(); ++i) if (row(i).contains(p)) return i; return -1; }
    void hover(int i) { if (i != hovered) { hovered = i; repaint(); } }
    void refresh() { for (int i = 0; i < 2; ++i) tabs[i].setToggleState(i == page, juce::dontSendNotification); repaint(); }

    juce::TextButton tabs[2] { juce::TextButton("V AMPS"), juce::TextButton("VND STYLE") };
    std::vector<juce::Image> thumbs;
    int model = -1, page = 0, hovered = -1;
};

/** Reserved for the bass amps. */
class BassPanel : public juce::Component
{
public:
    void paint(juce::Graphics& g) override
    {
        g.fillAll(colours::bar);
        g.setColour(colours::line); g.fillRect(0, 0, 1, getHeight()); g.fillRect(0, 45, getWidth(), 1);
        g.setColour(colours::text.withAlpha(0.8f)); g.setFont(uiFont(13, true, 0.04f));
        g.drawText("BASS", getLocalBounds().removeFromTop(46), juce::Justification::centred);

        // A bass stack in outline, waiting to be photographed
        const float cx = (float) getWidth() * 0.5f, top = (float) getHeight() * 0.5f - 118;
        const juce::Rectangle<float> head(cx - 36, top, 72, 28), cab(cx - 36, top + 32, 72, 112);
        g.setColour(colours::dim.withAlpha(0.55f));
        g.drawRoundedRectangle(head, 4, 1.3f); g.drawRoundedRectangle(cab, 4, 1.3f);
        for (int i = 0; i < 5; ++i) g.drawEllipse(cx - 27 + (float) i * 12, top + 13, 6, 6, 1.1f);
        for (int y = 0; y < 2; ++y) for (int x = 0; x < 2; ++x)
        {
            const auto c = juce::Point<float>(cx - 17 + (float) x * 34, cab.getY() + 30 + (float) y * 52);
            g.drawEllipse(juce::Rectangle<float>(29, 29).withCentre(c), 1.2f); g.drawEllipse(juce::Rectangle<float>(9, 9).withCentre(c), 1.0f);
        }
        g.setColour(colours::text.withAlpha(0.75f)); g.setFont(uiFont(12, true, 0.10f));
        g.drawText("COMING", 0, (int) cab.getBottom() + 18, getWidth(), 16, juce::Justification::centred);
        g.drawText("SOON", 0, (int) cab.getBottom() + 34, getWidth(), 16, juce::Justification::centred);
    }
};
