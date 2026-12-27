#pragma once

#include "Stage.h"
#include "Console.h"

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

/** The small lamp of a module in the bar. */
inline void drawBarLamp(juce::Graphics& g, juce::Point<float> c, bool on, bool over)
{
    if (over) { g.setColour(juce::Colours::white.withAlpha(0.16f)); g.fillEllipse(juce::Rectangle<float>(24, 24).withCentre(c)); }
    if (on) { drawLamp(g, c, 5.0f, juce::Colour(0xffffae3a)); return; }
    g.setColour(juce::Colours::white.withAlpha(0.20f)); g.fillEllipse(juce::Rectangle<float>(10, 10).withCentre(c));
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

    /** A drawn knob with a ring, for the toolbar. */
    void useAsDial(juce::Rectangle<int> bounds, const juce::Colour* ringColour)
    {
        dial = ringColour;
        setBounds(bounds);
    }

    /** A knob of the bar or of one of its drawers. */
    void useOnConsole(juce::Point<int> middle, int radius)
    {
        consoleRadius = radius;
        setBounds(juce::Rectangle<int>(2 * radius + 12, 2 * radius + 12).withCentre(middle));
    }

    /** The long fader of the console. */
    void useAsFader(juce::Rectangle<int> bounds)
    {
        isFader = true;
        setSliderStyle(juce::Slider::LinearHorizontal);
        setSliderSnapsToMousePosition(false);
        setBounds(bounds);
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

    /** Lamps inside the knob that follow it. A transparent colour: none. */
    void setArc(juce::Colour colour) { if (colour != arc) { arc = colour; repaint(); } }

    bool hitTest(int px, int py) override
    {
        if (isFader) return true;
        return juce::Point<int>(px, py).toFloat().getDistanceFrom(getLocalBounds().toFloat().getCentre()) < 0.46f * (float) getWidth();
    }

    void paint(juce::Graphics& g) override
    {
        const float set = (float) valueToProportionOfLength(getValue());
        if (isFader)
        {
            const auto r = getLocalBounds().toFloat();
            console::drawFader(g, { r.getX() + console::faderEnds + set * (r.getWidth() - 2 * console::faderEnds), r.getCentreY() }, isMouseOverOrDragging());
            return;
        }
        if (consoleRadius > 0)
        {
            console::drawKnob(g, getLocalBounds().toFloat().getCentre(), (float) consoleRadius, juce::MathConstants<float>::pi * (1.25f + 1.5f * set), isMouseOverOrDragging(), isEnabled());
            return;
        }
        if (dial != nullptr)
        {
            const auto m = getLocalBounds().toFloat().getCentre();
            const float R = 0.5f * (float) getWidth() - 2.5f, at = juce::MathConstants<float>::pi * (1.25f + 1.5f * (float) valueToProportionOfLength(getValue()));
            const auto disc = juce::Rectangle<float>(2 * R - 7, 2 * R - 7).withCentre(m);
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3a3a40), m.x - 0.3f * R, m.y - 0.5f * R, juce::Colour(0xff131316), m.x + 0.4f * R, m.y + R, true));
            g.fillEllipse(disc);
            const auto ring = [&](float to, juce::Colour c)
            {
                juce::Path p; p.addCentredArc(m.x, m.y, R, R, 0, juce::MathConstants<float>::pi * 1.25f, to, true);
                g.setColour(c); g.strokePath(p, juce::PathStrokeType(2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            };
            ring(juce::MathConstants<float>::pi * 2.75f, juce::Colours::white.withAlpha(0.14f));
            ring(at, dial->withAlpha(isEnabled() ? 1.0f : 0.3f));
            g.setColour(juce::Colours::white.withAlpha(isMouseOverOrDragging() ? 1.0f : 0.88f));
            g.drawLine({ m.getPointOnCircumference(R * 0.28f, at), m.getPointOnCircumference(R * 0.72f, at) }, 2.2f);
            return;
        }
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
        const bool leds = flat && ! arc.isTransparent();
        juce::Path mark; mark.addLineSegment(leds ? juce::Line<float>(onPhoto(photoRadius * 0.74f), onPhoto(photoRadius * 1.08f)) : juce::Line<float>(from, to), thick);
        if (leds)
        {
            // Little lamps inside the knob, one for every number: they come on from 0 up to where the knob stands
            const auto m = photoMiddle.transformedBy(toLocal);
            const double set = valueToProportionOfLength(getValue());
            for (int i = 0; i <= 10; ++i)
            {
                const float a = juce::MathConstants<float>::pi * (1.25f + 1.5f * (float) i / 10.0f);     // clockwise from straight up
                const auto at = m.getPointOnCircumference(0.56f * photoRadius, a);
                const float dot = 0.10f * photoRadius;
                const bool on = set > 0.001 && (double) i / 10.0 <= set + 0.001;
                if (on) { g.setColour(arc.withAlpha(0.35f)); g.fillEllipse(juce::Rectangle<float>(3.6f * dot, 3.6f * dot).withCentre(at)); }
                g.setColour(on ? arc.brighter(0.5f) : arc.withAlpha(0.18f));
                g.fillEllipse(juce::Rectangle<float>(1.7f * dot, 1.7f * dot).withCentre(at));
            }
        }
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
    juce::Image face;
    const juce::Colour* dial = nullptr;
    int consoleRadius = 0;
    bool isFader = false;
    juce::Colour arc { juce::Colours::transparentBlack };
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

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool over, bool down) override
    {
        if (b.getProperties().contains("lamp"))
        {
            drawBarLamp(g, b.getLocalBounds().toFloat().getCentre(), b.getToggleState(), over);
            return;
        }
        if (b.getProperties().contains("console"))
        {
            console::drawKey(g, b.getLocalBounds().toFloat(), b.getToggleState(), over, down, b.isEnabled());
            g.setColour(console::keyText(b.getToggleState(), b.isEnabled())); g.setFont(uiFont(12));
            g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
            return;
        }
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
        if (b.getProperties().contains("console"))
        {
            console::drawKey(g, r, on, over, down, b.isEnabled());
            return;
        }
        if (b.getProperties().contains("tab"))
        {
            const float round = r.getHeight() * 0.5f;
            if (on || over) { g.setColour(juce::Colours::white.withAlpha(on ? 0.15f : 0.06f)); g.fillRoundedRectangle(r, round); }
            return;
        }
        r.reduce(0.5f, 0.5f);
        const float round = juce::jmin(14.0f, r.getHeight() * 0.5f);
        g.setColour(on ? accent.withAlpha(0.20f) : juce::Colours::white.withAlpha(down ? 0.16f : over ? 0.11f : 0.06f));
        g.fillRoundedRectangle(r, round);
        if (on) { g.setColour(accent.withAlpha(0.85f)); g.drawRoundedRectangle(r, round, 1.2f); }
    }

    /** The keys of the bar are amber while they are on: their text turns dark. */
    void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool over, bool down) override
    {
        if (! b.getProperties().contains("console")) { LookAndFeel_V4::drawButtonText(g, b, over, down); return; }
        g.setColour(console::keyText(b.getToggleState(), b.isEnabled())); g.setFont(uiFont(12));
        g.drawText(b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
    }

    void drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b) override
    {
        if (b.getProperties().contains("console"))
        {
            const auto r = juce::Rectangle<int>(w, h).toFloat().reduced(0.5f);
            g.setColour(juce::Colours::white.withAlpha(b.isMouseOver(true) ? 0.15f : 0.08f)); g.fillRoundedRectangle(r, 0.5f * r.getHeight());
        }
        else if (! b.getProperties().contains("display"))       // the pedals already have a photographed display
        {
            const auto r = juce::Rectangle<int>(w, h).toFloat().reduced(0.5f);
            g.setColour(juce::Colours::white.withAlpha(0.07f)); g.fillRoundedRectangle(r, juce::jmin(12.0f, r.getHeight() * 0.5f));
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

/** A gear: opens a small card with the settings that are not needed all the time. */
class GearButton : public juce::Button
{
public:
    explicit GearButton(const juce::String& name) : juce::Button(name) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }

    void paintButton(juce::Graphics& g, bool over, bool) override
    {
        console::drawGear(g, getLocalBounds().toFloat().getCentre(), 8.5f,
                          getToggleState() ? console::lamp : juce::Colours::white.withAlpha(over ? 1.0f : 0.62f));
    }
};

/** One part of the bar: lamp, value and name. A click opens its drawer; the lamp itself may be a button on top of it. */
class BarModule : public juce::Button
{
public:
    BarModule(const juce::String& buttonName, const juce::String& nameBelow, bool ownLamp, bool hasDrawer)
        : juce::Button(buttonName), below(nameBelow), drawsLamp(ownLamp), arrow(hasDrawer) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }

    static constexpr int lampLeft = 54;            // of the middle

    void show(const juce::String& newValue, bool newLit, bool newGreen = false)
    {
        if (newValue == value && newLit == lit && newGreen == green) return;
        value = newValue; lit = newLit; green = newGreen;
        repaint();
    }

    void paintButton(juce::Graphics& g, bool over, bool down) override
    {
        const float x = 0.5f * (float) getWidth(), y = (float) (console::middle - getY());
        const bool open = getToggleState();
        if (open || over) { g.setColour(juce::Colours::white.withAlpha(open ? 0.13f : down ? 0.10f : 0.06f)); g.fillRect(getLocalBounds().withTrimmedLeft(1).reduced(0, 1)); }
        if (drawsLamp) drawBarLamp(g, { x - lampLeft, y }, lit, false);
        g.setColour(juce::Colours::white.withAlpha(lit || open ? 1.0f : 0.72f)); g.setFont(uiFont(14));
        g.drawText(value, juce::Rectangle<float>(88, 20).withCentre({ x, y }), juce::Justification::centred);
        if (green) { g.setColour(colours::green); g.fillEllipse(juce::Rectangle<float>(4, 4).withCentre({ x - lampLeft, y - 14 })); }
        if (arrow)
        {
            const float s = open ? 1.0f : -1.0f, ax = x + 54;
            juce::Path p; p.startNewSubPath(ax - 5, y - 2.5f * s); p.lineTo(ax, y + 2.5f * s); p.lineTo(ax + 5, y - 2.5f * s);
            g.setColour(open ? console::lamp : juce::Colours::white.withAlpha(over ? 0.9f : 0.5f));
            g.strokePath(p, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        console::label(g, below, x, (float) (console::labels - getY()));
    }

private:
    const juce::String below;
    const bool drawsLamp, arrow;
    juce::String value;
    bool lit = false, green = false;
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

/** Under the pedals: the chain as line drawings. A click switches a pedal on or off. */
class PedalChain : public juce::Component
{
public:
    struct Link { juce::String name; juce::Colour colour; bool on = false; };

    PedalChain() { setMouseCursor(juce::MouseCursor::PointingHandCursor); }

    std::function<void(int)> onToggle;

    void show(std::vector<Link> now)
    {
        bool same = now.size() == links.size();
        for (size_t i = 0; same && i < now.size(); ++i) same = now[i].name == links[i].name && now[i].on == links[i].on && now[i].colour == links[i].colour;
        if (same) return;
        links = std::move(now);
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        for (int i = 0; i < (int) links.size(); ++i)
        {
            const auto& l = links[(size_t) i];
            const auto c = l.on ? l.colour : juce::Colours::white.withAlpha(0.45f);
            const float x = centre(i);
            if (i > 0) { g.setColour(juce::Colours::white.withAlpha(0.22f)); g.drawLine(centre(i - 1) + 20, 24, x - 20, 24, 1.3f); }
            g.setColour(c);
            g.drawRoundedRectangle(x - 15, 2, 30, 44, 5, l.on ? 1.8f : 1.3f);
            g.drawEllipse(x - 5, 31, 10, 10, 1.3f);
            for (float k : { -6.0f, 6.0f }) g.drawEllipse(x + k - 3, 10, 6, 6, 1.2f);
            g.setFont(uiFont(10, true, 0.14f));
            g.drawText(l.name, juce::Rectangle<float>(100, 16).withCentre({ x, 58 }), juce::Justification::centred);
        }
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        for (int i = 0; i < (int) links.size(); ++i)
            if (std::abs((float) e.x - centre(i)) < 40 && onToggle != nullptr) onToggle(i);
    }

private:
    float centre(int i) const { return 0.5f * (float) getWidth() + 110.0f * ((float) i - 0.5f * (float) (links.size() - 1)); }
    std::vector<Link> links;
};
