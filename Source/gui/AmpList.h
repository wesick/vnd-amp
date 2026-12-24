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
    };
    return all;
}

/** The bass amps, from clean to very dirty. Their pictures are numbers 13 to 16. */
constexpr int firstBassPicture = 13;

inline const std::vector<AmpEntry>& bassEntries()
{
    static const std::vector<AmpEntry> all
    {
        { 13, "CRYSTAL\nCLARITY", "Pure clean",  0xfff08a2c },
        { 14, "PICKER",           "Pick attack", 0xffe3b552 },
        { 15, "GROWL",            "Mid growl",   0xffe0513f },
        { 16, "GRIT N\nSMASH",    "Full dirt",   0xff5fc98a },
    };
    return all;
}

inline juce::Colour ampColour(int model)
{
    for (const auto& a : bassEntries()) if (a.model == model) return juce::Colour(a.colour);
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
        for (const auto& a : bassEntries()) bassThumbs.push_back(photos.get("thumb" + juce::String(a.model)));
        refresh();
    }

    std::function<void(int)> onChoose;

    void setModel(int newModel)
    {
        model = newModel;
        bass = model >= firstBassPicture;
        if (! bass) page = model >= vnd::firstCircuit ? 0 : 1;
        for (auto& t : tabs) t.setVisible(! bass);
        hovered = -1;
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
        if (bass)
        {
            g.setColour(colours::text); g.setFont(uiFont(13, true, 0.04f));
            g.drawText("BASS AMPS", 0, 0, getWidth(), 45, juce::Justification::centred);
        }
        for (int i = 0; i < count(); ++i)
        {
            const auto& a = entry(i);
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

            const bool big = bass || page == 0;
            const auto photo = (big ? juce::Rectangle<float>(108, 52) : juce::Rectangle<float>(94, 45)).withCentre({ r.getRight() - (big ? 59.0f : 52.0f), r.getCentreY() });
            {
                const juce::Graphics::ScopedSaveState state(g);
                juce::Path frame; frame.addRoundedRectangle(photo, 4); g.reduceClipRegion(frame);
                g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
                g.setOpacity(on ? 1.0f : over ? 0.9f : 0.72f);
                g.drawImage(bass ? bassThumbs[(size_t) i] : thumbs[(size_t) (first() + i)], photo, juce::RectanglePlacement::fillDestination);
            }
            const float x = r.getX() + 13, w = photo.getX() - x - 4;
            g.setColour(on || over ? colours::text : colours::text.withAlpha(0.72f)); g.setFont(uiFont(14.5f, true, 0.04f));
            const bool two = juce::String(a.name).containsChar('\n');
            g.drawFittedText(a.name, juce::Rectangle<float>(x, r.getCentreY() - (two ? 30.0f : 18.0f), w, two ? 34.0f : 20.0f).toNearestInt(), juce::Justification::centredLeft, two ? 2 : 1, 0.75f);
            g.setColour(on ? colour : colours::dim); g.setFont(uiFont(11, false));
            g.drawFittedText(a.style, juce::Rectangle<float>(x, r.getCentreY() + (two ? 8.0f : 2.0f), w, 15).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        }
    }

    void mouseMove(const juce::MouseEvent& e) override { hover(rowAt(e.getPosition())); }
    void mouseExit(const juce::MouseEvent&) override { hover(-1); }
    void mouseDown(const juce::MouseEvent& e) override
    {
        if (const int i = rowAt(e.getPosition()); i >= 0 && onChoose != nullptr) onChoose(entry(i).model);
    }

private:
    int first() const { return page == 0 ? 0 : vnd::numCircuits; }
    int count() const { return bass ? (int) bassEntries().size() : page == 0 ? (int) vnd::numCircuits : (int) vnd::firstCircuit; }
    const AmpEntry& entry(int i) const { return bass ? bassEntries()[(size_t) i] : ampEntries()[(size_t) (first() + i)]; }
    juce::Rectangle<int> row(int i) const { const int h = (getHeight() - 58) / (bass ? 6 : count()); return { 0, 52 + i * h, getWidth(), h }; }
    int rowAt(juce::Point<int> p) const { for (int i = 0; i < count(); ++i) if (row(i).contains(p)) return i; return -1; }
    void hover(int i) { if (i != hovered) { hovered = i; repaint(); } }
    void refresh() { for (int i = 0; i < 2; ++i) tabs[i].setToggleState(i == page, juce::dontSendNotification); repaint(); }

    juce::TextButton tabs[2] { juce::TextButton("V AMPS"), juce::TextButton("VND STYLE") };
    std::vector<juce::Image> thumbs, bassThumbs;
    bool bass = false;
    int model = -1, page = 0, hovered = -1;
};
