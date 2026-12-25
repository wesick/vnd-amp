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
inline Turning turning(int model) { return model == 16 ? Turning { false, 0, 225.0, -45.0, 0.18f, 1.0f, 0.17f, 0xffff5a5e }
                                                : model == 13 ? Turning { false, 0, 225.0, -45.0, 0.18f, 1.0f, 0.17f, 0xfff0e2ff }
                                                : model == 14 ? Turning { false, 0, 225.0, -45.0, 0.18f, 1.06f, 0.18f, 0xff0a6cff }
                                                : model == 15 ? Turning { false, 0, 225.0, -45.0, 0.18f, 1.02f, 0.18f, 0xffffa63d }
                                                : model == 8 ? Turning { true, 90.0, 225.0, -45.0 } : model == 7 ? Turning { false, 0, 240.0, -60.0, 0.36f, 0.95f, 0.085f, 0xfffbfaf6 }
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
inline bool hasTubes(int model) { return model < 7 || (model > 9 && model < 12); }      // Black Waters: its lamps stay still

/** The bass amps: every light off in amp13..16, every light on in amp13lit..16lit. */
inline bool isBassAmp(int model) { return model >= 13; }

/** The bass amps' knobs, in this order: gain, clean, bass, low mid, middle, high mid, treble, presence, master, mid freq. */
constexpr int numBassKnobs = 10;
inline Spot bassKnobOnPhoto(int model, int knob)
{
    constexpr float scale = 1200.0f / 1748.0f;
    static const float x[4][numBassKnobs] { { 407, 542, 678, 776, 0, 875, 974, 1073, 1367, 0 },
                                            { 436, 0, 680, 0, 820, 0, 1100, 0, 1344, 960 },
                                            { 412, 0, 660, 0, 840, 0, 1020, 0, 1351, 0 },
                                            { 509, 0, 697, 0, 836, 0, 972, 1150, 1303, 0 } };
    const int a = model - 13;
    const float y[] { 586, 576, 566, 594 }, radius[] { 34, 31, 31, 33 };
    return { x[a][knob] * scale, y[a] * scale - 0.6f, x[a][knob] > 0 ? radius[a] * scale : -1.0f };
}

/** The keys painted on the bass amps: which setting, what a click makes of it (below 0: the other way round)
    and where it is on the photograph. Its light is that piece of the "lit" picture. */
struct BassKey { const char* id; int sets; float x, y, w, h; };
inline const std::vector<BassKey>& bassKeys(int model)
{
    static const std::vector<BassKey> keys[] {
        { { "b_dirty", 0, 1157, 570, 57, 38 }, { "b_dirty", 1, 1215, 568, 61, 42 }, { "b_power", -1, 1448, 536, 52, 78 } },
        { { "b_bassCut", -1, 337, 566, 31, 31 }, { "b_ultraHi", -1, 502, 540, 40, 27 }, { "b_ultraLo", -1, 502, 604, 40, 27 }, { "b_power", -1, 1397, 554, 38, 38 }, { "b_power", -1, 1449, 529, 50, 80 } },
        { { "b_power", -1, 1422, 536, 36, 36 }, { "b_power", -1, 1478, 540, 52, 80 } },
        { { "b_dirty", -1, 366, 586, 34, 23 }, { "b_power", -1, 1405, 564, 30, 30 }, { "b_power", -1, 1460, 540, 52, 72 } } };
    return keys[model - 13];
}
inline juce::Rectangle<float> onStage(const BassKey& k) { constexpr float s = 1200.0f / 1748.0f; return { k.x * s, k.y * s - 0.6f, k.w * s, k.h * s }; }

/** Black Waters moves: its stream is a loop made ahead of time (Design/photos/water.py), fireflies are
    one soft dot drawn over the picture. */
inline bool hasLife(int model) { return model == 12; }

/** The violet bass amp moves too: smoke behind it, and the red tube on the wall goes on and off. */
inline bool hasSmoke(int model) { return model == 13; }


/** Where the picture lies in the window: stage units to window units. */
inline juce::AffineTransform inWindow() { return juce::AffineTransform::scale(1.08f).translated(30.0f, -10.0f); }

/** The three guitar pedals are one rendered picture (1800 x 925), once with its lamps on and once with them off.
    Places in that picture, in stage units. */
inline juce::Point<float> onBoard(float px, float py) { return { px / 1.5f, py / 1.5f }; }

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
            if (name.startsWith("amp") || name.startsWith("water") || name == "back" || name.startsWith("pedalboard") || name.startsWith("bassboard")) fadeSides(image);
            if (name.startsWith("pedalboard") || name.startsWith("bassboard")) fadeFoot(image);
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
    /** The picture runs out softly at both sides, into the backdrop of the window. */
    static void fadeSides(juce::Image& image)
    {
        image = image.convertedToFormat(juce::Image::ARGB);
        const juce::Image::BitmapData data(image, juce::Image::BitmapData::readWrite);
        const int edge = data.width * 7 / 100;
        for (int x = 0; x < edge; ++x)
        {
            const float a = (float) x / (float) edge;
            for (int y = 0; y < data.height; ++y)
                for (int column : { x, data.width - 1 - x })
                    reinterpret_cast<juce::PixelARGB*>(data.getPixelPointer(column, y))->multiplyAlpha(a * a * (3.0f - 2.0f * a));
        }
    }

    /** The floor of the pedals runs out into the window below it. */
    static void fadeFoot(juce::Image& image)
    {
        const juce::Image::BitmapData data(image, juce::Image::BitmapData::readWrite);
        const int edge = data.height * 10 / 100;
        for (int y = 0; y < edge; ++y)
        {
            const float a = (float) y / (float) edge;
            for (int x = 0; x < data.width; ++x)
                reinterpret_cast<juce::PixelARGB*>(data.getPixelPointer(x, data.height - 1 - y))->multiplyAlpha(a * a * (3.0f - 2.0f * a));
        }
    }

    static juce::StringArray names(int model)
    {
        const juce::String m(model);
        juce::StringArray all { "amp" + m, "back" };
        if (isBassAmp(model)) all.addArray({ "bassboard", "bassboardoff" }); else all.addArray({ "pedalboard", "pedalboardoff" });
        if (hasTubes(model)) all.add("amp" + m + "hot");
        if (hasChannels(model)) all.add("amp" + m + "rhythm");
        if (hasBright(model)) all.add("amp" + m + "bright");
        if (hasLife(model)) all.add("water" + m);
        if (isBassAmp(model)) all.add("amp" + m + "lit");
        return all;
    }

    std::map<juce::String, juce::Image> cache;
};

class Stage : public juce::Component
{
public:
    Stage() { setInterceptsMouseClicks(false, false); }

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

    /** Which of the painted keys of a bass amp are on, one bit each. */
    void setLights(int newLights)
    {
        if (newLights == lights) return;
        lights = newLights;
        if (view == front && isBassAmp(model)) repaint();
    }

    /** Which guitar pedals are on, one bit each: overdrive, delay, room. */
    void setPedals(int now)
    {
        if (now == pedalsOn) return;
        pedalsOn = now;
        if (view == pedals) repaint();
    }

    void setBright(bool on)
    {
        if (on == bright) return;
        bright = on;
        if (view == front && hasBright(model)) repaint();
    }

    /** The amp picture, for the backdrop of the window. */
    juce::Image photo(int m) { return pictures.get("amp" + juce::String(m)); }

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

        if (view == front && hasSmoke(model))
        {
            clock += seconds;
            if (const int now = (int) (clock * lifeRate); now != tick)
            {
                const float before = tubeDark(tick);
                tick = now;
                if (tubeDark(tick) != before) repaint(tubeOnWall);
                if (tick % 2 == 0) repaint(violetSmoke);
            }
            return;
        }
        if (view != front || ! hasLife(model)) return;
        // Twelve pictures a second, and only what moves is painted again
        clock += seconds;
        if (const int now = (int) (clock * lifeRate); now != tick)
        {
            repaintFlies();
            tick = now;
            repaintFlies();
            repaint(stream);
        }
    }

    void paint(juce::Graphics& g) override
    {
        if (view == pedals) { drawPedals(g); return; }
        // The moving picture is painted again and again: the quick way of scaling costs a third
        if (view == front && (hasLife(model) || hasSmoke(model))) g.setImageResamplingQuality(juce::Graphics::lowResamplingQuality);
        draw(g, name(model), 1.0f);
        if (view == front) { drawGlow(g, model, 1.0f); drawLife(g, model, 1.0f); drawLights(g, model, 1.0f); }
        if (change > 0)
        {
            draw(g, name(previous), change);
            if (view == front) { drawGlow(g, previous, change); drawLife(g, previous, change); drawLights(g, previous, change); }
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

    /** How far the red tube is off at this moment: two seconds on, then off, then a few nervous blinks. */
    static float tubeDark(int at)
    {
        const int beat = at % (lifeRate * 4);
        const bool off = (beat >= 24 && beat < 34) || beat == 36 || beat == 39 || beat == 40;
        return off ? 1.0f : 0.0f;
    }

    /** Slow clouds above the amp, and the wall without its red light while the tube is off. */
    void drawMist(juce::Graphics& g, float alpha)
    {
        if (const float dark = tubeDark(tick); dark > 0)
        {
            const juce::Graphics::ScopedSaveState wall(g);
            if (g.reduceClipRegion(tubeOnWall)) draw(g, "amp13lit", alpha * dark);
        }
        const juce::Graphics::ScopedSaveState behind(g);
        if (! g.reduceClipRegion(violetSmoke)) return;
        const float t = (float) tick / lifeRate;
        for (int i = 0; i < 9; ++i)
        {
            const float along = std::fmod((float) i * 173.0f + t * (11.0f + 2.0f * (float) (i % 3)), 1400.0f) - 100.0f;
            const float high = 130.0f - 7.0f * (float) (i % 4) + 14.0f * std::sin(t * 0.5f + (float) i * 1.7f);
            const float breath = 0.6f + 0.4f * std::sin(t * 0.8f + (float) i * 2.3f);
            g.setOpacity(alpha * 0.55f * breath);
            g.drawImage(i % 2 == 0 ? violetDot : pinkDot, juce::Rectangle<float>(300.0f, 90.0f).withCentre({ along, high }), juce::RectanglePlacement::stretchToFit);
        }
    }

    void drawLife(juce::Graphics& g, int m, float alpha)
    {
        if (hasSmoke(m)) drawMist(g, alpha);
        if (! hasLife(m)) return;
        const juce::Graphics::ScopedSaveState state(g);
        constexpr float scale = (float) width / 1800.0f;
        const auto& sheet = pictures.get("water" + juce::String(m));
        g.setOpacity(alpha);
        g.drawImageTransformed(sheet.getClippedImage({ 0, (tick % streamFrames) * streamHeight, sheet.getWidth(), streamHeight }),
                               juce::AffineTransform::scale(scale).translated(0.0f, streamTop * scale));

        const float t = (float) tick / lifeRate;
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
    const juce::Rectangle<int> tubeOnWall { 0, 0, 412, 206 }, violetSmoke { 0, 50, 1200, 118 };
    const juce::Image violetDot = softDot(juce::Colour(0xffb98af0)), pinkDot = softDot(juce::Colour(0xfff07ac0));
    const juce::Image goldDot = softDot(juce::Colour(0xffffbe14)), lightDot = softDot(juce::Colour(0xfffff3b0));
    double clock = 0;
    int tick = 0;

    juce::String name(int m) const { return view == front ? "amp" + juce::String(m) + (hasChannels(m) && channel == 0 ? "rhythm" : hasBright(m) && bright ? "bright" : "") : view == back ? juce::String("back") : juce::String(); }      // the pedals: drawPedals

    void drawPedals(juce::Graphics& g)
    {
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        const bool bassSide = isBassAmp(model);
        const juce::String board(bassSide ? "bassboard" : "pedalboard");
        draw(g, board + "off", 1.0f);
        const std::vector<int> from = bassSide ? std::vector<int> { 0, 557, width } : std::vector<int> { 0, 373, 713, width };      // the gaps between the pedals
        for (size_t i = 0; i + 1 < from.size(); ++i)
        {
            if ((pedalsOn & (1 << i)) == 0) continue;
            const juce::Graphics::ScopedSaveState state(g);
            g.reduceClipRegion(from[i], 0, from[i + 1] - from[i], height);
            draw(g, board, 1.0f);
        }
    }

    void draw(juce::Graphics& g, const juce::String& name, float alpha)
    {
        g.setOpacity(alpha);
        g.drawImage(pictures.get(name), juce::Rectangle<float>((float) width, (float) (width / imageAspect)));
    }

    void drawLights(juce::Graphics& g, int m, float alpha)
    {
        if (! isBassAmp(m) || m != model) return;
        const auto& keys = bassKeys(m);
        for (size_t i = 0; i < keys.size(); ++i)
        {
            if ((lights & (1 << i)) == 0) continue;
            const juce::Graphics::ScopedSaveState state(g);
            if (g.reduceClipRegion(onStage(keys[i]).getSmallestIntegerContainer())) draw(g, "amp" + juce::String(m) + "lit", alpha);
        }
    }

    void drawGlow(juce::Graphics& g, int m, float alpha)
    {
        if (glow * alpha <= 0 || ! hasTubes(m)) return;
        const juce::Graphics::ScopedSaveState state(g);
        if (g.reduceClipRegion(tubes)) draw(g, "amp" + juce::String(m) + "hot", glow * alpha);
    }

    const juce::Rectangle<int> tubes = project(-0.0, 0.90, 1.55, 5.62, 1.22).toNearestInt();
    Pictures pictures;
    int view = front, channel = 1, lights = 0, pedalsOn = 0;
    int model = -1, previous = -1;
    bool bright = false;
    float change = 0, glow = 0;
};
}
