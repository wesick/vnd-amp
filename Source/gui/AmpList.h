#pragma once

#include "Controls.h"
#include "../dsp/AmpModel.h"

struct AmpEntry { int model; const char* name; const char* style; juce::uint32 colour; };

/** Every guitar amp, in the order of the list. */
inline const std::vector<AmpEntry>& ampEntries()
{
    static const std::vector<AmpEntry> all
    {
        { vnd::vender,    "CLEAN\nVENDER",    "Blues and jazz",   0xff5aa9e6 },
        { vnd::noSmoking, "NO\nSMOKING",       "Desert orange",    0xffff8a1f },
        { vnd::varshal,   "VARSHAL",    "British rock",     0xffe3b552 },
        { vnd::magma,     "DARK\nMAGMA",      "Modern wall",      0xfff08a2c },
        { vnd::v65,       "V65",        "Stage metal",      0xffe0513f },
        { vnd::voldano,   "",             "Black Waters",       0xffe0a81c },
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

/** The amps, on the left of the stage. */
class AmpList : public juce::Component
{
public:
    AmpList()
    {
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
        hovered = -1;
        refresh();
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(colours::bar);
        g.setColour(colours::line); g.fillRect(getWidth() - 1, 0, 1, getHeight()); g.fillRect(0, 45, getWidth(), 1);
        g.setColour(colours::text); g.setFont(uiFont(13, true, 0.04f));
        g.drawText(bass ? "BASS AMPS" : "V AMPS", 0, 0, getWidth(), 45, juce::Justification::centred);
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

            const auto photo = juce::Rectangle<float>(108, 52).withCentre({ r.getRight() - 59.0f, r.getCentreY() });
            {
                const juce::Graphics::ScopedSaveState state(g);
                juce::Path frame; frame.addRoundedRectangle(photo, 4); g.reduceClipRegion(frame);
                g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
                g.setOpacity(on ? 1.0f : over ? 0.9f : 0.72f);
                g.drawImage(bass ? bassThumbs[(size_t) i] : thumbs[(size_t) i], photo, juce::RectanglePlacement::fillDestination);
            }
            const float x = r.getX() + 13, w = photo.getX() - x - 4;
            g.setColour(on || over ? colours::text : colours::text.withAlpha(0.72f)); g.setFont(uiFont(14.5f, true, 0.04f));
            const bool logo = a.name[0] == 0;          // Black Waters carries the logo of the band for its name
            if (logo)
            {
                g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
                g.setOpacity(on || over ? 1.0f : 0.82f);
                g.drawImage(band, juce::Rectangle<float>(x - 9, r.getCentreY() - 31.0f, w + 14, 38.0f), juce::RectanglePlacement::centred);
            }
            const bool two = logo || juce::String(a.name).containsChar('\n');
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
    int count() const { return (int) (bass ? bassEntries() : ampEntries()).size(); }
    const AmpEntry& entry(int i) const { return bass ? bassEntries()[(size_t) i] : ampEntries()[(size_t) i]; }
    juce::Rectangle<int> row(int i) const { const int h = (getHeight() - 58) / (bass ? 6 : count()); return { 0, 52 + i * h, getWidth(), h }; }
    int rowAt(juce::Point<int> p) const { for (int i = 0; i < count(); ++i) if (row(i).contains(p)) return i; return -1; }
    void hover(int i) { if (i != hovered) { hovered = i; repaint(); } }
    void refresh() { repaint(); }

    std::vector<juce::Image> thumbs, bassThumbs;
    const juce::Image band = juce::ImageCache::getFromMemory(BinaryData::vandal_png, BinaryData::vandal_pngSize);
    bool bass = false;
    int model = -1, hovered = -1;
};
