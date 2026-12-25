#pragma once

#include "Stage.h"

using APVTS = juce::AudioProcessorValueTreeState;

namespace colours
{
const juce::Colour ground { 0xff131314 }, bar { 0xff1a1a1b }, line { 0xff303032 }, screen { 0xff0a0a0b },
                   text { 0xffe4e1db }, dim { 0xff918e88 }, green { 0xff5fc98a }, red { 0xffe5484d }, amber { 0xffe0b04a };
}

inline juce::Font uiFont(float size, bool bold = true, float spacing = 0.0f)
{
    return juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain)).withExtraKerningFactor(spacing);
}

/** A light with a soft halo, used for every lamp in the plugin. */
inline void drawLamp(juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour)
{
    g.setGradientFill(juce::ColourGradient(colour.withAlpha(0.55f), c.x, c.y, colour.withAlpha(0.0f), c.x + 3.2f * r, c.y, true));
    g.fillEllipse(juce::Rectangle<float>(6.4f * r, 6.4f * r).withCentre(c));
    g.setGradientFill(juce::ColourGradient(colour.interpolatedWith(juce::Colours::white, 0.75f), c.x, c.y - 0.2f * r, colour, c.x + r, c.y, true));
    g.fillEllipse(juce::Rectangle<float>(2 * r, 2 * r).withCentre(c));
}

/** A photographed knob; only the white mark is drawn, so it can turn. */
class PhotoKnob : public juce::Slider
{
public:
    /** x, y, z: foot of the knob in the scene. */
    PhotoKnob(APVTS& state, const juce::String& id, double sx, double sy, double sz, double radius)
        : x(sx), y(sy), z(sz), r(radius), parameterID(id), attachment(state, id, *this)
    {
        setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
        setMouseDragSensitivity(380);     // long, fine travel; Cmd/Ctrl + drag is finer still
        setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        if (auto* p = state.getParameter(id))
        {
            setDoubleClickReturnValue(true, p->convertFrom0to1(p->getDefaultValue()));
            setTitle(p->getName(40));
        }
        const auto c = stage::project(x, y, z + faceHeight() * 0.5);
        const auto side = (float) (2 * (r + 0.13) * 92.0);
        area = juce::Rectangle<float>(side, side).withCentre(c);
        setBounds(area.toNearestInt());
        toLocal = juce::AffineTransform::translation(-(float) getX(), -(float) getY());
    }

    /** Shows the same photographed knob somewhere else, for the toolbar. */
    void useAsSticker(const juce::Image& picture, juce::Rectangle<int> bounds)
    {
        sticker = picture;
        setBounds(bounds);
        toLocal = juce::AffineTransform::translation(-area.getX(), -area.getY())
                      .scaled((float) bounds.getWidth() / area.getWidth(), (float) bounds.getHeight() / area.getHeight());
    }

    juce::Rectangle<float> photoArea() const { return area; }

    /** Puts the knob on a photograph instead of the rendered scene: middle and radius of its black face on the stage.
        A radius of 0 brings it back to its place in the scene. */
    void placeOnPhoto(juce::Point<float> middle, float faceRadius)
    {
        if (middle == photoMiddle && juce::approximatelyEqual(faceRadius, photoRadius)) return;
        photoMiddle = middle; photoRadius = faceRadius;
        const auto a = photoRadius > 0 ? area.withCentre(middle) : area;
        setBounds(a.toNearestInt());
        toLocal = juce::AffineTransform::translation(-(float) getX(), -(float) getY());
        repaint();
    }

    /** A knob whose whole face turns, see stage::Turning. No picture: only the white mark turns. */
    void setFace(const juce::Image& picture, stage::Turning how) { face = picture; turning = how; repaint(); }

    bool hitTest(int px, int py) override
    {
        return juce::Point<int>(px, py).toFloat().getDistanceFrom(getLocalBounds().toFloat().getCentre()) < 0.46f * (float) getWidth();
    }

    void paint(juce::Graphics& g) override
    {
        if (sticker.isValid()) { g.setOpacity(1.0f); g.drawImage(sticker, getLocalBounds().toFloat()); }

        if (face.isValid() && photoRadius > 0)
        {
            const double turned = juce::jmap(valueToProportionOfLength(getValue()), turning.zero, turning.ten) - turning.painted;
            const auto middle = photoMiddle.transformedBy(toLocal);
            const float size = 2 * photoRadius * (float) face.getWidth() / (float) (face.getWidth() - 4);
            const juce::Graphics::ScopedSaveState state(g);
            juce::Path edge; edge.addEllipse(juce::Rectangle<float>(2 * photoRadius, 2 * photoRadius).withCentre(middle));
            g.reduceClipRegion(edge);
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.drawImageTransformed(face, juce::AffineTransform::translation(-0.5f * (float) face.getWidth(), -0.5f * (float) face.getHeight())
                                             .scaled(size / (float) face.getWidth())
                                             .rotated((float) -juce::degreesToRadians(turned)).translated(middle));
            return;
        }

        const double angle = juce::degreesToRadians(juce::jmap(valueToProportionOfLength(getValue()), turning.zero, turning.ten)), top = z + faceHeight();
        const auto at = [&](double distance) { return stage::project(x + distance * std::cos(angle), y + distance * std::sin(angle), top).transformedBy(toLocal); };
        const auto onPhoto = [&](float distance) { return (photoMiddle + juce::Point<float>((float) std::cos(angle), -(float) std::sin(angle)) * distance).transformedBy(toLocal); };
        const bool flat = photoRadius > 0;
        const auto from = flat ? onPhoto(photoRadius * turning.from) : at(r * 0.36), to = flat ? onPhoto(photoRadius * turning.to) : at(r * 0.76);
        const float thick = flat ? turning.thick * photoRadius : 0.105f * (float) r / 0.31f * 0.36f * 92.0f * std::sqrt(std::abs(toLocal.getDeterminant()));
        juce::Path mark; mark.addLineSegment({ from, to }, thick);
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillPath(mark, juce::AffineTransform::translation(0.5f, 1.0f));
        g.setColour(juce::Colour(flat ? turning.colour : 0xfff1eee6).withMultipliedBrightness(isMouseOverOrDragging() ? 1.0f : 0.90f).withAlpha(isEnabled() ? 1.0f : 0.25f));
        g.fillPath(mark);
    }

    void mouseEnter(const juce::MouseEvent& e) override { juce::Slider::mouseEnter(e); repaint(); tell(); }
    void mouseExit(const juce::MouseEvent& e) override { juce::Slider::mouseExit(e); repaint(); tell(); }
    void mouseUp(const juce::MouseEvent& e) override { juce::Slider::mouseUp(e); repaint(); tell(); }
    void valueChanged() override { tell(); }

    std::function<void(PhotoKnob&)> onAttention;
    const juce::String& getParameterID() const { return parameterID; }

private:
    double faceHeight() const { return 0.404 * r / 0.31; }
    void tell() { if (onAttention != nullptr) onAttention(*this); }

    const double x, y, z, r;
    const juce::String parameterID;
    juce::Rectangle<float> area;
    juce::Point<float> photoMiddle;
    float photoRadius = 0;
    juce::AffineTransform toLocal;
    juce::Image sticker, face;
    stage::Turning turning { false, 0, 225.0, -45.0 };
    APVTS::SliderAttachment attachment;
};

/** Small tag with the exact value, next to the knob under the mouse. */
class ValueTag : public juce::Component
{
public:
    ValueTag() { setInterceptsMouseClicks(false, false); setVisible(false); }

    void follow(PhotoKnob& knob)
    {
        if (! knob.isMouseOverOrDragging()) { if (current == &knob) { current = nullptr; setVisible(false); } return; }
        if (current != &knob && current != nullptr && current->isMouseButtonDown()) return;
        current = &knob;
        text = knob.getTextFromValue(knob.getValue());
        const auto k = getParentComponent()->getLocalArea(&knob, knob.getLocalBounds());
        const int w = juce::jmax(46, juce::GlyphArrangement::getStringWidthInt(uiFont(14), text) + 20);
        setBounds(juce::Rectangle<int>(w, 24).withCentre({ k.getCentreX(), k.getY() - 9 })
                      .constrainedWithin(getParentComponent()->getLocalBounds()));
        setVisible(true);
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced(0.5f);
        g.setColour(juce::Colour(0xf2111112)); g.fillRoundedRectangle(r, 5);
        g.setColour(juce::Colour(0xff4a4947)); g.drawRoundedRectangle(r, 5, 1);
        g.setColour(colours::text); g.setFont(uiFont(14));
        g.drawText(text, getLocalBounds(), juce::Justification::centred);
    }

private:
    PhotoKnob* current = nullptr;
    juce::String text;
};

/** Footswitch or push button in the picture, with its lamp. */
class PhotoSwitch : public juce::Button
{
public:
    PhotoSwitch(APVTS& state, const juce::String& id, juce::Rectangle<float> area, juce::Point<float> lampAt, float lampRadius, juce::Colour c)
        : juce::Button(id), colour(c), radius(lampRadius), attachment(state, id, *this)
    {
        setClickingTogglesState(true);
        const auto halo = juce::Rectangle<float>(7 * radius, 7 * radius).withCentre(lampAt);
        setBounds(area.getUnion(halo).getSmallestIntegerContainer());
        lamp = lampAt - getPosition().toFloat();
        if (auto* p = state.getParameter(id)) setTitle(p->getName(40));
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void paintButton(juce::Graphics& g, bool, bool) override { if (getToggleState()) drawLamp(g, lamp, radius, colour); }

private:
    juce::Colour colour;
    float radius;
    juce::Point<float> lamp;
    APVTS::ButtonAttachment attachment;
};

/** One of the two channel keys of an amp. Its light is part of the picture. */
class ChannelKey : public juce::Button
{
public:
    explicit ChannelKey(const juce::String& name) : juce::Button(name) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    void paintButton(juce::Graphics&, bool, bool) override {}
};

/** Flat styling for everything that is not photographed. */
class Look : public juce::LookAndFeel_V4
{
public:
    juce::Colour accent { colours::amber };

    Look()
    {
        setColour(juce::ComboBox::textColourId, colours::text);
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff1c1c1d));
        setColour(juce::PopupMenu::textColourId, colours::text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xff3a3937));
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour(juce::TextButton::textColourOffId, colours::dim);
        setColour(juce::TextButton::textColourOnId, colours::text);
        setColour(juce::Label::textColourId, colours::text);
    }

    juce::Font getTextButtonFont(juce::TextButton&, int h) override { return uiFont(h > 30 ? 13.0f : 12.0f, true, 0.04f); }
    juce::Font getComboBoxFont(juce::ComboBox& b) override { return uiFont(b.getHeight() > 24 ? 14.0f : 12.0f); }
    juce::Font getPopupMenuFont() override { return uiFont(15.0f, false); }

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        const float cy = (float) b.getHeight() * 0.5f;
        if (b.getToggleState()) drawLamp(g, { 12, cy }, 3.6f, accent);
        else { g.setColour(juce::Colour(0xff3b3a39)); g.fillEllipse(8.4f, cy - 3.6f, 7.2f, 7.2f); }
        g.setColour(b.getToggleState() || over ? colours::text : colours::dim);
        g.setFont(uiFont(11.5f, true, 0.06f));
        g.drawText(b.getButtonText(), 24, 0, b.getWidth() - 24, b.getHeight(), juce::Justification::centredLeft);
    }

    /** "tab": text with a line under the chosen one. Everything else: a quiet key. */
    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat();
        const bool on = b.getToggleState();
        if (b.getProperties().contains("tab"))
        {
            if (over && ! on) { g.setColour(juce::Colours::white.withAlpha(0.04f)); g.fillRoundedRectangle(r.reduced(2, 6), 4); }
            if (on) { g.setColour(accent); g.fillRoundedRectangle(r.removeFromBottom(2.5f).reduced(12, 0), 1.2f); }
            return;
        }
        r.reduce(0.5f, 0.5f);
        g.setColour(on ? accent.withMultipliedSaturation(0.8f).withMultipliedBrightness(0.42f) : juce::Colour(down ? 0xff39383a : over ? 0xff2e2e30 : 0xff242425));
        g.fillRoundedRectangle(r, 4);
        g.setColour(on ? accent.withAlpha(0.7f) : colours::line);
        g.drawRoundedRectangle(r, 4, 1);
    }

    void drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b) override
    {
        if (! b.getProperties().contains("display"))       // the pedals already have a photographed display
        {
            const auto r = juce::Rectangle<int>(w, h).toFloat().reduced(0.5f);
            g.setColour(juce::Colour(0xff242425)); g.fillRoundedRectangle(r, 4);
            g.setColour(colours::line); g.drawRoundedRectangle(r, 4, 1);
        }
        juce::Path arrow;
        const float x = (float) w - 13, y = (float) h * 0.5f;
        arrow.addTriangle(x - 4, y - 2, x + 4, y - 2, x, y + 3);
        g.setColour(b.isMouseOver(true) ? colours::text : colours::dim);
        g.fillPath(arrow);
    }

    void positionComboBoxText(juce::ComboBox& b, juce::Label& label) override
    {
        label.setBounds(4, 0, b.getWidth() - 24, b.getHeight());
        label.setFont(getComboBoxFont(b));
    }
};

/** Below the amp: opens the pedals and brings the amp back. Its lamps tell which pedals are on. */
class PedalsButton : public juce::Button
{
public:
    PedalsButton() : juce::Button("Pedals") { setMouseCursor(juce::MouseCursor::PointingHandCursor); }

    void show(bool pedalsInView, int pedalsOn, juce::Colour newAccent, int howMany = 4)
    {
        if (pedalsInView == open && pedalsOn == lit && newAccent == accent && howMany == count) return;
        open = pedalsInView; lit = pedalsOn; accent = newAccent; count = howMany;
        repaint();
    }

    void paintButton(juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced(1);
        const float round = r.getHeight() * 0.5f;
        g.setColour(juce::Colours::black.withAlpha(down ? 0.80f : over ? 0.72f : 0.60f)); g.fillRoundedRectangle(r, round);
        g.setColour(accent.withAlpha(over ? 1.0f : 0.65f)); g.drawRoundedRectangle(r, round, 1.3f);
        g.setColour(colours::text.withAlpha(over ? 1.0f : 0.9f));
        g.setFont(uiFont(13, true, 0.10f));
        if (open) { g.drawText("BACK TO AMP", r, juce::Justification::centred); return; }
        g.drawText("PEDALS", r.withTrimmedRight(62), juce::Justification::centred);
        for (int i = 0; i < count; ++i)
        {
            const juce::Point<float> at { r.getRight() - 26 - 14.0f * (float) (count - 1 - i), r.getCentreY() };
            if (lit & (1 << i)) drawLamp(g, at, 3, colours::red);
            else { g.setColour(juce::Colour(0xff4a4846)); g.fillEllipse(juce::Rectangle<float>(6, 6).withCentre(at)); }
        }
    }

private:
    bool open = false;
    int lit = 0, count = 4;
    juce::Colour accent { colours::amber };
};

/** Round arrow at the edge of the stage: shows the other side of the amp. */
class TurnButton : public juce::Button
{
public:
    explicit TurnButton(bool toTheRight) : juce::Button(toTheRight ? "Turn right" : "Turn left"), right(toTheRight)
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void paintButton(juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced(2);
        g.setColour(juce::Colours::black.withAlpha(over ? 0.55f : 0.35f)); g.fillEllipse(r);
        g.setColour(colours::text.withAlpha(over ? 0.8f : 0.35f)); g.drawEllipse(r, 1.2f);
        const auto c = r.getCentre(); const float s = r.getWidth() * (down ? 0.13f : 0.15f), d = right ? 1.0f : -1.0f;
        juce::Path p; p.startNewSubPath(c.x - 0.5f * d * s, c.y - s); p.lineTo(c.x + 0.6f * d * s, c.y); p.lineTo(c.x - 0.5f * d * s, c.y + s);
        g.setColour(colours::text.withAlpha(over ? 1.0f : 0.7f));
        g.strokePath(p, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

private:
    const bool right;
};
