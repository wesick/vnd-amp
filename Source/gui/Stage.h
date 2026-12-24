#pragma once

#include <JuceHeader.h>
#include "BinaryData.h"
#include <map>

/** The photographic part of the window: amp front, amp back, pedal deck and the turns between them.
    The pictures come from Design/renderer, the camera below is the same as in studio.metal. */
namespace stage
{
constexpr int width = 1200, height = 617;
constexpr double imageAspect = 1800.0 / 925.0;
enum View { front, back, pedals, numViews };     // a full round trip, see Stage::setPosition

/** Where a point of the 3D scene lands on the stage. */
inline juce::Point<float> project(double x, double y, double z)
{
    const double length = std::sqrt(2.26 * 2.26 + 27.0 * 27.0), fy = -2.26 / length, fz = -27.0 / length, halfW = 6.95 / 25.4;
    const double vy = y - 2.3, vz = z - 27.0, depth = vy * fy + vz * fz, up = -vy * fz + vz * fy;
    return { (float) ((x / depth / halfW + 1) * 0.5 * width),
             (float) ((1 - up / depth / halfW * imageAspect) * 0.5 * width / imageAspect) };
}

inline juce::Rectangle<float> project(double x, double y, double z, double halfWidth, double halfHeight)
{
    return { project(x - halfWidth, y + halfHeight, z), project(x + halfWidth, y - halfHeight, z) };
}

/** The studio series stands in a wooden room of its own, so it also has its own pictures of the pedals. */
inline juce::String deck(int model) { return model >= 13 ? juce::String("13") : model == 7 || model == 9 || model == 10 || model == 12 ? juce::String(model) : juce::String(); }

inline juce::String deckAngle(int model, int angle) { const auto d = deck(model); return (d.isEmpty() ? d : d + "_") + juce::String(angle); }

class Pictures
{
public:
    const juce::Image& get(const juce::String& name)
    {
        auto& image = cache[name];
        if (! image.isValid())
        {
            int size = 0;
            if (const char* data = BinaryData::getNamedResource((name + "_jpg").toRawUTF8(), size))
                image = juce::ImageFileFormat::loadFrom(data, (size_t) size);
            jassert(image.isValid());
        }
        return image;
    }

    /** Loads one missing picture of this amp, so that a turn never waits for the disk. */
    void prepare(int model)
    {
        for (const auto& name : names(model))
            if (cache.find(name) == cache.end()) { get(name); return; }
    }

    void forgetOthers(int model)
    {
        const auto keep = names(model);
        for (auto i = cache.begin(); i != cache.end();) i = keep.contains(i->first) ? std::next(i) : cache.erase(i);
    }

private:
    static juce::StringArray names(int model)
    {
        const juce::String m(model);
        juce::StringArray all { "amp" + m, "amp" + m + "hot", "back" + m, "pedals" + deck(model) };
        for (int a = 10; a < 360; a += 10)
        {
            if (a != 180) all.add("a" + m + "_" + juce::String(a));
            if (a < 90 || a > 270 || a == 90) all.add("p" + deckAngle(model, a));
        }
        return all;
    }

    std::map<juce::String, juce::Image> cache;
};

class Stage : public juce::Component
{
public:
    Stage() { setOpaque(true); }

    /** 0 front, 1 back, 2 pedals; anything between is on the way. */
    void setPosition(double newPosition)
    {
        newPosition = std::fmod(newPosition + 3.0, 3.0);
        if (std::abs(newPosition - position) < 1.0e-9) return;
        position = newPosition;
        repaint();
    }

    void setModel(int newModel, bool fade)
    {
        if (newModel == model) return;
        previous = model; model = newModel;
        change = fade && previous >= 0 ? 1.0f : 0.0f;
        if (change <= 0) pictures.forgetOthers(model);
        repaint();
    }

    /** The tubes follow the playing, 0..1. */
    void setGlow(float newGlow)
    {
        if (std::abs(newGlow - glow) < 0.012f) return;
        glow = newGlow;
        if (position <= 0) repaint(tubes);
    }

    void advance(double seconds, bool turning)
    {
        if (change > 0)
        {
            change = juce::jmax(0.0f, change - (float) (seconds / 0.35));
            if (change <= 0) pictures.forgetOthers(model);
            repaint();
        }
        else if (! turning) pictures.prepare(model);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colours::black);
        const int segment = (int) position;
        const double at = (position - segment) * 18.0;
        const int k = (int) at;
        const float blend = (float) (at - k);

        if (k > 0 && k < 17)
        {
            // In full motion: mix the two pictures at their own small size, enlarge only once
            {
                juce::Graphics small(mixed);
                small.drawImageAt(pictures.get(frame(segment, k, model)), 0, 0);
                small.setOpacity(blend);
                small.drawImageAt(pictures.get(frame(segment, k + 1, model)), 0, 0);
            }
            g.setImageResamplingQuality(juce::Graphics::mediumResamplingQuality);
            g.drawImage(mixed, juce::Rectangle<float>((float) width, (float) (width / imageAspect)));
            return;
        }
        draw(g, frame(segment, k, model), 1.0f);
        if (k == 0 && segment == front) drawGlow(g, model, 1.0f - blend);
        if (blend > 0) draw(g, frame(segment, k + 1, model), blend);
        if (change > 0 && k == 0 && blend <= 0)
        {
            draw(g, frame(segment, 0, previous), change);
            if (segment == front) drawGlow(g, previous, change);
        }
    }

private:
    /** Eighteen steps of ten degrees between two views. */
    static juce::String frame(int segment, int k, int m)
    {
        const juce::String amp(m);
        if (k == 18) { segment = (segment + 1) % numViews; k = 0; }
        if (k == 0) return segment == front ? "amp" + amp : segment == back ? "back" + amp : "pedals" + deck(m);
        const juce::String angle((segment == front || (segment == pedals && k < 10) ? 0 : 180) + 10 * k);
        const bool pedalDeck = (segment == back && k > 9) || (segment == pedals && k < 10);
        return pedalDeck ? "p" + deckAngle(m, angle.getIntValue()) : "a" + amp + "_" + angle;
    }

    void draw(juce::Graphics& g, const juce::String& name, float alpha)
    {
        g.setOpacity(alpha);
        g.drawImage(pictures.get(name), juce::Rectangle<float>((float) width, (float) (width / imageAspect)));
    }

    void drawGlow(juce::Graphics& g, int m, float alpha)
    {
        if (glow * alpha <= 0) return;
        const juce::Graphics::ScopedSaveState state(g);
        if (g.reduceClipRegion(tubes)) draw(g, "amp" + juce::String(m) + "hot", glow * alpha);
    }

    const juce::Rectangle<int> tubes = project(-0.0, 0.90, 1.55, 5.62, 1.22).toNearestInt();
    Pictures pictures;
    juce::Image mixed { juce::Image::RGB, 760, 390, true };
    double position = 0;
    int model = -1, previous = -1;
    float change = 0, glow = 0;
};
}
