#pragma once

#include "Controls.h"
#include "../dsp/Cabinet.h"

/** The Cab / IR tab of the guitar side: the cabinet in the colours of its amp, two microphones
    that are dragged over the speakers, their channels left and right, and the cabinet's own bar. */
class CabView : public juce::Component
{
public:
    static constexpr int width = 1410, height = 780;

    explicit CabView(VND_AMPSAudioProcessor& p) : processor(p)
    {
        setInterceptsMouseClicks(true, true);
        static const char* const names[] { "vender", "smoking", "varshal", "magma", "v65", "waters" };
        for (int i = 0; i < 6; ++i)
        {
            int size = 0;
            if (const char* data = BinaryData::getNamedResource(("cab_" + juce::String(names[i]) + "_jpg").toRawUTF8(), size))
                art[i] = juce::ImageCache::getFromMemory(data, size);
        }

        strips[0].colour = juce::Colour(0xfff0a040);
        strips[1].colour = juce::Colour(0xff6fb6ff);
        for (int m = 0; m < 2; ++m)
        {
            auto& s = strips[m];
            const juce::String id = "mic" + juce::String(m + 1);
            const int x = m == 0 ? 20 : 1170;
            fill(s.type, id + "Type");
            s.type.setBounds(x + 28, 140, 164, 30);
            dial(s.level, id + "Level", { x + 36, 186, 56, 56 }, s.colour);
            dial(s.pan, id + "Pan", { x + 124, 186, 56, 56 }, s.colour);
            dial(s.distance, m == 0 ? "micDist" : "mic2Dist", { x + 80, 308, 56, 56 }, s.colour);
            dial(s.room, id + "Room", { x + 80, 456, 54, 54 }, s.colour);
            toggle(s.roomOn, id + "RoomOn", "ON", { x + 142, 426, 46, 24 });
            toggle(s.flip, id + "Phase", juce::String::fromUTF8("PHASE \xc3\x98"), { x + 68, 536, 84, 28 });
        }

        for (auto* b : { &builtIn, &myIR, &size212, &size412, &load, &previous, &next }) addAndMakeVisible(b);
        builtIn.onClick = [this] { set("cabSrc", 0); };
        myIR.onClick = [this] { if (processor.getUserIRName().isEmpty()) chooseFile(); else set("cabSrc", 1); };
        load.onClick = [this] { chooseFile(); };
        previous.onClick = [this] { processor.stepUserIR(-1); };
        next.onClick = [this] { processor.stepUserIR(1); };
        builtIn.setBounds(36, keyTop, 104, 40); myIR.setBounds(136, keyTop, 98, 40);
        previous.setBounds(590, 520, 40, 32); load.setBounds(636, 520, 140, 32); next.setBounds(782, 520, 40, 32);

        const auto all = processor.parameters.getParameter("cabType")->getAllValueStrings();
        cabinet.addSectionHeading("V CABS");
        for (int i = 0; i < vnd::speakers::numBrands; ++i)
            cabinet.addItem(all[vnd::numStyleCabs + 2 * i].fromFirstOccurrenceOf(" ", false, false), 100 + i);
        cabinet.addSectionHeading("VND STYLE");
        for (int i = 0; i < vnd::numStyleCabs; ++i)
            if (! all[i].startsWith("Bass")) cabinet.addItem(all[i], 1 + i);
        cabinet.onChange = [this]
        {
            const int chosen = cabinet.getSelectedId();
            if (chosen >= 100) set("cabType", vnd::numStyleCabs + 2 * (chosen - 100) + size);
            else if (chosen > 0) set("cabType", chosen - 1);
        };
        cabinet.setBounds(258, console::middle - 14, 176, 28);
        addAndMakeVisible(cabinet);
        size212.onClick = [this] { chooseSize(0); };
        size412.onClick = [this] { chooseSize(1); };
        size212.setBounds(460, keyTop, 64, 40); size412.setBounds(520, keyTop, 64, 40);

        const auto small = [this](PhotoKnob*& knob, const char* id, int x) { dial(knob, id, {}, amber); knob->useOnConsole({ x, console::middle }, 15); };
        small(lowCut, "loCut", 640);
        small(highCut, "hiCut", 716);
        small(spread, "width", 792);
        fill(roomType, "micRoomType");
        roomType.setBounds(846, console::middle - 14, 140, 28);
        toggle(cabOn, "cabOn", "ON", { 1008, keyTop, 56, 40 });
        dial(output, "output", {}, amber);
        output->useAsFader(console::fader);
        for (auto* c : std::initializer_list<juce::Component*> { &builtIn, &myIR, &size212, &size412, &cabOn, &cabinet, &roomType }) c->getProperties().set("console", true);
        refresh();
    }

    std::function<void(PhotoKnob&)> onAttention;
    const float* level = nullptr;          // of the output, for the lights over the fader

    /** Called for every frame: follows the host, the presets and the knobs. */
    void refresh()
    {
        std::vector<float> now;
        for (const char* id : { "cabSrc", "cabType", "cabOn", "model", "mic1Type", "mic2Type", "micPos", "micDist", "mic2Pos", "mic2Dist",
                                "mic1Level", "mic2Level", "mic1Pan", "mic2Pan", "mic1RoomOn", "mic2RoomOn", "mic1Room", "mic2Room", "loCut", "hiCut", "width", "output" })
            now.push_back(get(id));
        for (int m = 0; m < 2; ++m) now.push_back(processor.getMicAngle(m));
        const auto name = processor.getUserIRName();
        if (now == shown && name == irName) return;
        shown = now; irName = name;

        usingIR = get("cabSrc") > 0.5f && name.isNotEmpty();
        const int cab = (int) get("cabType"), branded = cab - vnd::numStyleCabs;
        if (branded >= 0) size = branded % 2;
        cabinet.setSelectedId(branded >= 0 ? 100 + branded / 2 : 1 + cab, juce::dontSendNotification);
        builtIn.setToggleState(! usingIR, juce::dontSendNotification);
        myIR.setToggleState(usingIR, juce::dontSendNotification);
        size212.setToggleState(branded >= 0 && size == 0, juce::dontSendNotification);
        size412.setToggleState(branded >= 0 && size == 1, juce::dontSendNotification);
        for (auto* b : { &size212, &size412 }) b->setEnabled(! usingIR && branded >= 0);
        cabinet.setEnabled(! usingIR);
        roomType.setEnabled(! usingIR);
        for (auto* c : { &load, &previous, &next }) c->setVisible(usingIR);
        for (int m = 0; m < 2; ++m)
        {
            auto& s = strips[m];
            const bool there = ! usingIR && (m == 0 || get("mic2Type") > 0.5f);
            s.type.setEnabled(! usingIR);
            for (auto* c : std::initializer_list<juce::Component*> { s.level, s.pan, s.distance, s.roomOn.get(), s.flip.get() })
                if (c->isEnabled() != there) { c->setEnabled(there); c->repaint(); }
            const bool sends = there && get(m == 0 ? "mic1RoomOn" : "mic2RoomOn") > 0.5f;
            if (s.room->isEnabled() != sends) { s.room->setEnabled(sends); s.room->repaint(); }
        }
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const auto box = juce::Rectangle<float>(262, 92, 886, 484);
        const int look = style();
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillRoundedRectangle(box.translated(0, 10).expanded(4), 26);
        {
            const juce::Graphics::ScopedSaveState state(g);
            juce::Path edge; edge.addRoundedRectangle(box, 22);
            g.reduceClipRegion(edge);
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.drawImage(art[look], box);
            if (get("cabOn") < 0.5f || usingIR) { g.setColour(juce::Colours::black.withAlpha(0.7f)); g.fillRect(box.reduced(40)); }
        }

        if (usingIR)
        {
            g.setColour(colours::text); g.setFont(uiFont(26));
            g.drawFittedText(irName, 340, 280, 730, 70, juce::Justification::centred, 2);
            g.setColour(colours::dim); g.setFont(uiFont(14, false));
            g.drawText("Drop a WAV here, or use the arrows for the next IR in the folder", 340, 360, 730, 24, juce::Justification::centred);
        }
        else
            for (int m = 1; m >= 0; --m) drawMic(g, m);

        for (int m = 0; m < 2; ++m) drawStrip(g, m);

        console::drawBar(g, { 242, 448, 596, 834, 1000, console::outputSeam });
        for (const auto& [text, x] : { std::pair { "source", 136 }, { "cabinet", 346 }, { "size", 522 }, { "low cut", 640 }, { "high cut", 716 }, { "width", 792 },
                                       { "room", 916 }, { "cab", 1036 }, { "output", console::fader.getCentreX() } })
            console::label(g, text, (float) x);
        console::drawLights(g, console::ladder, level != nullptr ? *level : 0.0f, 28);
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        setMouseCursor(micAt(e.position) >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        dragged = micAt(e.position);
        if (dragged < 0) return;
        grab = head(dragged) - e.position;
        angleBefore = processor.getMicAngle(dragged);
        processor.parameters.getParameter(dragged == 0 ? "micPos" : "mic2Pos")->beginChangeGesture();
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragged < 0) return;
        const auto off = e.position + grab - speaker(dragged);
        const float far = off.getDistanceFromOrigin();
        if (far > 2.0f) processor.setMicAngle(dragged, std::atan2(off.y, off.x));
        auto* p = processor.parameters.getParameter(dragged == 0 ? "micPos" : "mic2Pos");
        p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, far / reach));
        refresh();
        repaint();
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (dragged < 0) return;
        processor.parameters.getParameter(dragged == 0 ? "micPos" : "mic2Pos")->endChangeGesture();
        if (std::abs(processor.getMicAngle(dragged) - angleBefore) > 0.0f)      // the project has something new to save
            processor.updateHostDisplay(juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
        dragged = -1;
    }

    /** Where the head of a microphone is drawn (0 or 1). */
    juce::Point<float> head(int m) const
    {
        const float angle = processor.getMicAngle(m);
        return speaker(m) + juce::Point<float>(std::cos(angle), std::sin(angle)) * (reach * get(m == 0 ? "micPos" : "mic2Pos") / 100.0f);
    }

private:
    static constexpr int keyTop = console::middle - 20;
    static constexpr float reach = 150.0f;        // from the middle of the speaker to its edge

    struct Strip
    {
        juce::Colour colour;
        juce::ComboBox type;
        PhotoKnob *level = nullptr, *pan = nullptr, *distance = nullptr, *room = nullptr;
        std::unique_ptr<juce::TextButton> roomOn = std::make_unique<juce::TextButton>(), flip = std::make_unique<juce::TextButton>();
    };

    static juce::Point<float> speaker(int m) { return { m == 0 ? 515.6f : 894.4f, 334.0f }; }

    float get(const char* id) const { return processor.parameters.getRawParameterValue(id)->load(); }

    void set(const char* id, int v)
    {
        auto* p = processor.parameters.getParameter(id);
        p->beginChangeGesture(); p->setValueNotifyingHost(p->convertTo0to1((float) v)); p->endChangeGesture();
    }

    void fill(juce::ComboBox& box, const juce::String& id)
    {
        box.addItemList(processor.parameters.getParameter(id)->getAllValueStrings(), 1);
        comboLinks.add(new APVTS::ComboBoxAttachment(processor.parameters, id, box));
        addAndMakeVisible(box);
    }

    void dial(PhotoKnob*& knob, const juce::String& id, juce::Rectangle<int> bounds, const juce::Colour& ring)
    {
        knob = knobs.add(new PhotoKnob(processor.parameters, id, 0, 0, 0, 0.31));
        knob->useAsDial(bounds, &ring);
        knob->onAttention = [this](PhotoKnob& k) { if (onAttention != nullptr) onAttention(k); };
        addAndMakeVisible(knob);
    }

    void toggle(std::unique_ptr<juce::TextButton>& button, const juce::String& id, const juce::String& text, juce::Rectangle<int> bounds)
    {
        button->setButtonText(text);
        button->setClickingTogglesState(true);
        button->setBounds(bounds);
        buttonLinks.add(new APVTS::ButtonAttachment(processor.parameters, id, *button));
        addAndMakeVisible(*button);
    }

    void toggle(juce::TextButton& button, const juce::String& id, const juce::String& text, juce::Rectangle<int> bounds)
    {
        button.setButtonText(text);
        button.setClickingTogglesState(true);
        button.setBounds(bounds);
        buttonLinks.add(new APVTS::ButtonAttachment(processor.parameters, id, button));
        addAndMakeVisible(button);
    }

    void chooseSize(int newSize)
    {
        size = newSize;
        if (const int cab = (int) get("cabType") - vnd::numStyleCabs; cab >= 0) set("cabType", vnd::numStyleCabs + (cab & ~1) + size);
    }

    void chooseFile()
    {
        auto folder = processor.getUserIRFile().getParentDirectory();
        if (processor.getUserIRName().isEmpty() || ! folder.isDirectory()) folder = juce::File::getSpecialLocation(juce::File::userHomeDirectory);
        chooser = std::make_unique<juce::FileChooser>("Choose a cabinet impulse response", folder, "*.wav;*.aif;*.aiff");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [safe = juce::Component::SafePointer<CabView>(this)](const juce::FileChooser& fc)
                             {
                                 if (safe == nullptr || ! fc.getResult().existsAsFile()) return;
                                 const auto problem = safe->processor.loadUserIR(fc.getResult());
                                 if (problem.isNotEmpty())
                                     juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "VND AMPS", problem, {}, safe.getComponent());
                             });
    }

    /** Which of the six cabinet pictures goes with the amp. */
    int style() const
    {
        const int model = vnd::livingModel((int) get("model"));
        return model == vnd::noSmoking ? 1 : model == vnd::varshal ? 2 : model == vnd::magma ? 3 : model == vnd::v65 ? 4 : model == vnd::voldano ? 5 : 0;
    }

    int micAt(juce::Point<float> at) const
    {
        if (usingIR) return -1;
        for (int m = 0; m < 2; ++m)
            if ((m == 0 || get("mic2Type") > 0.5f) && at.getDistanceFrom(head(m).translated(0, 40)) < 62.0f) return m;
        return -1;
    }

    void drawMic(juce::Graphics& g, int m)
    {
        const int type = m == 0 ? (int) get("mic1Type") : (int) get("mic2Type") - 1;
        if (type < 0) return;
#include "MicPaths.inc"
        const auto at = head(m);
        const bool big = type == 3 || type >= 5;
        // Further from the cloth it looks a little smaller
        const float scale = (big ? 0.66f : 0.84f) * (1.08f - 0.22f * get(m == 0 ? "micDist" : "mic2Dist") / 100.0f);
        auto path = juce::Drawable::parseSVGPath(micDrawings[juce::jlimit(0, 6, type)]);
        path.applyTransform(juce::AffineTransform::scale(scale).translated(at));
        const juce::PathStrokeType outer(5.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), inner(2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour(juce::Colours::black.withAlpha(0.6f)); g.strokePath(path, outer);
        g.setColour(strips[m].colour); g.strokePath(path, inner);
        g.drawEllipse(juce::Rectangle<float>(80, 80).withCentre(at), 1.2f);
    }

    void drawStrip(juce::Graphics& g, int m)
    {
        const auto& s = strips[m];
        const int x = m == 0 ? 20 : 1170;
        const auto r = juce::Rectangle<float>((float) x, 92, 220, 484);
        g.setColour(juce::Colour(0xd0101012)); g.fillRoundedRectangle(r, 8);
        g.setColour(juce::Colours::white.withAlpha(0.12f));
        g.fillRect(x + 20, 296, 180, 1); g.fillRect(x + 20, 414, 180, 1);
        g.setColour(s.colour); g.fillEllipse((float) x + 32, 115, 10, 10);
        g.setColour(colours::dim); g.setFont(uiFont(11.5f, true, 0.14f));
        g.drawText("MIC " + juce::String(m + 1), x + 50, 112, 90, 16, juce::Justification::centredLeft);
        g.drawText("ROOM SEND", x + 30, 430, 108, 16, juce::Justification::centredLeft);

        const auto value = [&g](const juce::String& big, const char* small, int cx, int y)
        {
            g.setColour(colours::text); g.setFont(uiFont(13)); g.drawText(big, cx - 50, y, 100, 16, juce::Justification::centred);
            g.setColour(colours::dim); g.setFont(uiFont(10, true, 0.1f)); g.drawText(small, cx - 50, y + 17, 100, 14, juce::Justification::centred);
        };
        const auto db = [](float v) { return (v > 0.05f ? "+" : "") + juce::String(v, 1) + " dB"; };
        const float pan = get(m == 0 ? "mic1Pan" : "mic2Pan");
        value(db(get(m == 0 ? "mic1Level" : "mic2Level")), "MIC LEVEL", x + 64, 248);
        value(std::abs(pan) < 0.5f ? juce::String("C") : (pan < 0 ? "L " : "R ") + juce::String(juce::roundToInt(std::abs(pan))), "PAN", x + 152, 248);
        value(juce::String(juce::roundToInt(get(m == 0 ? "micDist" : "mic2Dist"))) + " %", "DISTANCE", x + 108, 370);
        g.setColour(colours::text.withAlpha(get(m == 0 ? "mic1RoomOn" : "mic2RoomOn") > 0.5f ? 1.0f : 0.4f)); g.setFont(uiFont(13));
        g.drawText(db(get(m == 0 ? "mic1Room" : "mic2Room")), x + 58, 514, 100, 16, juce::Justification::centred);
    }

    VND_AMPSAudioProcessor& processor;
    const juce::Colour amber { 0xfff0a040 };
    Strip strips[2];
    juce::Image art[6];
    juce::OwnedArray<PhotoKnob> knobs;
    juce::OwnedArray<APVTS::ComboBoxAttachment> comboLinks;
    juce::OwnedArray<APVTS::ButtonAttachment> buttonLinks;
    juce::TextButton builtIn { "Built-in" }, myIR { "My IR..." }, size212 { "2x12" }, size412 { "4x12" }, load { "LOAD IR..." }, previous { "<" }, next { ">" }, cabOn;
    juce::ComboBox cabinet, roomType;
    PhotoKnob *lowCut = nullptr, *highCut = nullptr, *spread = nullptr, *output = nullptr;
    std::unique_ptr<juce::FileChooser> chooser;
    std::vector<float> shown;
    juce::String irName;
    juce::Point<float> grab;
    float angleBefore = 0;
    bool usingIR = false;
    int size = 0, dragged = -1;
};
