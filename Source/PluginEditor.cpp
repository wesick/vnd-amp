#include "PluginEditor.h"

namespace
{
constexpr int toolTop = MainPanel::barHeight + stage::height, toolKnobSize = 66;
constexpr double pedalX[] { -4.35, -1.45, 1.45, 4.35 };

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
      compLink(p.parameters, "b_compOn", compOn), bassValveLink(p.parameters, "b_valveOn", bassValveOn),
      screenRefresh(this, [this](double now) { animate(now); })
{
    setLookAndFeel(&look);
    setOpaque(true);
    setSize(designWidth, designHeight);

    const juce::Rectangle<int> stageArea { listWidth, barHeight, stage::width, stage::height };
    picture.setBounds(stageArea);
    addAndMakeVisible(picture);
    for (auto& side : pages) for (auto& page : side) { page.setBounds(stageArea); addChildComponent(page); }
    // The transform works in the window, so it has to start from the corner of the stage
    const auto corner = stageArea.getPosition().toFloat();
    for (auto& side : pages) side[stage::back].setTransform(juce::AffineTransform::translation(-corner).followedBy(stage::closer()).translated(corner));
    pages[0][view].setVisible(true);

    ampList.setBounds(0, barHeight, listWidth, stage::height);
    ampList.onChoose = [this](int m) { chooseAmp(m); };
    addAndMakeVisible(ampList);

    // Front
    const char* const front[] { "gain", "tight", "bass", "mid", "treble", "presence", "depth", "master", "drive", "hiMid", "spring" };
    for (int i = 0; i < stage::numFront; ++i) frontKnobs[i] = &addKnob(pages[0][stage::front], front[i], (i - 3.5) * 1.10 - 0.12, -1.10, 1.64, 0.31);

    for (auto* key : { &rhythmKey, &leadKey })
    {
        const int channel = key == &leadKey ? 1 : 0;
        key->setBounds(stage::channelKey(channel).toNearestInt());
        key->onClick = [this, channel] { choose("channel", (float) channel); };
        pages[0][stage::front].addChildComponent(key);
    }

    brightKey.setBounds(stage::brightKey().toNearestInt());
    brightKey.onClick = [this] { choose("bright", processor.parameters.getRawParameterValue("bright")->load() > 0.5f ? 0.0f : 1.0f); };
    pages[0][stage::front].addChildComponent(brightKey);

    // Back
    micPos[0] = &addKnob(pages[0][stage::back], "micPos", 2.72, 1.42, 1.60, 0.31);
    micDist[0] = &addKnob(pages[0][stage::back], "micDist", 4.42, 1.42, 1.60, 0.31);
    addKnob(pages[0][stage::back], "loCut", 2.72, 0.10, 1.60, 0.31);
    addKnob(pages[0][stage::back], "hiCut", 4.42, 0.10, 1.60, 0.31);
    addKnob(pages[0][stage::back], "width", 2.72, -1.22, 1.60, 0.31);
    const auto cabLamp = stage::project(4.42, -1.22, 1.70);
    pages[0][stage::back].addAndMakeVisible(switches.add(new PhotoSwitch(p.parameters, "cabOn", stage::project(4.42, -1.22, 1.65, 0.28, 0.28), cabLamp, 9.0f, colours::red)));
    cabScreen.setBounds(stage::project(-1.86, 0.0, 1.62, 3.34, 1.80).toNearestInt());
    pages[0][stage::back].addAndMakeVisible(cabScreen);

    // Pedals
    struct PedalKnob { const char* id; int pedal; double x, y; };
    for (const auto& k : { PedalKnob { "compAmt", 0, -.56, 1.45 }, { "compAtk", 0, .56, 1.45 }, { "compLvl", 0, 0, .26 },
                           PedalKnob { "odDrive", 1, -.56, 1.45 }, { "odTone", 1, .56, 1.45 }, { "odLevel", 1, 0, .26 },
                           PedalKnob { "distDrive", 2, -.56, 1.45 }, { "distTone", 2, .56, 1.45 }, { "distMid", 2, -.56, .26 }, { "distLevel", 2, .56, .26 },
                           PedalKnob { "roomMix", 3, -.56, 1.30 }, { "roomDecay", 3, .56, 1.30 } })
        addKnob(pages[0][stage::pedals], k.id, pedalX[k.pedal] + k.x, k.y - 0.10, 0.64, k.pedal == 3 ? 0.31 : 0.27);
    const char* const pedalIDs[] { "compOn", "odOn", "distOn", "roomOn" };
    for (int i = 0; i < 4; ++i)
        pages[0][stage::pedals].addAndMakeVisible(switches.add(new PhotoSwitch(p.parameters, pedalIDs[i],
            stage::project(pedalX[i], -1.72, 0.75, 0.34, 0.34), stage::project(pedalX[i] + 0.84, -1.72, 0.70), 6.0f, colours::red)));
    addCombo(pages[0][stage::pedals], "distType", stage::project(pedalX[2], -0.78, 0.65, 0.85, 0.14).toNearestInt(), true);
    addCombo(pages[0][stage::pedals], "roomType", stage::project(pedalX[3], 0.10, 0.65, 0.85, 0.14).toNearestInt(), true);

    // Top bar
    fillPresets();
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
        toolKnob = cutOut(photos.get("back"), micPos[0]->photoArea().transformedBy(stage::closer()));
    }
    addToolKnob("inGain", "INPUT", 16);
    addCombo(*this, "inMode", { 14, toolTop + 7, 104, 19 }, false);
    gateOn.setBounds(142, toolTop + 6, 130, 20);
    addToolKnob("gateThr", "THRESHOLD", 146); addToolKnob("gateRel", "RELEASE", 222);
    palmOn.setBounds(317, toolTop + 6, 130, 20);
    {
        const char* const ids[] { "palmAmt", "palmSens", "palmFreq" };
        const char* const titles[] { "AMOUNT", "SENSE", "FREQ" };
        for (int i = 0; i < 3; ++i) { guitarTools.push_back(&addToolKnob(ids[i], titles[i], 319 + i * 70)); toolLabels.back().side = 0; }
    }
    valveOn.setBounds(576, toolTop + 6, 150, 20);
    guitarTools.insert(guitarTools.end(), { &palmOn, &valveOn });
    bassTools.insert(bassTools.end(), { &compOn, &bassValveOn });
    const auto valves = processor.parameters.getParameter("valve")->getAllValueStrings();
    for (int i = 0; i < valves.size(); ++i)
    {
        auto* b = valveKeys.add(new juce::TextButton(valves[i].toUpperCase()));
        b->setBounds(576 + i * 75, toolTop + 38, 70, 32);
        b->onClick = [this, i] { choose("valve", (float) i); if (! valveOn.getToggleState()) choose("valveOn", 1); };
        addAndMakeVisible(b);
        guitarTools.push_back(b);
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
    makeBassControls();

    int i = 0;
    for (auto* b : { &guitarKey, &bassKey })
    {
        b->setBounds(designWidth - 162 + i * 75, 12, 72, 30);
        b->onClick = [this, i] { chooseSide(i); };
        addAndMakeVisible(b);
        ++i;
    }
    updateKey.setTopLeftPosition(designWidth - 456, 12);

    tunerScreen.setBounds(juce::Rectangle<int>(620, 250).withCentre(stageArea.getCentre()));
    tunerScreen.onClose = [this] { showTuner(false); };
    addChildComponent(tunerScreen);
    addChildComponent(tag);
    startScreen.onChoose = [this](int side) { chooseSide(side); };
    addChildComponent(startScreen);

    showSide(processor.isBass());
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

/** Everything that only the bass side has: its knobs, pedals and toolbar controls. */
void MainPanel::makeBassControls()
{
    auto& front = pages[1][stage::front];
    const char* const amp[] { "b_gain", "b_blend", "b_bass", "b_loMid", "b_hiMid", "b_treble", "b_drive", "b_master" };
    for (int i = 0; i < 8; ++i) addKnob(front, amp[i], (i - 3.5) * 1.10 - 0.12, -1.10, 1.64, 0.31);

    auto& back = pages[1][stage::back];
    micPos[1] = &addKnob(back, "micPos", 2.72, 1.42, 1.60, 0.31);
    micDist[1] = &addKnob(back, "micDist", 4.42, 1.42, 1.60, 0.31);
    addKnob(back, "b_loCut", 2.72, 0.10, 1.60, 0.31);
    addKnob(back, "b_hiCut", 4.42, 0.10, 1.60, 0.31);
    addKnob(back, "b_width", 2.72, -1.22, 1.60, 0.31);
    back.addAndMakeVisible(switches.add(new PhotoSwitch(processor.parameters, "cabOn", stage::project(4.42, -1.22, 1.65, 0.28, 0.28),
                                                        stage::project(4.42, -1.22, 1.70), 9.0f, colours::red)));

    // The V-AMP 1000 is a rack unit across the top, DARK V is the pedal below it
    auto& deck = pages[1][stage::pedals];
    const char* const rack[] { "b_prePre", "b_preBuzz", "b_prePunch", "b_preCrunch", "b_preDrive", "b_preLow", "b_preHigh", "b_preLevel" };
    for (int i = 0; i < 8; ++i) addKnob(deck, rack[i], -2.95 + 0.96 * i, 1.50, 0.64, 0.30);
    const char* const dark[] { "b_darkLevel", "b_darkBlend", "b_darkDrive", "b_darkLow", "b_darkLoMid", "b_darkHiMid", "b_darkTreble" };
    for (int i = 0; i < 7; ++i) addKnob(deck, dark[i], -3.3 + 1.1 * i, -0.78, 0.64, 0.31);
    deck.addAndMakeVisible(switches.add(new PhotoSwitch(processor.parameters, "b_darkOn",
        stage::project(0.0, -1.90, 0.75, 0.34, 0.34), stage::project(1.1, -1.90, 0.70), 6.0f, colours::red)));
    deck.addAndMakeVisible(switches.add(new PhotoSwitch(processor.parameters, "b_preOn",
        stage::project(4.62, 1.58, 0.75, 0.22, 0.22), stage::project(4.62, 1.02, 0.70), 6.0f, colours::red)));
    const char* const switchIDs[] { "b_darkAttack", "b_darkGrunt" };
    for (int i = 0; i < 2; ++i)
    {
        auto* box = combos.add(new juce::ComboBox());
        const juce::String name(i == 0 ? "ATTACK " : "GRUNT ");
        box->addItemList({ name + "CUT", name + "FLAT", name + "BOOST" }, 1);
        box->setJustificationType(juce::Justification::centred);
        comboLinks.add(new APVTS::ComboBoxAttachment(processor.parameters, switchIDs[i], *box));
        box->setBounds(stage::project(i == 0 ? -2.5 : 2.7, -1.90, 0.65, 0.78, 0.16).toNearestInt());
        deck.addAndMakeVisible(box);
    }

    // The compressor takes the place of the guitar's palm mute
    compOn.setBounds(317, toolTop + 6, 140, 20);
    const char* const comp[] { "b_compAmt", "b_compAtk", "b_compLvl" };
    const char* const titles[] { "AMOUNT", "ATTACK", "LEVEL" };
    for (int i = 0; i < 3; ++i) { bassTools.push_back(&addToolKnob(comp[i], titles[i], 319 + i * 70)); toolLabels.back().side = 1; }
    bassValveOn.setBounds(576, toolTop + 6, 150, 20);
    const auto valves = processor.parameters.getParameter("b_valve")->getAllValueStrings();
    for (int i = 0; i < valves.size(); ++i)
    {
        auto* b = bassValveKeys.add(new juce::TextButton(valves[i].toUpperCase()));
        b->setBounds(576 + i * 75, toolTop + 38, 70, 32);
        b->onClick = [this, i] { choose("b_valve", (float) i); if (! bassValveOn.getToggleState()) choose("b_valveOn", 1); };
        addChildComponent(b);
        bassTools.push_back(b);
    }
    for (auto* c : std::initializer_list<juce::Component*> { &compOn, &bassValveOn }) addChildComponent(c);

    cabColumn.setBounds(designWidth, barHeight, CabColumn::width, stage::height);
    cabColumn.onChoose = [this](int cab) { choose("b_cab", (float) cab); choose("cabSrc", 0); choose("cabOn", 1); };
    addChildComponent(cabColumn);
}

void MainPanel::fillPresets()
{
    const auto names = VND_AMPSAudioProcessor::getPresetNames();
    int firstBass = 0;
    while (! names[firstBass].startsWith("Bass - ")) ++firstBass;
    presets.clear(juce::dontSendNotification);
    presetOrder.clear();
    const auto add = [&](int index) { presets.addItem(names[index], index + 1); presetOrder.push_back(index); };
    add(0);
    if (bass) { for (int i = firstBass; i < names.size(); ++i) add(i); return; }
    presets.addSectionHeading("V AMPS");
    for (int i = 1; i < firstBass; ++i) add(i);
}

void MainPanel::chooseSide(int side)
{
    processor.sideChosen = true;
    if ((side == 1) != processor.isBass()) processor.currentPreset = -1;
    choose("side", (float) side);
    showSide(side == 1);
    startScreen.setVisible(false);
}

void MainPanel::showSide(bool bassSide)
{
    bass = bassSide;
    view = stage::front;
    picture.setView(view);
    for (int s = 0; s < 2; ++s)
        for (int i = 0; i < stage::numViews; ++i) pages[s][i].setVisible(false);
    showPage(view, true);
    pages[bass ? 1 : 0][stage::back].addAndMakeVisible(cabScreen);
    cabScreen.setBass(bass);
    for (int i = 0; i < viewTabs.size(); ++i) viewTabs[i]->setToggleState(i == view, juce::dontSendNotification);
    turnLeft.setVisible(true); turnRight.setVisible(true);
    for (auto* c : guitarTools) c->setVisible(! bass);
    for (auto* c : bassTools) c->setVisible(bass);
    cabColumn.setVisible(bass);
    guitarKey.setToggleState(! bass, juce::dontSendNotification);
    bassKey.setToggleState(bass, juce::dontSendNotification);
    fillPresets();
    presetShown = -2;
    model = -1;                       // the next picture is put up without a fade
    frameCount = 0;
    setSize(widthNow(), designHeight);
    for (auto* b : { &guitarKey, &bassKey }) b->setTopLeftPosition(widthNow() - 162 + (b == &bassKey ? 75 : 0), 12);
    updateKey.setTopLeftPosition(widthNow() - 456, 12);
    startScreen.setBounds(getLocalBounds());
    if (onWidthChange != nullptr) onWidthChange();
    repaint();
}

void MainPanel::showPage(int which, bool shown) { pages[bass ? 1 : 0][which].setVisible(shown); }

/** The matching cabinet comes along, unless the player has picked another one. */
void MainPanel::chooseAmp(int newModel)
{
    // Another amp starts with its own knobs: nothing comes along from the one before
    const auto restart = [this](const char* id)
    {
        auto* p = processor.parameters.getParameter(id);
        choose(id, p->convertFrom0to1(p->getDefaultValue()));
    };
    if (newModel >= firstBassPicture)
    {
        if (newModel != model)
            for (const char* id : { "b_gain", "b_blend", "b_bass", "b_loMid", "b_hiMid", "b_treble", "b_drive", "b_master" }) restart(id);
        if (newModel != model) processor.currentPreset = -1;
        choose("b_model", (float) (newModel - firstBassPicture));
        return;
    }
    const int cab = (int) processor.parameters.getRawParameterValue("cabType")->load();
    if (cab == vnd::matchingCab(model) && newModel != model) choose("cabType", (float) vnd::matchingCab(newModel));
    if (newModel != model)
    {
        processor.currentPreset = -1;      // no longer the sound of that preset
        // Every knob in the middle. The reverb and the BRIGHT key go back to how a new plugin has them
        for (const char* id : { "gain", "bass", "mid", "treble", "presence", "depth", "master", "drive", "hiMid" }) choose(id, 5.0f);
        choose("tight", 100.0f);           // the middle of its travel
        restart("spring");
        restart("bright");
    }
    choose("model", (float) newModel);
}

void MainPanel::turnTo(int target)
{
    if (target == view) return;
    showTuner(false);
    showPage(view, false);
    view = target;
    showPage(view, true);
    picture.setView(view);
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

    const auto get = [this](const char* id) { return processor.parameters.getRawParameterValue(id)->load(); };
    if (processor.isBass() != bass) showSide(processor.isBass());       // a session or the host changed it
    if (const bool ask = ! processor.sideChosen; ask != startScreen.isVisible())
    {
        startScreen.setVisible(ask);
        if (ask) startScreen.toFront(false);
    }
    if (const int m = bass ? firstBassPicture + (int) get("b_model") : vnd::livingModel((int) get("model")); m != model)
    {
        picture.setModel(m, model >= 0);
        model = m;
        look.accent = cabScreen.accent = ampColour(model);
        ampList.setModel(model);
        const auto face = picture.face();
        for (auto* key : { &rhythmKey, &leadKey }) key->setVisible(stage::hasChannels(model));
        brightKey.setVisible(stage::hasBright(model));
        for (int i = 0; i < stage::numFront; ++i)
        {
            const auto spot = stage::knobOnPhoto(model, i);
            frontKnobs[i]->setVisible(spot.radius >= 0);
            if (spot.radius < 0) continue;
            frontKnobs[i]->setFace(face, stage::turning(model));
            frontKnobs[i]->placeOnPhoto({ spot.x, spot.y }, spot.radius);
        }
        repaint();
    }
    picture.setChannel((int) get("channel"));
    picture.setBright(get("bright") > 0.5f);
    picture.advance(elapsed);

    // The rest does not need every refresh of the screen
    if (frameCount++ % 2 != 0) return;
    cabScreen.refresh();
    showUpdate();
    for (auto* k : { micPos[0], micDist[0], micPos[1], micDist[1] }) if (k->isEnabled() == cabScreen.isUsingIR()) { k->setEnabled(! cabScreen.isUsingIR()); k->repaint(); }
    if (const int preset = processor.currentPreset; preset != presetShown)
    {
        presetShown = preset;
        presets.setSelectedId(preset + 1, juce::dontSendNotification);
    }
    if (const int pitch = (int) get("pitch"); pitch != pitchShown) { pitchShown = pitch; repaint(pitchValue); }
    for (int i = 0; i < qualityKeys.size(); ++i) qualityKeys[i]->setToggleState(i == (int) get("quality"), juce::dontSendNotification);
    int pedalsOn = 0, bit = 1;
    const auto pedalIDs = bass ? std::vector<const char*> { "b_darkOn", "b_preOn" } : std::vector<const char*> { "compOn", "odOn", "distOn", "roomOn" };
    for (const char* id : pedalIDs) { if (get(id) > 0.5f) pedalsOn |= bit; bit *= 2; }
    pedalsKey.show(view == stage::pedals, pedalsOn, look.accent, (int) pedalIDs.size());
    cabColumn.show(get("cabSrc") > 0.5f && cabScreen.isUsingIR() ? -1 : (int) get("b_cab"), look.accent);
    for (int i = 0; i < bassValveKeys.size(); ++i) bassValveKeys[i]->setToggleState(get("b_valveOn") > 0.5f && i == (int) get("b_valve"), juce::dontSendNotification);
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

    if (const float r = processor.palmReductionDb.load(); ! bass && std::abs(r - reduction) > 0.05f) { reduction = r; repaint(palmMeter); }
    if (const bool open = processor.gateOpen.load(); open != gateLight) { gateLight = open; repaint(276, toolTop + 6, 20, 20); }

    // Tubes warm up with the playing and cool down slowly
    const float wanted = juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(outLevel, -60.0f) + 42.0f) / 36.0f);
    glow += (wanted - glow) * (wanted > glow ? 0.30f : 0.05f);
    // and stay cold with the valves switched off
    const bool hot = processor.parameters.getRawParameterValue(bass ? "b_valveOn" : "valveOn")->load() > 0.5f;
    picture.setGlow(hot ? 0.12f + 0.88f * glow : 0.0f);
}

void MainPanel::paint(juce::Graphics& g)
{
    g.fillAll(colours::ground);
    g.setColour(colours::line);
    g.fillRect(0, barHeight - 1, getWidth(), 1);

    const juce::Rectangle<int> tools { 0, toolTop, getWidth(), toolHeight };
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
    for (const auto& t : toolLabels)
        if (t.side < 0 || t.side == (bass ? 1 : 0)) g.drawText(t.text, t.area, juce::Justification::centred);

    static const char* const valves[] { "", "EL34", "6L6", "EL84" };
    g.drawText("STOCK TUBES OF THIS AMP:  " + juce::String(bass ? "6550" : valves[vnd::stockValve(model)]), 572, toolTop + 84, 300, 16, juce::Justification::centred);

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
    if (! bass)
    {
        g.setColour(colours::screen); g.fillRoundedRectangle(palmMeter.toFloat(), 2);
        g.setColour(look.accent);
        g.fillRoundedRectangle(palmMeter.toFloat().withHeight((float) palmMeter.getHeight() * juce::jlimit(0.0f, 1.0f, reduction / 12.0f)), 2);
    }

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
    setResizeLimits(1000, 506, 3200, 1660);
    getConstrainer()->setFixedAspectRatio((double) panel.widthNow() / MainPanel::designHeight);
    panel.onWidthChange = [this]
    {
        const int h = getHeight();
        getConstrainer()->setFixedAspectRatio((double) panel.widthNow() / MainPanel::designHeight);
        setSize(juce::roundToInt((double) h * panel.widthNow() / MainPanel::designHeight), h);
    };

    // Full size when it fits, smaller on a small laptop
    double scale = 1.0;
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        scale = juce::jlimit(0.65, 1.0, juce::jmin(0.80 * display->userBounds.getHeight() / MainPanel::designHeight, 0.95 * display->userBounds.getWidth() / MainPanel::designWidth));
    setSize(juce::roundToInt(panel.widthNow() * scale), juce::roundToInt(MainPanel::designHeight * scale));
}

void VND_AMPSAudioProcessorEditor::resized()
{
    panel.setTransform(juce::AffineTransform::scale((float) getWidth() / (float) panel.widthNow()));
    panel.setTopLeftPosition(0, 0);
}
