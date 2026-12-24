#include "PluginEditor.h"

namespace
{
constexpr int toolTop = MainPanel::barHeight + stage::height, toolKnobSize = 66;
constexpr double pedalX[] { -4.35, -1.45, 1.45, 4.35 }, turnSeconds = 0.85;

const juce::Rectangle<int> inMeter { 88, toolTop + 34, 7, 54 }, outMeter { 1315, toolTop + 34, 7, 54 }, palmMeter { 531, toolTop + 34, 7, 54 },
                           pitchValue { 915, toolTop + 38, 58, 32 };

/** Cuts one photographed knob out, with soft edges, so the toolbar can use it. */
juce::Image cutOut(const juce::Image& photo, juce::Rectangle<float> area)
{
    const float scale = (float) photo.getWidth() / (float) stage::width;
    const auto source = (area * scale).toNearestInt();
    juce::Image result(juce::Image::ARGB, source.getWidth(), source.getHeight(), true);
    const float c = (float) source.getWidth() * 0.5f;
    for (int y = 0; y < result.getHeight(); ++y)
        for (int x = 0; x < result.getWidth(); ++x)
        {
            const float d = std::hypot((float) x - c + 0.5f, (float) y - c + 0.5f) / c;
            result.setPixelAt(x, y, photo.getPixelAt(source.getX() + x, source.getY() + y).withAlpha(juce::jlimit(0.0f, 1.0f, (1.0f - d) / 0.14f)));
        }
    return result;
}
}

MainPanel::MainPanel(VND_AMPSAudioProcessor& p)
    : processor(p), cabScreen(p), gateLink(p.parameters, "gateOn", gateOn), palmLink(p.parameters, "palmOn", palmOn),
      valveLink(p.parameters, "valveOn", valveOn),
      screenRefresh(this, [this](double now) { animate(now); })
{
    setLookAndFeel(&look);
    setOpaque(true);
    setSize(designWidth, designHeight);

    const juce::Rectangle<int> stageArea { listWidth, barHeight, stage::width, stage::height };
    picture.setBounds(stageArea);
    addAndMakeVisible(picture);
    for (auto& page : pages) { page.setBounds(stageArea); addChildComponent(page); }
    pages[view].setVisible(true);

    ampList.setBounds(0, barHeight, listWidth, stage::height);
    ampList.onChoose = [this](int m) { chooseAmp(m); };
    addAndMakeVisible(ampList);

    // Front
    const char* const front[] { "gain", "tight", "bass", "mid", "treble", "presence", "depth", "master" };
    for (int i = 0; i < 8; ++i) addKnob(pages[stage::front], front[i], (i - 3.5) * 1.10 - 0.12, -1.10, 1.64, 0.31);

    // Back
    micPos = &addKnob(pages[stage::back], "micPos", 2.72, 1.42, 1.60, 0.31);
    micDist = &addKnob(pages[stage::back], "micDist", 4.42, 1.42, 1.60, 0.31);
    addKnob(pages[stage::back], "loCut", 2.72, 0.10, 1.60, 0.31);
    addKnob(pages[stage::back], "hiCut", 4.42, 0.10, 1.60, 0.31);
    addKnob(pages[stage::back], "width", 2.72, -1.22, 1.60, 0.31);
    const auto cabLamp = stage::project(4.42, -1.22, 1.70);
    pages[stage::back].addAndMakeVisible(switches.add(new PhotoSwitch(p.parameters, "cabOn", stage::project(4.42, -1.22, 1.65, 0.28, 0.28), cabLamp, 9.0f, colours::red)));
    cabScreen.setBounds(stage::project(-1.86, 0.0, 1.62, 3.34, 1.80).toNearestInt());
    pages[stage::back].addAndMakeVisible(cabScreen);

    // Pedals
    struct PedalKnob { const char* id; int pedal; double x, y; };
    for (const auto& k : { PedalKnob { "compAmt", 0, -.56, 1.45 }, { "compAtk", 0, .56, 1.45 }, { "compLvl", 0, 0, .26 },
                           PedalKnob { "odDrive", 1, -.56, 1.45 }, { "odTone", 1, .56, 1.45 }, { "odLevel", 1, 0, .26 },
                           PedalKnob { "distDrive", 2, -.56, 1.45 }, { "distTone", 2, .56, 1.45 }, { "distMid", 2, -.56, .26 }, { "distLevel", 2, .56, .26 },
                           PedalKnob { "roomMix", 3, -.56, 1.30 }, { "roomDecay", 3, .56, 1.30 } })
        addKnob(pages[stage::pedals], k.id, pedalX[k.pedal] + k.x, k.y - 0.10, 0.64, k.pedal == 3 ? 0.31 : 0.27);
    const char* const pedalIDs[] { "compOn", "odOn", "distOn", "roomOn" };
    for (int i = 0; i < 4; ++i)
        pages[stage::pedals].addAndMakeVisible(switches.add(new PhotoSwitch(p.parameters, pedalIDs[i],
            stage::project(pedalX[i], -1.72, 0.75, 0.34, 0.34), stage::project(pedalX[i] + 0.84, -1.72, 0.70), 6.0f, colours::red)));
    addCombo(pages[stage::pedals], "distType", stage::project(pedalX[2], -0.78, 0.65, 0.85, 0.14).toNearestInt(), true);
    addCombo(pages[stage::pedals], "roomType", stage::project(pedalX[3], 0.10, 0.65, 0.85, 0.14).toNearestInt(), true);

    // Top bar
    const auto names = VND_AMPSAudioProcessor::getPresetNames();
    const int firstNew = names.indexOf("Clean - Crystal");
    const auto add = [&](int index) { presets.addItem(names[index], index + 1); presetOrder.push_back(index); };
    add(0);
    presets.addSectionHeading("V AMPS");
    for (int i = firstNew; i < names.size(); ++i) add(i);
    presets.addSectionHeading("VND STYLE");
    for (int i = 1; i < firstNew; ++i) add(i);
    presets.setTextWhenNothingSelected("Presets");
    presets.onChange = [this] { processor.applyPreset(presets.getSelectedId() - 1); };
    presets.setBounds(48, 12, 270, 30);
    previousPreset.setBounds(14, 12, 30, 30); nextPreset.setBounds(322, 12, 30, 30);
    previousPreset.onClick = [this] { stepPreset(-1); };
    nextPreset.onClick = [this] { stepPreset(1); };
    for (auto* c : std::initializer_list<juce::Component*> { &presets, &previousPreset, &nextPreset }) addAndMakeVisible(c);
    const char* const viewNames[] { "AMP", "CAB / IR" };
    for (int i = 0, x = stageArea.getCentreX() - 103; i < 2; ++i, x += 106)
    {
        auto* b = viewTabs.add(new juce::TextButton(viewNames[i]));
        b->setBounds(x, 12, 100, 30);
        b->onClick = [this, i] { turnTo(i); };
        addAndMakeVisible(b);
    }
    viewTabs[0]->setToggleState(true, juce::dontSendNotification);
    turnLeft.setBounds(stageArea.getX() + 12, barHeight + 290, 44, 44);
    turnRight.setBounds(stageArea.getRight() - 56, barHeight + 290, 44, 44);
    // The arrows turn the amp around; the pedals have a button of their own below it
    for (auto* b : { &turnLeft, &turnRight }) { b->onClick = [this] { turnTo(view == stage::front ? stage::back : stage::front); }; addAndMakeVisible(b); }
    pedalsKey.setBounds(juce::Rectangle<int>(178, 34).withCentre({ stageArea.getCentreX(), stageArea.getBottom() - 25 }));
    pedalsKey.onClick = [this] { turnTo(view == stage::pedals ? stage::front : stage::pedals); };
    addAndMakeVisible(pedalsKey);

    // Only there when a newer version is out
    updateKey.setBounds(designWidth - 304, 12, 290, 30);
    updateKey.onClick = [this] { processor.updater->install(); };
    addChildComponent(updateKey);
    processor.updater->check();

    // Toolbar
    {
        stage::Pictures photos;
        toolKnob = cutOut(photos.get("back5"), micPos->photoArea());
    }
    addToolKnob("inGain", "INPUT", 16);
    addCombo(*this, "inMode", { 14, toolTop + 7, 104, 19 }, false);
    gateOn.setBounds(142, toolTop + 6, 130, 20);
    addToolKnob("gateThr", "THRESHOLD", 146); addToolKnob("gateRel", "RELEASE", 222);
    palmOn.setBounds(317, toolTop + 6, 130, 20);
    addToolKnob("palmAmt", "AMOUNT", 319); addToolKnob("palmSens", "SENSE", 389); addToolKnob("palmFreq", "FREQ", 459);
    valveOn.setBounds(576, toolTop + 6, 150, 20);
    const auto valves = processor.parameters.getParameter("valve")->getAllValueStrings();
    for (int i = 0; i < valves.size(); ++i)
    {
        auto* b = valveKeys.add(new juce::TextButton(valves[i].toUpperCase()));
        b->setBounds(576 + i * 75, toolTop + 38, 70, 32);
        b->onClick = [this, i] { choose("valve", (float) i); if (! valveOn.getToggleState()) choose("valveOn", 1); };
        addAndMakeVisible(b);
    }
    toolTitles.push_back({ "PITCH", { 875, toolTop + 6, 138, 20 } });
    toolLabels.push_back({ "SEMITONES", { 875, toolTop + 84, 138, 16 } });
    pitchDown.setBounds(879, toolTop + 38, 32, 32); pitchUp.setBounds(977, toolTop + 38, 32, 32);
    const auto step = [this](int by) { choose("pitch", juce::jlimit(-4.0f, 4.0f, processor.parameters.getRawParameterValue("pitch")->load() + (float) by)); };
    pitchDown.onClick = [step] { step(-1); };
    pitchUp.onClick = [step] { step(1); };
    toolTitles.push_back({ "TUNER", { 1022, toolTop + 6, 96, 20 } });
    toolLabels.push_back({ "MUTES SOUND", { 1012, toolTop + 84, 116, 16 } });
    tunerKey.setBounds(1028, toolTop + 38, 84, 32);
    tunerKey.onClick = [this] { showTuner(! processor.tunerOn); };
    toolTitles.push_back({ "QUALITY", { 1150, toolTop + 6, 110, 20 } });
    toolLabels.push_back({ "OVERSAMPLING", { 1145, toolTop + 84, 120, 16 } });
    for (int i = 0; i < 2; ++i)
    {
        auto* b = qualityKeys.add(new juce::TextButton(i == 0 ? "x4" : "x8"));
        b->setBounds(1155 + i * 51, toolTop + 38, 48, 32);
        b->onClick = [this, i] { choose("quality", (float) i); };
        addAndMakeVisible(b);
    }
    addToolKnob("output", "OUTPUT", 1328);
    dividers = { 128, 302, 552, 876, 1012, 1128, 1282 };
    for (auto* c : std::initializer_list<juce::Component*> { &gateOn, &palmOn, &valveOn, &pitchDown, &pitchUp, &tunerKey }) addAndMakeVisible(c);

    tunerScreen.setBounds(juce::Rectangle<int>(620, 250).withCentre(stageArea.getCentre()));
    tunerScreen.onClose = [this] { showTuner(false); };
    addChildComponent(tunerScreen);
    addChildComponent(tag);

    animate(-1);
}

MainPanel::~MainPanel()
{
    processor.tunerOn = false;       // never leave the sound muted behind a closed window
    setLookAndFeel(nullptr);
}

PhotoKnob& MainPanel::addKnob(juce::Component& parent, const char* id, double x, double y, double z, double r)
{
    auto* k = knobs.add(new PhotoKnob(processor.parameters, id, x, y, z, r));
    k->onAttention = [this](PhotoKnob& knob) { tag.follow(knob); };
    parent.addAndMakeVisible(k);
    return *k;
}

PhotoKnob& MainPanel::addToolKnob(const char* id, const juce::String& name, int x)
{
    auto& k = addKnob(*this, id, 2.72, 1.42, 1.60, 0.31);
    k.useAsSticker(toolKnob, { x, toolTop + 25, toolKnobSize, toolKnobSize });
    toolLabels.push_back({ name, { x - 12, toolTop + 88, toolKnobSize + 24, 16 } });
    return k;
}

juce::ComboBox& MainPanel::addCombo(juce::Component& parent, const char* id, juce::Rectangle<int> bounds, bool onPicture)
{
    auto* box = combos.add(new juce::ComboBox());
    if (onPicture) { box->getProperties().set("display", true); box->setJustificationType(juce::Justification::centred); }
    box->addItemList(processor.parameters.getParameter(id)->getAllValueStrings(), 1);
    comboLinks.add(new APVTS::ComboBoxAttachment(processor.parameters, id, *box));
    box->setBounds(bounds);
    parent.addAndMakeVisible(box);
    return *box;
}

void MainPanel::choose(const char* id, float plainValue)
{
    auto* p = processor.parameters.getParameter(id);
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1(plainValue));
    p->endChangeGesture();
}

void MainPanel::stepPreset(int by)
{
    const int n = (int) presetOrder.size();
    const auto at = std::find(presetOrder.begin(), presetOrder.end(), processor.currentPreset.load());
    const int now = at == presetOrder.end() ? 0 : (int) (at - presetOrder.begin());
    processor.applyPreset(presetOrder[(size_t) ((now + by + n) % n)]);
}

/** The matching cabinet comes along, unless the player has picked another one. */
void MainPanel::chooseAmp(int newModel)
{
    const int cab = (int) processor.parameters.getRawParameterValue("cabType")->load();
    if (cab == vnd::matchingCab(model) && newModel != model) choose("cabType", (float) vnd::matchingCab(newModel));
    if (newModel != model) processor.currentPreset = -1;      // no longer the sound of that preset
    choose("model", (float) newModel);
}

void MainPanel::turnTo(int target)
{
    if (travel < 1) { queued = target; return; }
    if (target == view) return;
    showTuner(false);
    from = view;
    view = target;
    direction = (view - from + 3) % 3 == 1 ? 1 : -1;
    travel = 0;
    for (int i = 0; i < viewTabs.size(); ++i) viewTabs[i]->setToggleState(i == view, juce::dontSendNotification);
    turnLeft.setVisible(view != stage::pedals); turnRight.setVisible(view != stage::pedals);
}

void MainPanel::showTuner(bool on)
{
    processor.tunerOn = on;
    tunerScreen.setVisible(on);
    tunerKey.setToggleState(on, juce::dontSendNotification);
}

bool MainPanel::isInterestedInFileDrag(const juce::StringArray& files)
{
    return files.size() == 1 && juce::File(files[0]).hasFileExtension("wav;aif;aiff");
}

void MainPanel::filesDropped(const juce::StringArray& files, int, int)
{
    cabScreen.loadFile(juce::File(files[0]));
    turnTo(stage::back);
}

void MainPanel::animate(double now)
{
    const double elapsed = lastTime < 0 ? 0 : juce::jlimit(0.0, 0.1, now - lastTime);
    lastTime = now;

    if (travel < 1)
    {
        travel = juce::jmin(1.0, travel + elapsed / turnSeconds);
        const double eased = travel * travel * travel * (travel * (6 * travel - 15) + 10);
        picture.setPosition(travel < 1 ? from + direction * eased : (double) view);
        for (int i = 0; i < stage::numViews; ++i)
        {
            const float alpha = travel >= 1 ? (i == view ? 1.0f : 0.0f)
                              : i == from ? juce::jmax(0.0f, 1.0f - (float) travel * 8) : i == view ? juce::jmax(0.0f, (float) travel * 8 - 7) : 0.0f;
            pages[i].setAlpha(alpha);
            pages[i].setVisible(alpha > 0);
        }
        if (travel >= 1 && queued >= 0) { const int next = queued; queued = -1; turnTo(next); }
    }

    const auto get = [this](const char* id) { return processor.parameters.getRawParameterValue(id)->load(); };
    if (const int m = (int) get("model"); m != model)
    {
        picture.setModel(m, model >= 0);
        model = m;
        look.accent = cabScreen.accent = ampColour(model);
        ampList.setModel(model);
        repaint();
    }
    picture.advance(elapsed, travel < 1);

    // The rest does not need every refresh of the screen
    if (frameCount++ % 2 != 0) return;
    cabScreen.refresh();
    showUpdate();
    for (auto* k : { micPos, micDist }) if (k->isEnabled() == cabScreen.isUsingIR()) { k->setEnabled(! cabScreen.isUsingIR()); k->repaint(); }
    if (const int preset = processor.currentPreset; preset != presetShown)
    {
        presetShown = preset;
        presets.setSelectedId(preset + 1, juce::dontSendNotification);
    }
    if (const int pitch = (int) get("pitch"); pitch != pitchShown) { pitchShown = pitch; repaint(pitchValue); }
    for (int i = 0; i < qualityKeys.size(); ++i) qualityKeys[i]->setToggleState(i == (int) get("quality"), juce::dontSendNotification);
    int pedalsOn = 0, bit = 1;
    for (const char* id : { "compOn", "odOn", "distOn", "roomOn" }) { if (get(id) > 0.5f) pedalsOn |= bit; bit *= 2; }
    pedalsKey.show(view == stage::pedals, pedalsOn, look.accent);
    const bool valvesOn = get("valveOn") > 0.5f;
    for (int i = 0; i < valveKeys.size(); ++i) valveKeys[i]->setToggleState(valvesOn && i == (int) get("valve"), juce::dontSendNotification);
    updateMeters();
    if (processor.tunerOn && frameCount % 4 == 1) tunerScreen.show(processor.tuner.detect());
}

void MainPanel::showUpdate()
{
    using vnd::update::State;
    const auto now = processor.updater->getState();
    if (now == updateShown) return;
    updateShown = now;
    updateKey.setVisible(now != State::quiet);
    updateKey.setToggleState(now == State::available, juce::dontSendNotification);      // lit while there is something to press
    updateKey.setEnabled(now == State::available || now == State::failed);
    updateKey.setButtonText(now == State::available   ? "UPDATE TO " + processor.updater->getOffered()
                          : now == State::downloading ? juce::String("DOWNLOADING...")
                          : now == State::waiting     ? juce::String("CLOSE YOUR DAW TO FINISH")
                                                      : juce::String("UPDATE FAILED - TRY AGAIN"));
}

void MainPanel::updateMeters()
{
    const auto fall = [this](std::atomic<float>& peak, float& level, juce::Rectangle<int> area)
    {
        const float before = level;
        level = juce::jmax(peak.exchange(0), level * 0.86f);
        if (level < 0.0005f) level = 0;
        if (std::abs(level - before) > 0.0f) repaint(area);
    };
    fall(processor.inputPeak, inLevel, inMeter);
    fall(processor.outputPeak, outLevel, outMeter);

    if (const float r = processor.palmReductionDb.load(); std::abs(r - reduction) > 0.05f) { reduction = r; repaint(palmMeter); }
    if (const bool open = processor.gateOpen.load(); open != gateLight) { gateLight = open; repaint(276, toolTop + 6, 20, 20); }

    // Tubes warm up with the playing and cool down slowly
    const float wanted = juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(outLevel, -60.0f) + 42.0f) / 36.0f);
    glow += (wanted - glow) * (wanted > glow ? 0.30f : 0.05f);
    // and stay cold with the valves switched off
    const bool hot = processor.parameters.getRawParameterValue("valveOn")->load() > 0.5f;
    picture.setGlow(hot ? 0.12f + 0.88f * glow : 0.0f);
}

void MainPanel::paint(juce::Graphics& g)
{
    g.fillAll(colours::ground);
    g.setColour(colours::line);
    g.fillRect(0, barHeight - 1, designWidth, 1);

    const juce::Rectangle<int> tools { 0, toolTop, designWidth, toolHeight };
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff222224), 0, (float) toolTop, juce::Colour(0xff161617), 0, (float) tools.getBottom(), false));
    g.fillRect(tools);
    g.setColour(juce::Colour(0xff3a3a3c)); g.fillRect(tools.withHeight(1));
    g.setColour(colours::line);
    for (int x : dividers) g.fillRect(x, toolTop + 16, 1, toolHeight - 32);

    g.setFont(uiFont(11.5f, true, 0.06f));
    g.setColour(colours::text);
    for (const auto& t : toolTitles) g.drawText(t.text, t.area, juce::Justification::centred);
    g.setFont(uiFont(10.5f, true, 0.05f));
    g.setColour(colours::dim);
    for (const auto& t : toolLabels) g.drawText(t.text, t.area, juce::Justification::centred);

    static const char* const valves[] { "", "EL34", "6L6", "EL84" };
    g.drawText("STOCK TUBES OF THIS AMP:  " + juce::String(valves[vnd::stockValve(model)]), 572, toolTop + 84, 300, 16, juce::Justification::centred);

    const auto meter = [&g](juce::Rectangle<int> r, float level)
    {
        g.setColour(colours::screen); g.fillRoundedRectangle(r.toFloat(), 2);
        const float db = juce::Decibels::gainToDecibels(level, -60.0f), amount = juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour(db > -0.5f ? colours::red : db > -6.0f ? colours::amber : colours::green);
        g.fillRoundedRectangle(r.toFloat().withTrimmedTop((float) r.getHeight() * (1.0f - amount)), 2);
    };
    meter(inMeter, inLevel);
    meter(outMeter, outLevel);

    // How much low end the palm control is removing right now: grows downwards
    g.setColour(colours::screen); g.fillRoundedRectangle(palmMeter.toFloat(), 2);
    g.setColour(look.accent);
    g.fillRoundedRectangle(palmMeter.toFloat().withHeight((float) palmMeter.getHeight() * juce::jlimit(0.0f, 1.0f, reduction / 12.0f)), 2);

    // Lit while the gate lets the guitar through
    if (gateLight) drawLamp(g, { 286, (float) toolTop + 16 }, 3, colours::green);
    else { g.setColour(juce::Colour(0xff3b3a39)); g.fillEllipse(283, (float) toolTop + 13, 6, 6); }

    g.setColour(colours::screen); g.fillRoundedRectangle(pitchValue.toFloat(), 4);
    g.setColour(pitchShown == 0 ? colours::dim : look.accent); g.setFont(uiFont(19));
    g.drawText((pitchShown > 0 ? "+" : "") + juce::String(pitchShown), pitchValue, juce::Justification::centred);
}

//==============================================================================
VND_AMPSAudioProcessorEditor::VND_AMPSAudioProcessorEditor(VND_AMPSAudioProcessor& p)
    : AudioProcessorEditor(&p), panel(p)
{
    addAndMakeVisible(panel);
    setResizable(true, true);
    setResizeLimits(1000, 506, 3080, 1560);
    getConstrainer()->setFixedAspectRatio((double) MainPanel::designWidth / MainPanel::designHeight);

    // Full size when it fits, smaller on a small laptop
    double scale = 1.0;
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        scale = juce::jlimit(0.65, 1.0, juce::jmin(0.80 * display->userBounds.getHeight() / MainPanel::designHeight, 0.95 * display->userBounds.getWidth() / MainPanel::designWidth));
    setSize(juce::roundToInt(MainPanel::designWidth * scale), juce::roundToInt(MainPanel::designHeight * scale));
}

void VND_AMPSAudioProcessorEditor::resized()
{
    panel.setTransform(juce::AffineTransform::scale((float) getWidth() / (float) MainPanel::designWidth));
    panel.setTopLeftPosition(0, 0);
}
