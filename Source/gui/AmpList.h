#pragma once

#include "Controls.h"
#include "../dsp/AmpModel.h"

struct AmpEntry { int model; const char* name; const char* style; juce::uint32 colour; };

/** Every guitar amp, in the order of the list. */
inline const std::vector<AmpEntry>& ampEntries()
{
    static const std::vector<AmpEntry> all
    {
        { vnd::vender,    "CLEAN",            "Blues and jazz",   0xff5aa9e6 },
        { vnd::noSmoking, "NO\nSMOKING",       "Desert fuzz",      0xfff2c230 },
        { vnd::varshal,   "POOR\nKID",         "British rock",     0xffe3b552 },
        { vnd::magma,     "DARK\nMAGMA",      "Modern wall",      0xfff08a2c },
        { vnd::v65,       "V65",        "Stage metal",      0xffe0513f },
        { vnd::voldano,   "",             "Black Waters",       0xffe0a81c },
    };
    return all;
}

/** The bass amps. Their pictures are numbers 13 to 16. The player's names; the first one shows the band's logo. */
constexpr int firstBassPicture = 13;

inline const std::vector<AmpEntry>& bassEntries()
{
    static const std::vector<AmpEntry> all
    {
        { 14, "CLEAN\nAF",         "All-valve classic", 0xff4aa8ff },
        { 15, "GRIT\nMUD",         "Open valve grit",   0xff9db35c },
        { 16, "BLACKDEATH\nMIST",  "Black and death",   0xffe0303a },
        { 13, "",                  "HEY!!",             0xffb46cff },
    };
    return all;
}

inline juce::Colour ampColour(int model)
{
    for (const auto& a : bassEntries()) if (a.model == model) return juce::Colour(a.colour);
    for (const auto& a : ampEntries()) if (a.model == model) return juce::Colour(a.colour);
    return colours::amber;
}

/** A small line drawing of an amp head, 52 x 34, with one mark that tells it apart. */
inline juce::Path ampDrawing(int model)
{
    juce::Path p;
    const auto line = [&p](float x1, float y1, float x2, float y2) { p.startNewSubPath(x1, y1); p.lineTo(x2, y2); };
    p.startNewSubPath(-9, -14); p.lineTo(-9, -18); p.lineTo(9, -18); p.lineTo(9, -14);
    p.addRoundedRectangle(-26.0f, -14.0f, 52.0f, 30.0f, 4.0f);
    switch (model)
    {
        case vnd::vender:    line(-17, -3, 17, -3); line(-17, 5, 17, 5); break;
        case vnd::noSmoking: p.startNewSubPath(-18, 6); p.quadraticTo(-9, -3, 0, 6); p.quadraticTo(9, 15, 18, 6); p.addEllipse(4.5f, -8.5f, 7.0f, 7.0f); break;
        case vnd::varshal:   line(-26, 5, 26, 5); break;
        case vnd::magma:     for (float x : { -12.0f, 0.0f, 12.0f }) { p.startNewSubPath(x - 3, 8); p.lineTo(x - 3, -4); p.quadraticTo(x, -9, x + 3, -4); p.lineTo(x + 3, 8); } break;
        case vnd::v65:       for (float x : { -15.0f, -5.0f, 5.0f, 15.0f }) line(x, -6, x, 8); break;
        case vnd::voldano:   for (float x : { -13.0f, 0.0f, 13.0f }) p.addPolygon({ x, 1.0f }, 6, 6.5f, 0.0f); break;
        case 14:             line(-26, 3, 26, 3); for (float x : { -15.0f, -5.0f, 5.0f, 15.0f }) p.addEllipse(x - 2, 7, 4, 4); break;
        case 15:             for (float y : { -6.0f, 2.0f }) for (float x : { -14.0f, 0.0f, 14.0f }) p.addEllipse(x - 3, y - 1, 6, 6); break;
        case 16:             line(-18, -8, 18, 10); line(18, -8, -18, 10); break;
        default:             p.startNewSubPath(-19, -6); p.lineTo(-6, -2); p.lineTo(0, 7); p.lineTo(6, -2); p.lineTo(19, -6); break;
    }
    return p;
}

/** The amps, in the picture above the toolbar. */
class AmpList : public juce::Component
{
public:
    static constexpr int step = 80, arrow = 44;

    AmpList() { setMouseCursor(juce::MouseCursor::PointingHandCursor); }

    std::function<void(int)> onChoose;

    void setModel(int newModel) { model = newModel; bass = model >= firstBassPicture; hovered = -1; repaint(); }

    bool hitTest(int x, int y) override { return std::abs((float) x - 0.5f * (float) getWidth()) < 0.5f * (float) (count() * step) + arrow && y < 50; }

    void paint(juce::Graphics& g) override
    {
        for (int i = 0; i < count(); ++i)
        {
            const auto& a = entry(i);
            const bool on = a.model == model, over = i == hovered;
            const auto at = juce::Point<float>((float) centre(i), 24.0f);
            const auto drawing = ampDrawing(a.model);
            const auto move = juce::AffineTransform::translation(at.x, at.y);
            const juce::PathStrokeType stroke(on ? 1.8f : 1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
            g.setColour(juce::Colours::black.withAlpha(0.45f)); g.strokePath(drawing, juce::PathStrokeType(4.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), move);
            g.setColour(on ? juce::Colour(a.colour) : juce::Colours::white.withAlpha(over ? 0.95f : 0.66f));
            g.strokePath(drawing, stroke, move);
        }
        g.setColour(juce::Colours::white.withAlpha(0.7f)); g.setFont(uiFont(30, false));
        g.drawText(juce::String::fromUTF8("\xe2\x80\xb9"), left().toFloat(), juce::Justification::centred);
        g.drawText(juce::String::fromUTF8("\xe2\x80\xba"), right().toFloat(), juce::Justification::centred);

        const int shown = hovered >= 0 ? hovered : chosen();
        if (shown < 0) return;
        const auto& a = entry(shown);
        const auto name = a.name[0] == 0 ? juce::String(a.style) : juce::String(a.name).replaceCharacter('\n', ' ');
        const auto where = juce::Rectangle<int>(0, 50, getWidth(), 18);
        g.setFont(uiFont(11.5f, true, 0.20f));
        if (a.name[0] == 0)                        // the logo of the band stands in front of these two
        {
            const int w = juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(), name.toUpperCase());
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.setOpacity(1.0f);
            g.drawImage(band, juce::Rectangle<float>(0.5f * (float) (getWidth() - w) - 66.0f, 46.0f, 60.0f, 26.0f), juce::RectanglePlacement::centred);
        }
        g.setColour(juce::Colours::black.withAlpha(0.7f)); g.drawText(name.toUpperCase(), where.translated(0, 1), juce::Justification::centred);
        g.setColour(juce::Colour(a.colour)); g.drawText(name.toUpperCase(), where, juce::Justification::centred);
    }

    void mouseMove(const juce::MouseEvent& e) override { hover(at(e.getPosition())); }
    void mouseExit(const juce::MouseEvent&) override { hover(-1); }
    void mouseDown(const juce::MouseEvent& e) override
    {
        if (onChoose == nullptr) return;
        if (const int i = at(e.getPosition()); i >= 0) onChoose(entry(i).model);
        else if (left().contains(e.getPosition())) onChoose(entry((chosen() + count() - 1) % count()).model);
        else if (right().contains(e.getPosition())) onChoose(entry((chosen() + 1) % count()).model);
    }

private:
    int count() const { return (int) (bass ? bassEntries() : ampEntries()).size(); }
    const AmpEntry& entry(int i) const { return bass ? bassEntries()[(size_t) i] : ampEntries()[(size_t) i]; }
    int chosen() const { for (int i = 0; i < count(); ++i) if (entry(i).model == model) return i; return 0; }
    int centre(int i) const { return getWidth() / 2 - count() * step / 2 + step / 2 + i * step; }
    int at(juce::Point<int> p) const { for (int i = 0; i < count(); ++i) if (std::abs(p.x - centre(i)) < step / 2 && p.y < 50) return i; return -1; }
    juce::Rectangle<int> left() const { return { centre(0) - step / 2 - arrow, 4, arrow, 40 }; }
    juce::Rectangle<int> right() const { return { centre(count() - 1) + step / 2, 4, arrow, 40 }; }
    void hover(int i) { if (i != hovered) { hovered = i; repaint(); } }

    const juce::Image band = juce::ImageCache::getFromMemory(BinaryData::vandal_png, BinaryData::vandal_pngSize);
    bool bass = false;
    int model = -1, hovered = -1;
};
