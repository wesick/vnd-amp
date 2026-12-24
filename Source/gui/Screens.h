#pragma once

#include "Controls.h"
#include "../PluginProcessor.h"

/** The display on the back of the amp: cabinet, microphone and the player's own IRs. */
class CabScreen : public juce::Component
{
public:
    explicit CabScreen(VND_AMPSAudioProcessor& p) : processor(p)
    {
        for (auto* b : { &vCabs, &styleCabs, &userIR }) { b->getProperties().set("tab", true); addAndMakeVisible(b); }
        for (auto* b : { &load, &previous, &next }) addChildComponent(b);
        vCabs.onClick = [this] { browse(0); };
        styleCabs.onClick = [this] { browse(1); };
        for (int i = 0; i < 2; ++i) { sizes[i].onClick = [this, i] { chooseSize(i); }; addChildComponent(sizes[i]); }
        userIR.onClick = [this] { if (processor.getUserIRName().isEmpty()) chooseFile(); else set("cabSrc", 1); };
        load.onClick = [this] { chooseFile(); };
        previous.onClick = [this] { processor.stepUserIR(-1); };
        next.onClick = [this] { processor.stepUserIR(1); };
        const auto cabs = processor.parameters.getParameter("cabType")->getAllValueStrings();
        for (int i = 0; i < cabs.size(); ++i)
        {
            if (i < vnd::numStyleCabs) { if (! cabs[i].startsWith("Bass")) { names[1].add(cabs[i]); styleIds.push_back(i); } }
            else if ((i - vnd::numStyleCabs) % 2 == 0) names[0].add(cabs[i].fromFirstOccurrenceOf(" ", false, false));
        }
        mics = processor.parameters.getParameter("micType")->getAllValueStrings();
    }

    juce::Colour accent { colours::amber };

    bool isUsingIR() const { return usingIR; }

    /** The bass side has three cabinets of its own, or none (DI). */
    void setBass(bool on)
    {
        bass = on;
        vCabs.setButtonText(bass ? "BASS CABS" : "V CABS");
        styleCabs.setVisible(! bass);
        shown.fill(-1);
        refresh();
        updateKeys();
        repaint();
    }

    /** Called for every frame: follows the host, presets and the knobs beside the display. */
    void refresh()
    {
        const auto name = processor.getUserIRName();
        const std::array<float, 6> now { get("cabSrc"), get(bass ? "b_cab" : "cabType"), get("micType"), get("micPos"), get("micDist"), get("cabOn") };
        if (now == shown && name == irName) return;
        if (! bass && (int) now[1] != (int) shown[1])     // another cabinet: show the page it is on
        {
            const int cab = (int) now[1] - vnd::numStyleCabs;
            page = cab >= 0 ? 0 : 1;
            if (cab >= 0) size = cab % 2;
        }
        shown = now; irName = name;
        usingIR = now[0] > 0.5f && name.isNotEmpty();
        updateKeys();
        for (auto* b : { &load, &previous, &next }) b->setVisible(usingIR);
        repaint();
    }

    void loadFile(const juce::File& file)
    {
        const auto problem = processor.loadUserIR(file);
        if (problem.isNotEmpty())
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "VND AMPS", problem, {}, this);
    }

    void resized() override
    {
        vCabs.setBounds(12, 6, 84, 32); styleCabs.setBounds(98, 6, 104, 32); userIR.setBounds(204, 6, 76, 32);
        for (int i = 0; i < 2; ++i) sizes[i].setBounds(300 + i * 62, 9, 58, 24);
        const int cy = getHeight() / 2 + 34, cx = getWidth() / 2;
        previous.setBounds(cx - 116, cy, 40, 34); load.setBounds(cx - 70, cy, 140, 34); next.setBounds(cx + 76, cy, 40, 34);
        const auto body = getLocalBounds().withTrimmedTop(48).reduced(14, 8);
        cabList = body.withWidth(214);
        micList = body.withLeft(body.getRight() - 122);
        pad = body.withLeft(cabList.getRight() + 12).withRight(micList.getX() - 14);
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(colours::line); g.fillRect(14, 39, getWidth() - 28, 1);
        if (get("cabOn") < 0.5f)
        {
            g.setColour(colours::dim); g.setFont(uiFont(12)); g.drawText("CABINET OFF", getWidth() - 114, 6, 100, 32, juce::Justification::centredRight);
        }
        if (usingIR)
        {
            g.setColour(colours::text); g.setFont(uiFont(22));
            g.drawFittedText(irName, getLocalBounds().withTrimmedTop(getHeight() / 2 - 44).withHeight(56).reduced(24, 0), juce::Justification::centred, 2);
            g.setColour(colours::dim); g.setFont(uiFont(13, false));
            g.drawText("Drop a WAV here, or use the arrows for the next IR in the folder", getLocalBounds().removeFromBottom(54), juce::Justification::centred);
            return;
        }
        const int cab = (int) get("cabType");
        if (bass) list(g, cabList, { "8 x 10", "4 x 10", "1 x 15", "DI (no cabinet)" }, (int) get("b_cab"), 7);
        else list(g, cabList, names[page], page == 1 ? styleRow(cab) : cab < vnd::numStyleCabs ? -1 : (cab - vnd::numStyleCabs) / 2, rows());
        list(g, micList, mics, (int) get("micType"), 7);
        drawPad(g);
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        const bool active = ! usingIR && (cabList.contains(e.getPosition()) || micList.contains(e.getPosition()) || pad.contains(e.getPosition()));
        setMouseCursor(active ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (usingIR) return;
        if (bass && cabList.contains(e.getPosition())) pick("b_cab", 4, (e.y - cabList.getY()) / (cabList.getHeight() / 7));
        else if (cabList.contains(e.getPosition()))
        {
            const int i = (e.y - cabList.getY()) / (cabList.getHeight() / rows());
            if (i >= 0 && i < names[page].size()) set("cabType", page == 1 ? styleIds[(size_t) i] : vnd::numStyleCabs + 2 * i + size);
        }
        else if (micList.contains(e.getPosition())) pick("micType", mics.size(), (e.y - micList.getY()) / (micList.getHeight() / 7));
        else if (pad.contains(e.getPosition()))
        {
            dragging = true;
            for (auto* id : { "micPos", "micDist" }) processor.parameters.getParameter(id)->beginChangeGesture();
            mouseDrag(e);
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        const auto r = travel();
        const auto send = [&](const char* id, float v) { processor.parameters.getParameter(id)->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, v)); };
        send("micDist", ((float) e.x - r.getX()) / r.getWidth());
        send("micPos", (r.getBottom() - (float) e.y) / r.getHeight());
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (! dragging) return;
        dragging = false;
        for (auto* id : { "micPos", "micDist" }) processor.parameters.getParameter(id)->endChangeGesture();
    }

private:
    float get(const char* id) const { return processor.parameters.getRawParameterValue(id)->load(); }

    void set(const char* id, int v)
    {
        auto* p = processor.parameters.getParameter(id);
        p->beginChangeGesture(); p->setValueNotifyingHost(p->convertTo0to1((float) v)); p->endChangeGesture();
    }

    std::vector<int> styleIds;      // the cabinet behind each row of the VND style list
    int styleRow(int cab) const
    {
        const auto at = std::find(styleIds.begin(), styleIds.end(), cab);
        return at == styleIds.end() ? -1 : (int) (at - styleIds.begin());
    }

    int rows() const { return page == 0 ? vnd::speakers::numBrands : 7; }

    void updateKeys()
    {
        vCabs.setToggleState(! usingIR && (bass || page == 0), juce::dontSendNotification);
        styleCabs.setToggleState(! usingIR && page == 1, juce::dontSendNotification);
        userIR.setToggleState(usingIR, juce::dontSendNotification);
        for (int i = 0; i < 2; ++i) { sizes[i].setVisible(! bass && ! usingIR && page == 0); sizes[i].setToggleState(i == size, juce::dontSendNotification); }
    }

    void browse(int newPage) { page = newPage; if (usingIR) set("cabSrc", 0); updateKeys(); repaint(); }

    void chooseSize(int newSize)
    {
        size = newSize;
        if (const int cab = (int) get("cabType") - vnd::numStyleCabs; cab >= 0) set("cabType", vnd::numStyleCabs + (cab & ~1) + size);
        updateKeys();
    }

    void pick(const char* id, int count, int row) { if (row >= 0 && row < count) set(id, row); }

    void chooseFile()
    {
        auto folder = processor.getUserIRFile().getParentDirectory();
        if (processor.getUserIRName().isEmpty() || ! folder.isDirectory()) folder = juce::File::getSpecialLocation(juce::File::userHomeDirectory);
        chooser = std::make_unique<juce::FileChooser>("Choose a cabinet impulse response", folder, "*.wav;*.aif;*.aiff");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [safe = juce::Component::SafePointer<CabScreen>(this)](const juce::FileChooser& fc)
                             { if (safe != nullptr && fc.getResult().existsAsFile()) safe->loadFile(fc.getResult()); });
    }

    void list(juce::Graphics& g, juce::Rectangle<int> r, const juce::StringArray& items, int chosen, int rows) const
    {
        const int h = r.getHeight() / rows;
        for (int i = 0; i < items.size(); ++i)
        {
            const auto row = r.withHeight(h).translated(0, i * h).reduced(0, h > 26 ? 2 : 1);
            if (i == chosen)
            {
                g.setColour(accent.withAlpha(0.20f)); g.fillRoundedRectangle(row.toFloat(), 4);
                g.setColour(accent); g.fillRoundedRectangle(row.toFloat().withWidth(3), 1.5f);
            }
            g.setColour(i == chosen ? colours::text : colours::dim);
            g.setFont(uiFont(13.5f, i == chosen));
            g.drawFittedText(items[i], row.withTrimmedLeft(11).withTrimmedRight(2), juce::Justification::centredLeft, 1, 0.8f);
        }
    }

    float axis() const { return (float) pad.getCentreY() + 14.0f; }
    /** Where the tip of the microphone can go: right is away from the speaker, up is towards the edge of the cone. */
    juce::Rectangle<float> travel() const
    {
        return { (float) pad.getX() + 62.0f, axis() - 88.0f, (float) pad.getWidth() - 140.0f, 88.0f };
    }

    void drawPad(juce::Graphics& g) const
    {
        const float x = (float) pad.getX() + 48, y = axis(), edge = 92;
        const auto outline = juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.reduceClipRegion(pad);

        // Speaker from the side, cut through the middle
        juce::Path board; board.addRectangle(x - 4, y - edge - 38, 6, 28); board.addRectangle(x - 4, y + edge + 10, 6, 28);
        g.setColour(juce::Colour(0xff55534f)); g.fillPath(board);
        for (float side : { -1.0f, 1.0f })
        {
            juce::Path cone;
            cone.startNewSubPath(x - 1, y + side * (edge + 9));
            cone.cubicTo(x + 9, y + side * (edge + 8), x + 9, y + side * (edge - 6), x - 1, y + side * (edge - 6));      // surround
            cone.quadraticTo(x - 17, y + side * 58, x - 30, y + side * 21);
            g.setColour(colours::text.withAlpha(0.8f)); g.strokePath(cone, outline);
            juce::Path basket;
            basket.startNewSubPath(x - 4, y + side * (edge + 10)); basket.lineTo(x - 14, y + side * (edge + 4)); basket.lineTo(x - 36, y + side * 34);
            g.setColour(juce::Colour(0xff55534f)); g.strokePath(basket, outline);
        }
        juce::Path cap; cap.startNewSubPath(x - 30, y - 21); cap.quadraticTo(x - 14, y, x - 30, y + 21);
        g.setColour(accent); g.strokePath(cap, outline);
        g.setColour(juce::Colour(0xff55534f)); g.fillRoundedRectangle(x - 47, y - 34, 13, 68, 2);

        g.setColour(colours::line);
        const float dashes[] { 3, 5 };
        g.drawDashedLine({ x - 14, y, (float) pad.getRight(), y }, dashes, 2, 1);
        g.setColour(colours::dim); g.setFont(uiFont(11, true, 0.05f));
        g.drawText("CENTER", pad.getRight() - 60, (int) y + 5, 60, 14, juce::Justification::centredRight);
        g.drawText("EDGE", pad.getRight() - 60, (int) (y - edge) - 14, 60, 14, juce::Justification::centredRight);

        // Microphone
        const auto r = travel();
        const juce::Point<float> tip { r.getX() + r.getWidth() * get("micDist") / 100.0f, r.getBottom() - r.getHeight() * get("micPos") / 100.0f };
        g.setColour(accent.withAlpha(0.35f)); g.drawLine(x - 24, tip.y, tip.x, tip.y, 1);
        juce::Path body; body.addRoundedRectangle(tip.x + 17, tip.y - 6, 60, 12, 3);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff6f6d69), 0, tip.y - 6, juce::Colour(0xff2d2c2b), 0, tip.y + 6, false)); g.fillPath(body);
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xffc9c5bd), 0, tip.y - 9, juce::Colour(0xff5e5b57), 0, tip.y + 9, false));
        g.fillRoundedRectangle(tip.x, tip.y - 9, 20, 18, 6);
        g.setColour(juce::Colours::black.withAlpha(0.35f)); for (int i = 1; i < 5; ++i) g.drawVerticalLine((int) tip.x + i * 4, tip.y - 7, tip.y + 7);
    }

    VND_AMPSAudioProcessor& processor;
    juce::TextButton vCabs { "V CABS" }, styleCabs { "VND STYLE" }, userIR { "MY IR" }, load { "LOAD IR" }, previous { "<" }, next { ">" };
    juce::TextButton sizes[2] { juce::TextButton("2x12"), juce::TextButton("4x12") };
    juce::StringArray names[2], mics;     // V cabinets by brand, VND style
    int page = 0, size = 1;
    bool bass = false;
    juce::Rectangle<int> cabList, micList, pad;
    std::unique_ptr<juce::FileChooser> chooser;
    std::array<float, 6> shown { -1, -1, -1, -1, -1, -1 };
    juce::String irName;
    bool usingIR = false, dragging = false;
};

/** Large tuner over the amp. Click it to close. */
class TunerScreen : public juce::Component
{
public:
    TunerScreen() { setMouseCursor(juce::MouseCursor::PointingHandCursor); }

    std::function<void()> onClose;

    void show(double hz)
    {
        if (hz > 0)
        {
            const double semitone = 69 + 12 * std::log2(hz / 440.0);
            const int nearest = juce::roundToInt(semitone);
            const double off = 100 * (semitone - nearest);
            cents = nearest == note && silent < 6 ? cents + 0.4 * (off - cents) : off;
            note = nearest; frequency = hz; silent = 0;
        }
        else if (++silent == 24) note = -1;
        repaint();
    }

    void mouseUp(const juce::MouseEvent&) override { if (onClose != nullptr) onClose(); }

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced(1);
        g.setColour(juce::Colour(0xf00c0c0d)); g.fillRoundedRectangle(r, 12);
        g.setColour(juce::Colour(0xff45433f)); g.drawRoundedRectangle(r, 12, 1.2f);
        const float cx = r.getCentreX(), y = 168, half = 230;
        const bool ready = note >= 0, inTune = ready && std::abs(cents) < 3;
        const auto colour = inTune ? colours::green : std::abs(cents) < 15 ? colours::amber : colours::red;

        for (int i = -10; i <= 10; ++i)
        {
            const float x = cx + half * (float) i / 10.0f, h = i == 0 ? 20.0f : i % 5 == 0 ? 13.0f : 7.0f;
            g.setColour(i == 0 ? (inTune ? colours::green : colours::text) : colours::dim.withAlpha(0.6f));
            g.fillRect(x - 0.8f, y - h, 1.6f, 2 * h);
        }
        if (ready)
        {
            drawLamp(g, { cx + half * (float) juce::jlimit(-1.0, 1.0, cents / 50.0), y }, 7, colour.withAlpha(silent > 6 ? 0.4f : 1.0f));
            static const char* const names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            g.setColour(inTune ? colours::green : colours::text); g.setFont(uiFont(92));
            g.drawText(juce::String(names[note % 12]) + juce::String(note / 12 - 1), getLocalBounds().withTrimmedTop(22).withHeight(108), juce::Justification::centred);
        }
        else
        {
            g.setColour(colours::dim); g.setFont(uiFont(24, false));
            g.drawText("Play one string", getLocalBounds().withTrimmedTop(22).withHeight(108), juce::Justification::centred);
        }
        g.setFont(uiFont(14)); g.setColour(colours::dim);
        const auto foot = getLocalBounds().removeFromBottom(40).reduced(24, 0);
        g.drawText("SOUND MUTED  -  CLICK TO CLOSE", foot, juce::Justification::centredLeft);
        if (ready)
            g.drawText((cents >= 0 ? "+" : "") + juce::String(cents, 1) + " cents    " + juce::String(frequency, 1) + " Hz", foot, juce::Justification::centredRight);
    }

private:
    int note = -1, silent = 0;
    double cents = 0, frequency = 0;
};
