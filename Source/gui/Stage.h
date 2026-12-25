#pragma once

#include <JuceHeader.h>
#include "BinaryData.h"
#include <map>

/** The photographic part of the window: amp front, amp back and pedal deck. One picture simply takes the place of another.
    The pictures come from Design/renderer, the camera below is the same as in studio.metal. */
namespace stage
{
constexpr int width = 1200, height = 617;
constexpr double imageAspect = 1800.0 / 925.0;
enum View { front, back, pedals, numViews };

/** One back for every amp, back.jpg. It is photographed a little closer (GREY in studio.metal), so everything on it moves along. */
inline juce::AffineTransform closer() { return juce::AffineTransform::translation(-600.0f, -322.0f).scaled(1.1f).translated(600.0f, 308.33f); }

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

/** Where the front knobs are in the pictures that are photographs. Radius 0: the amp comes from the renderer.
    Below 0: this amp does not have that knob. */
struct Spot { float x, y, radius; };
constexpr int numFront = 11;      // gain, tight, bass, mid, treble, presence, depth, master, drive, high mid, spring reverb
constexpr float wideScale = 1200.0f / 1800.0f * 925.0f / 887.0f, wideLeft = 16.6f;      // the photographs of 1774 x 887, cut a little at the sides
inline Spot knobOnPhoto(int model, int knob)
{
    if (model == 7)
    {
        // GAIN, BASS, LOW MID, TREBLE, MASTER, HIGH MID, REVERB
        const float x[] { 361.2f, 0, 610.2f, 750.4f, 1033.6f, 0, 0, 1351.8f, 0, 893.8f, 1193.6f };
        return { x[knob] * wideScale - wideLeft, 624.0f * wideScale, x[knob] > 0 ? 44.5f * wideScale : -1.0f };
    }
    if (knob > 8) return { 0, 0, -1 };
    if (model == 8)
    {
        // GAIN, no TIGHT, BASS, MIDDLE, TREBLE, PRESENCE, no DEPTH, MASTER, no DRIVE
        const float x[] { 400.0f, 0, 581.5f, 739.5f, 898.0f, 1058.5f, 0, 1218.5f, 0 };
        return { x[knob] * wideScale - wideLeft, 646.0f * wideScale, x[knob] > 0 ? 37.0f * wideScale : -1.0f };
    }
    if (model == 10)
    {
        // GAIN, TIGHT, BASS, MIDDLE, TREBLE, PRESENCE, no DEPTH, MASTER, DRIVE
        const float x[] { 444.5f, 680.3f, 813.8f, 929.4f, 1045.3f, 1184.3f, 0, 1305.7f, 563 };
        return { x[knob] * wideScale - wideLeft, 655.0f * wideScale, knob == 6 ? -1.0f : 25.7f * wideScale };
    }
    if (knob == 8) return { 0, 0, -1 };             // DRIVE, only there
    constexpr float scale = 1200.0f / 1748.0f;       // the photographs are 1748 x 900
    if (model == 12)
    {
        const float x[] { 386, 524, 660, 796, 932.5f, 1069, 1204.5f, 1341 };
        return { x[knob] * scale, 605 * scale - 0.6f, 35.0f * scale };
    }
    if (model == 9)
    {
        const float x[] { 372.5f, 509.5f, 647, 783, 921, 1058, 1195, 1332 };
        return { x[knob] * scale, 566 * scale - 0.6f, 34.5f * scale };
    }
    if (model == 11)
    {
        // PRE GAIN, no TIGHT, LOW, MID, HIGH, PRESENCE, RESONANCE, POST GAIN
        const float x[] { 501.7f, 0, 647.5f, 766, 884.7f, 1321.3f, 1192.2f, 1034.8f };
        return { x[knob] * scale, 631 * scale - 0.6f, knob == 1 ? -1.0f : 37.2f * scale };
    }
    return { 0, 0, 0 };
}
inline bool isPhoto(int model) { return knobOnPhoto(model, 0).radius > 0; }

/** Knobs with a grip that has to turn: the face of the first one is cut out and turned. Its painted mark stands
    at this angle, and the printed scale has its 0 and its 10 at these (degrees, counterclockwise from the right). */
struct Turning { bool on; double painted, zero, ten; float from = 0.38f, to = 0.90f, thick = 0.155f; juce::uint32 colour = 0xfff1eee6; };    // from: the mark, when only that turns
inline Turning turning(int model) { return model == 8 ? Turning { true, 90.0, 225.0, -45.0 } : model == 7 ? Turning { false, 0, 240.0, -60.0, 0.36f, 0.95f, 0.085f, 0xfffbfaf6 }
                                                : model == 10 ? Turning { false, 0, 236.0, -56.0, 0.02f, 1.02f, 0.105f, 0xffdccbb2 }
                                                : model == 11 ? Turning { true, 62.0, 240.0, -60.0 }
                                                : model == 12 ? Turning { false, 0, 225.0, -45.0, 0.29f, 0.77f, 0.13f, 0xffe8d9bd } : Turning { false, 0, 225.0, -45.0 }; }

/** Amps with two channels: the two keys with their names. */
inline bool hasChannels(int model) { return model == 11; }
inline juce::Rectangle<float> channelKey(int channel)
{
    constexpr float scale = 1200.0f / 1748.0f;
    return juce::Rectangle<float>(288, channel == 0 ? 585.0f : 631.0f, 124, 44) * scale;
}

/** The BRIGHT key, with its own light. */
inline bool hasBright(int model) { return model == 7; }
inline juce::Rectangle<float> brightKey() { return { 446 * wideScale - wideLeft, 614 * wideScale, 47 * wideScale, 42 * wideScale }; }

/** Whether the tubes can be seen in the picture. */
inline bool hasTubes(int model) { return model < 7 || model > 9; }

/** Black Waters moves: its stream is a loop made ahead of time (Design/photos/water.py), fireflies and smoke are
    one soft dot drawn over the picture. */
inline bool hasLife(int model) { return model == 12; }

/** The studio series has its own pictures of the pedals. */
inline juce::String deck(int model) { return model >= 13 ? juce::String("13") : model == 7 || model == 9 || model == 10 || model == 12 ? juce::String(model) : juce::String(); }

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

    /** Loads one missing picture of this amp, so that nothing waits for the disk later. */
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
        juce::StringArray all { "amp" + m, "back", "pedals" + deck(model) };
        if (hasTubes(model)) all.add("amp" + m + "hot");
        if (hasChannels(model)) all.add("amp" + m + "rhythm");
        if (hasBright(model)) all.add("amp" + m + "bright");
        if (hasLife(model)) all.add("water" + m);
        return all;
    }

    std::map<juce::String, juce::Image> cache;
};

class Stage : public juce::Component
{
public:
    Stage() { setOpaque(true); }

    void setView(int newView)
    {
        if (newView == view) return;
        view = newView;
        repaint();
    }

    void setChannel(int newChannel)
    {
        if (newChannel == channel) return;
        channel = newChannel;
        if (view == front && hasChannels(model)) repaint();
    }

    void setBright(bool on)
    {
        if (on == bright) return;
        bright = on;
        if (view == front && hasBright(model)) repaint();
    }

    /** The face of the knobs that turn as a whole, cut from the picture. */
    juce::Image face()
    {
        if (! turning(model).on) return {};
        const auto spot = knobOnPhoto(model, 0);
        const auto& photo = pictures.get("amp" + juce::String(model));
        const float scale = (float) photo.getWidth() / (float) width, r = spot.radius * scale;
        const int size = 2 * juce::roundToInt(r) + 4;
        juce::Image result(juce::Image::ARGB, size, size, true);
        juce::Graphics g(result);
        const float c = 0.5f * (float) size;
        g.drawImageTransformed(photo, juce::AffineTransform::translation(c - spot.x * scale, c - spot.y * scale));
        return result;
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
        if (view == front) repaint(tubes);
    }

    void advance(double seconds)
    {
        if (change > 0)
        {
            change = juce::jmax(0.0f, change - (float) (seconds / 0.35));
            if (change <= 0) pictures.forgetOthers(model);
            repaint();
        }
        else pictures.prepare(model);

        if (view != front || ! hasLife(model)) return;
        // Twelve pictures a second, and only what moves is painted again
        clock += seconds;
        if (const int now = (int) (clock * lifeRate); now != tick)
        {
            repaintFlies();
            tick = now;
            repaintFlies();
            repaint(stream);
            if (tick / 3 != smokeTick) { smokeTick = tick / 3; repaint(smoke); }       // slow and large: 4 a second are enough
        }
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colours::black);
        // The moving picture is painted again and again: the quick way of scaling costs a third
        if (view == front && hasLife(model)) g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
        draw(g, name(model), 1.0f);
        if (view == front) { drawGlow(g, model, 1.0f); drawLife(g, model, 1.0f); }
        if (change > 0)
        {
            draw(g, name(previous), change);
            if (view == front) { drawGlow(g, previous, change); drawLife(g, previous, change); }
        }
    }

private:
    static constexpr int lifeRate = 12, streamFrames = 48, streamTop = 800, streamHeight = 125, numFlies = 20;

    /** Where a firefly is at this moment: beside and above the amp. */
    juce::Point<float> fly(int i) const
    {
        juce::Random random(1000 + i * 77);
        const float x = i < 7 ? 8.0f + 50.0f * random.nextFloat() : i < 14 ? 1142.0f + 48.0f * random.nextFloat() : 150.0f + 900.0f * random.nextFloat();
        const float y = i < 14 ? 40.0f + 380.0f * random.nextFloat() : 10.0f + 85.0f * random.nextFloat();
        const float speed = 0.2f + 0.4f * random.nextFloat(), phase = 7.0f * random.nextFloat(), t = (float) tick / lifeRate;
        return { x + 14.0f * std::sin(t * speed + phase), y + 11.0f * std::cos(t * speed * 1.3f + 2 * phase) };
    }

    void repaintFlies()
    {
        for (int i = 0; i < numFlies; ++i) repaint(juce::Rectangle<float>(26.0f, 26.0f).withCentre(fly(i)).getSmallestIntegerContainer());
    }

    static juce::Image softDot(juce::Colour colour)
    {
        juce::Image image(juce::Image::ARGB, 64, 64, true);
        juce::Graphics g(image);
        g.setGradientFill(juce::ColourGradient(colour, 32, 32, colour.withAlpha(0.0f), 64, 32, true));
        g.fillEllipse(0, 0, 64, 64);
        return image;
    }

    void drawLife(juce::Graphics& g, int m, float alpha)
    {
        if (! hasLife(m)) return;
        const juce::Graphics::ScopedSaveState state(g);
        constexpr float scale = (float) width / 1800.0f;
        const auto& sheet = pictures.get("water" + juce::String(m));
        g.setOpacity(alpha);
        g.drawImageTransformed(sheet.getClippedImage({ 0, (tick % streamFrames) * streamHeight, sheet.getWidth(), streamHeight }),
                               juce::AffineTransform::scale(scale).translated(0.0f, streamTop * scale));

        const float t = (float) tick / lifeRate, slow = (float) smokeTick * 3 / lifeRate;
        {
            const juce::Graphics::ScopedSaveState behind(g);
            if (g.reduceClipRegion(smoke))
                for (int i = 0; i < 4; ++i)
                {
                    const float along = std::fmod(i * 210.0f + slow * 16.0f, 840.0f);
                    const auto at = juce::Point<float>(180.0f + along, 268.0f + 20.0f * std::sin(slow * 0.7f + i * 2.0f));
                    g.setOpacity(alpha * 0.16f * juce::jlimit(0.0f, 1.0f, juce::jmin(along, 840.0f - along) / 170.0f));
                    g.drawImage(goldDot, juce::Rectangle<float>(210.0f, 74.0f).withCentre(at), juce::RectanglePlacement::stretchToFit);
                }
        }
        for (int i = 0; i < numFlies; ++i)
        {
            const float pulse = 0.5f + 0.5f * std::sin(t * (1.1f + 0.13f * (float) (i % 7)) + i * 2.4f);
            const float shine = 0.25f + 0.75f * pulse * pulse;
            g.setOpacity(alpha * 0.55f * shine);
            g.drawImage(goldDot, juce::Rectangle<float>(22.0f, 22.0f).withCentre(fly(i)));
            g.setOpacity(alpha * shine);
            g.drawImage(lightDot, juce::Rectangle<float>(6.0f, 6.0f).withCentre(fly(i)));
        }
    }

    const juce::Rectangle<int> stream { 0, streamTop * width / 1800, width, height - streamTop * width / 1800 };
    const juce::Rectangle<int> smoke { 140, 198, 920, 150 };
    const juce::Image goldDot = softDot(juce::Colour(0xffffbe14)), lightDot = softDot(juce::Colour(0xfffff3b0));
    double clock = 0;
    int tick = 0, smokeTick = 0;

    juce::String name(int m) const { return view == front ? "amp" + juce::String(m) + (hasChannels(m) && channel == 0 ? "rhythm" : hasBright(m) && bright ? "bright" : "") : view == back ? juce::String("back") : "pedals" + deck(m); }

    void draw(juce::Graphics& g, const juce::String& name, float alpha)
    {
        g.setOpacity(alpha);
        g.drawImage(pictures.get(name), juce::Rectangle<float>((float) width, (float) (width / imageAspect)));
    }

    void drawGlow(juce::Graphics& g, int m, float alpha)
    {
        if (glow * alpha <= 0 || ! hasTubes(m)) return;
        const juce::Graphics::ScopedSaveState state(g);
        if (g.reduceClipRegion(tubes)) draw(g, "amp" + juce::String(m) + "hot", glow * alpha);
    }

    const juce::Rectangle<int> tubes = project(-0.0, 0.90, 1.55, 5.62, 1.22).toNearestInt();
    Pictures pictures;
    int view = front, channel = 1;
    int model = -1, previous = -1;
    bool bright = false;
    float change = 0, glow = 0;
};
}
