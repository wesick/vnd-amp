#pragma once

#include <JuceHeader.h>

/** The bar under the picture: a plate of smoked glass like the ones of the top row, with small drawers that open over the picture. */
namespace console
{
constexpr int top = 676, middle = 713, labels = 742;
const juce::Rectangle<int> glass { 20, 690, 1370, 66 };

const juce::Colour lamp { 0xffffbe5c }, amber { 0xffe9a94a }, quiet { 0xffa9a099 };

/** Where the fader and its lights are, at the right end of every page. */
const juce::Rectangle<int> ladder { 1101, 701, 250, 5 }, fader { 1090, 706, 270, 22 };
constexpr int outputSeam = 1072, faderEnds = 11;

inline juce::Font font(float size, float spacing = 0.0f) { return juce::Font(juce::FontOptions(size, juce::Font::bold)).withExtraKerningFactor(spacing); }

/** The name under a control. */
inline void label(juce::Graphics& g, const juce::String& text, float centreX, float centreY = (float) labels)
{
    g.setColour(quiet); g.setFont(font(11.0f, 0.10f));
    g.drawText(text.toUpperCase(), juce::Rectangle<float>(190, 16).withCentre({ centreX, centreY }), juce::Justification::centred);
}

/** The empty bar: seams between the modules and the slot of the output fader. */
inline void drawBar(juce::Graphics& g, const std::vector<int>& seams)
{
    const auto r = glass.toFloat().reduced(0.5f);
    const float round = 0.5f * r.getHeight();
    g.setColour(juce::Colours::black.withAlpha(0.07f));
    for (int i = 6; i > 0; --i) g.fillRoundedRectangle(r.expanded((float) i).translated(0, 3), round + (float) i);
    g.setColour(juce::Colour(0xd9191614)); g.fillRoundedRectangle(r, round);
    g.setColour(juce::Colours::white.withAlpha(0.15f)); g.drawRoundedRectangle(r, round, 1);
    g.setColour(juce::Colours::white.withAlpha(0.09f));
    for (int x : seams) g.fillRect(x, glass.getY() + 1, 1, glass.getHeight() - 2);
    g.setColour(juce::Colours::white.withAlpha(0.17f));
    g.fillRoundedRectangle(fader.toFloat().withSizeKeepingCentre((float) (fader.getWidth() - 2 * faderEnds), 4), 2);
}

/** A flat rounded key, amber while it is on, without its text. */
inline void drawKey(juce::Graphics& g, juce::Rectangle<float> r, bool lit, bool over, bool down, bool enabled)
{
    r = r.reduced(3, 6);
    const float round = 0.5f * r.getHeight();
    auto colour = lit ? amber : juce::Colours::white.withAlpha(down ? 0.20f : over ? 0.15f : 0.08f);
    if (lit && over) colour = colour.brighter(0.12f);
    g.setColour(enabled ? colour : colour.withMultipliedAlpha(0.4f)); g.fillRoundedRectangle(r, round);
}

inline juce::Colour keyText(bool lit, bool enabled) { return (lit ? juce::Colour(0xff2a1a04) : juce::Colours::white).withAlpha(enabled ? (lit ? 1.0f : 0.85f) : 0.35f); }

inline void drawGear(juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour)
{
    juce::Path gear;
    for (int i = 0; i < 8; ++i)
    {
        gear.addRectangle(juce::Rectangle<float>(0.44f * r, 0.5f * r).withCentre({ 0, -0.84f * r }));
        gear.applyTransform(juce::AffineTransform::rotation(juce::MathConstants<float>::pi / 4));
    }
    juce::Path ring;
    ring.addCentredArc(0, 0, 0.58f * r, 0.58f * r, 0, 0, juce::MathConstants<float>::twoPi, true);
    g.setColour(colour);
    g.fillPath(gear, juce::AffineTransform::translation(c));
    g.strokePath(ring, juce::PathStrokeType(0.44f * r), juce::AffineTransform::translation(c));
}

/** Dark glass with an amber rim. `at` in radians, clockwise from the top. */
inline void drawKnob(juce::Graphics& g, juce::Point<float> c, float r, float at, bool over, bool enabled)
{
    const auto disc = juce::Rectangle<float>(2 * r, 2 * r).withCentre(c);
    g.setColour(juce::Colours::black.withAlpha(0.12f));
    for (int i = 4; i > 0; --i) g.fillEllipse(disc.expanded(0.5f * (float) i).translated(0, 0.7f * (float) i));
    g.setGradientFill(juce::ColourGradient(juce::Colour(over ? 0xff69615b : 0xff57504b), c.x, c.y - 0.4f * r, juce::Colour(0xff262220), c.x, c.y + r, true)); g.fillEllipse(disc);
    g.setColour(enabled ? (over ? lamp : amber) : juce::Colours::white.withAlpha(0.22f)); g.drawEllipse(disc.reduced(0.9f), 1.8f);
    g.setColour(enabled ? lamp : juce::Colours::white.withAlpha(0.3f));
    g.drawLine({ c.getPointOnCircumference(0.24f * r, at), c.getPointOnCircumference(0.76f * r, at) }, 2.4f);
}

/** The cap of the output fader. */
inline void drawFader(juce::Graphics& g, juce::Point<float> c, bool over)
{
    g.setColour(juce::Colours::black.withAlpha(0.16f));
    for (int i = 3; i > 0; --i) g.fillEllipse(juce::Rectangle<float>(16 + (float) i, 16 + (float) i).withCentre(c.translated(0, (float) i)));
    if (over) { g.setColour(juce::Colours::white.withAlpha(0.22f)); g.fillEllipse(juce::Rectangle<float>(21, 21).withCentre(c)); }
    g.setColour(juce::Colours::white); g.fillEllipse(juce::Rectangle<float>(16, 16).withCentre(c));
}

/** A row of small lights, -60 to 0 dB. Taller than wide: from the bottom up. */
inline void drawLights(juce::Graphics& g, juce::Rectangle<int> area, float level, int count)
{
    const float db = juce::Decibels::gainToDecibels(level, -60.0f);
    const bool upwards = area.getHeight() > area.getWidth();
    const auto r = area.toFloat();
    const float step = (upwards ? r.getHeight() : r.getWidth()) / (float) count;
    for (int i = 0; i < count; ++i)
    {
        const float from = -60.0f + 60.0f * (float) i / (float) count, to = from + 60.0f / (float) count;
        const auto colour = to > -1.0f ? juce::Colour(0xffff3a2a) : to > -8.0f ? juce::Colour(0xffff8f2e) : juce::Colour(0xffffbe5c);
        g.setColour(db > from + 0.01f ? colour : colour.withAlpha(0.14f));
        g.fillRect(upwards ? juce::Rectangle<float>(r.getX(), r.getBottom() - step * (float) (i + 1), r.getWidth(), step - 1.6f)
                           : juce::Rectangle<float>(r.getX() + step * (float) i, r.getY(), step - 3.0f, r.getHeight()));
    }
}

//==============================================================================
/** A small panel of the same glass over the picture: opened from the bar or by a gear, closed the same way or by the cross. */
class Card : public juce::Component
{
public:
    Card()
    {
        close.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        close.onClick = [this] { setVisible(false); };
        addAndMakeVisible(close);
    }

    std::function<void(juce::Graphics&)> content;
    std::function<void(bool)> onShow;

    void resized() override { close.setBounds(getWidth() - 34, 8, 26, 26); }
    void visibilityChanged() override { if (onShow != nullptr) onShow(isVisible()); }

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour(juce::Colour(0xfc1b1715)); g.fillRoundedRectangle(r, 22);
        g.setColour(juce::Colours::white.withAlpha(0.17f)); g.drawRoundedRectangle(r, 22, 1);
        if (content != nullptr) content(g);
    }

private:
    struct Cross : juce::Button
    {
        Cross() : juce::Button("Close") {}
        void paintButton(juce::Graphics& g, bool over, bool) override
        {
            const auto r = getLocalBounds().toFloat().withSizeKeepingCentre(9, 9);
            g.setColour(juce::Colours::white.withAlpha(over ? 1.0f : 0.55f));
            g.drawLine({ r.getTopLeft(), r.getBottomRight() }, 1.8f); g.drawLine({ r.getTopRight(), r.getBottomLeft() }, 1.8f);
        }
    };
    Cross close;
};
}
