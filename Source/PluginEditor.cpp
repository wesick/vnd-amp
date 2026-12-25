#include "PluginEditor.h"

namespace
{
constexpr int toolTop = 678, toolKnobSize = 48;

const juce::Rectangle<int> inMeter { 98, toolTop + 26, 7, 48 }, outMeter { 1302, toolTop + 26, 7, 48 }, palmMeter { 529, toolTop + 26, 7, 48 },
                           pitchValue { 915, toolTop + 28, 58, 32 }, toolPlate { 20, toolTop, 1370, 94 },
                           logoPlate { 20, 16, 150, 48 }, centrePlate { 340, 16, 730, 48 }, sidePlate { 1240, 16, 150, 48 };

void plate(juce::Graphics& g, juce::Rectangle<int> area, float round, juce::uint32 colour)
{
    const auto r = area.toFloat().reduced(0.5f);
    g.setColour(juce::Colour(colour)); g.fillRoundedRectangle(r, round);
    g.setColour(juce::Colours::white.withAlpha(0.13f)); g.drawRoundedRectangle(r, round, 1);
}
}

MainPanel::MainPanel(VND_AMPSAudioProcessor& p)
    : processor(p), cabScreen(p), cabView(p), gateLink(p.parameters, "gateOn", gateOn), palmLink(p.parameters, "palmOn", palmOn),
      valveLink(p.parameters, "valveOn", valveOn),
      bassValveLink(p.parameters, "b_valveOn", bassValveOn),
      screenRefresh(this, [this](double now) { animate(now); })
{
    setLookAndFeel(&look);
    setOpaque(true);
    setSize(designWidth, designHeight);

    const juce::Rectangle<int> stageArea { 0, 0, stage::width, stage::height };
    picture.setBounds(stageArea);
    picture.setTransform(stage::inWindow());
    addAndMakeVisible(picture);
    for (auto& side : pages)
        for (int i = 0; i < stage::numViews; ++i)
        {
            side[i].setBounds(stageArea);
            side[i].setTransform(i == stage::back ? stage::closer().followedBy(stage::inWindow()) : stage::inWindow());
            addChildComponent(side[i]);
        }
    pages[0][view].setVisible(true);
    cabView.setBounds(0, 0, designWidth, designHeight);
    cabView.onAttention = [this](PhotoKnob& knob) { tag.follow(knob); };
    addChildComponent(cabView);
    top.setBounds(0, 0, designWidth, 70);
    addAndMakeVisible(top);

    ampList.setBounds(0, 601, designWidth, 70);
    ampList.onChoose = [this](int m) { chooseAmp(m); };
    addAndMakeVisible(ampList);
    chain.setBounds(505, 601, 400, 70);
    chain.onToggle = [this](int i)
    {
        const char* id = bass ? (i == 0 ? "b_compOn" : "b_drvOn") : (i == 0 ? "odOn" : i == 1 ? "delayOn" : "roomOn");
        choose(id, processor.parameters.getRawParameterValue(id)->load() > 0.5f ? 0.0f : 1.0f);
    };
    addChildComponent(chain);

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

    // Pedals: overdrive, delay and room. Knobs and switches lie on the rendered picture
    {
        auto& board = pages[0][stage::pedals];
        struct PedalKnob { const char* id; float x, y, radius; };
        for (const auto& k : { PedalKnob { "odDrive", 250, 310, 36 }, { "odTone", 415, 310, 36 }, { "odLevel", 327, 417, 30 },
                               PedalKnob { "delayTime", 708, 277, 40 }, { "delayMix", 916, 277, 40 }, { "delayFb", 812, 384, 33 },
                               PedalKnob { "roomMix", 1253, 262, 52 }, { "roomDecay", 1500, 262, 52 } })
            addPedalKnob(board, k.id, k.x, k.y, k.radius);
        addFootswitch(board, "odOn", 320, 650);
        addFootswitch(board, "delayOn", 808, 660);
        addFootswitch(board, "roomOn", 1398, 660);
        const auto display = stage::onBoard(1387, 449);
        auto& room = addCombo(board, "roomType", juce::Rectangle<float>(230, 44).withCentre(display).toNearestInt(), true);
        room.setColour(juce::ComboBox::textColourId, juce::Colour(0xff35d0ff));
    }

    // Top bar
    fillPresets();
    presets.setTextWhenNothingSelected("Presets");
    presets.onChange = [this] { applyPresetId(presets.getSelectedId()); };
    presets.onOpen = [this] { fillPresets(); };
    previousPreset.setBounds(350, 23, 34, 34); presets.setBounds(387, 23, 230, 34); nextPreset.setBounds(620, 23, 34, 34);
    saveKey.setBounds(660, 23, 64, 34);
    saveKey.onClick = [this] { savePressed(); };
    addAndMakeVisible(saveKey);
    previousPreset.onClick = [this] { stepPreset(-1); };
    nextPreset.onClick = [this] { stepPreset(1); };
    for (auto* c : std::initializer_list<juce::Component*> { &presets, &previousPreset, &nextPreset }) addAndMakeVisible(c);
    const char* const viewNames[] { "AMP", "CAB / IR" };
    for (int i = 0; i < 2; ++i)
    {
        auto* b = viewTabs.add(new juce::TextButton(viewNames[i]));
        b->getProperties().set("tab", true);
        b->setBounds(i == 0 ? 745 : 955, 23, 100, 34);
        b->onClick = [this, i] { turnTo(i); };
        addAndMakeVisible(b);
    }
    viewTabs[0]->setToggleState(true, juce::dontSendNotification);
    pedalsKey.getProperties().set("tab", true);
    pedalsKey.setBounds(850, 23, 100, 34);
    pedalsKey.onClick = [this] { turnTo(view == stage::pedals ? stage::front : stage::pedals); };
    addAndMakeVisible(pedalsKey);
    turnLeft.setBounds(14, 318, 44, 44);
    // The arrows turn the amp around; the pedals have their own tab
    for (auto* b : { &turnLeft, &turnRight }) { b->onClick = [this] { turnTo(view == stage::front ? stage::back : stage::front); }; addAndMakeVisible(b); }

    // Only there when a newer version is out
    updateKey.setBounds(designWidth - 310, 76, 290, 30);
    updateKey.onClick = [this] { processor.updater->install(); };
    addChildComponent(updateKey);
    processor.updater->check();

    // Toolbar
    addToolKnob("inGain", "INPUT", 40);
    addCombo(*this, "inMode", { 34, toolTop + 5, 96, 19 }, false);
    gateOn.setBounds(142, toolTop + 6, 130, 20);
    addToolKnob("gateThr", "THRESHOLD", 154); addToolKnob("gateRel", "RELEASE", 226);
    palmOn.setBounds(317, toolTop + 6, 130, 20);
    {
        const char* const ids[] { "palmAmt", "palmSens", "palmFreq" };
        const char* const titles[] { "AMOUNT", "SENSE", "FREQ" };
        for (int i = 0; i < 3; ++i) { guitarTools.push_back(&addToolKnob(ids[i], titles[i], 326 + i * 70)); toolLabels.back().side = 0; }
    }
    valveOn.setBounds(576, toolTop + 6, 150, 20);
    guitarTools.insert(guitarTools.end(), { &palmOn, &valveOn });
    bassTools.push_back(&bassValveOn);
    const auto valves = processor.parameters.getParameter("valve")->getAllValueStrings();
    for (int i = 0; i < valves.size(); ++i)
    {
        auto* b = valveKeys.add(new juce::TextButton(valves[i].toUpperCase()));
        b->setBounds(576 + i * 75, toolTop + 30, 70, 30);
        b->onClick = [this, i] { choose("valve", (float) i); if (! valveOn.getToggleState()) choose("valveOn", 1); };
        addAndMakeVisible(b);
        guitarTools.push_back(b);
    }
    toolTitles.push_back({ "PITCH", { 875, toolTop + 6, 138, 20 } });
    toolLabels.push_back({ "SEMITONES", { 875, toolTop + 74, 138, 16 } });
    pitchDown.setBounds(879, toolTop + 28, 32, 32); pitchUp.setBounds(977, toolTop + 28, 32, 32);
    const auto step = [this](int by) { choose("pitch", juce::jlimit(-4.0f, 4.0f, processor.parameters.getRawParameterValue("pitch")->load() + (float) by)); };
    pitchDown.onClick = [step] { step(-1); };
    pitchUp.onClick = [step] { step(1); };
    toolTitles.push_back({ "TUNER", { 1022, toolTop + 6, 96, 20 } });
    toolLabels.push_back({ "MUTES SOUND", { 1012, toolTop + 74, 116, 16 } });
    tunerKey.setBounds(1028, toolTop + 28, 84, 32);
    tunerKey.onClick = [this] { showTuner(! processor.tunerOn); };
    toolTitles.push_back({ "QUALITY", { 1150, toolTop + 6, 110, 20 } });
    toolLabels.push_back({ "OVERSAMPLING", { 1145, toolTop + 74, 120, 16 } });
    for (int i = 0; i < 2; ++i)
    {
        auto* b = qualityKeys.add(new juce::TextButton(i == 0 ? "x4" : "x8"));
        b->setBounds(1155 + i * 51, toolTop + 28, 48, 32);
        b->onClick = [this, i] { choose("quality", (float) i); };
        addAndMakeVisible(b);
    }
    addToolKnob("output", "OUTPUT", 1324);
    dividers = { 130, 302, 552, 876, 1012, 1128, 1282 };
    for (auto* c : std::initializer_list<juce::Component*> { &gateOn, &palmOn, &valveOn, &pitchDown, &pitchUp, &tunerKey }) addAndMakeVisible(c);
    makeBassControls();

    int i = 0;
    for (auto* b : { &guitarKey, &bassKey })
    {
        b->getProperties().set("tab", true);
        b->setBounds(1247 + i * 70, 23, i == 0 ? 68 : 66, 34);
        b->onClick = [this, i] { chooseSide(i); };
        addAndMakeVisible(b);
        ++i;
    }

    tunerScreen.setBounds(juce::Rectangle<int>(620, 250).withCentre({ designWidth / 2, 340 }));
    tunerScreen.onClose = [this] { showTuner(false); };
    addChildComponent(tunerScreen);
    addChildComponent(tag);
    startScreen.onChoose = [this](int side) { chooseSide(side); };
    addChildComponent(startScreen);
    presetDialog.setBounds(getLocalBounds());
    addChildComponent(presetDialog);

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

/** A knob of a pedal: its place and size in the rendered picture (1800 x 925). Only the mark on it is drawn. */
void MainPanel::addPedalKnob(juce::Component& board, const char* id, float x, float y, float radius)
{
    auto& knob = addKnob(board, id, 0, 0, 0, 0.31);
    knob.setFace({}, { false, 0, 225.0, -45.0, 0.22f, 0.92f, 0.15f, 0xff101013 });
    knob.placeOnPhoto(stage::onBoard(x, y), radius / 1.5f);
}

void MainPanel::addFootswitch(juce::Component& board, const char* id, float x, float y)
{
    const auto at = stage::onBoard(x, y);
    board.addAndMakeVisible(switches.add(new PhotoSwitch(processor.parameters, id, juce::Rectangle<float>(76, 84).withCentre(at), at, 0.0f, colours::red)));
}

PhotoKnob& MainPanel::addToolKnob(const char* id, const juce::String& name, int x)
{
    auto& k = addKnob(*this, id, 2.72, 1.42, 1.60, 0.31);
    k.useAsDial({ x, toolTop + 26, toolKnobSize, toolKnobSize }, &look.accent);
    toolLabels.push_back({ name, { x - 12, toolTop + 74, toolKnobSize + 24, 16 } });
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
    fillPresets();
    const int n = (int) presetOrder.size();
    const auto at = std::find(presetOrder.begin(), presetOrder.end(), presetIdNow());
    const int now = at == presetOrder.end() ? 0 : (int) (at - presetOrder.begin());
    applyPresetId(presetOrder[(size_t) ((now + by + n) % n)]);
}

int MainPanel::presetIdNow() const
{
    if (const auto name = processor.getUserPresetName(); name.isNotEmpty())
        if (const int i = userPresets.indexOf(name); i >= 0) return firstUserId + i;
    return processor.currentPreset.load() + 1;
}

void MainPanel::applyPresetId(int id)
{
    if (id >= firstUserId) { if (id - firstUserId < userPresets.size()) processor.loadUserPreset(userPresets[id - firstUserId]); }
    else if (id > 0) processor.applyPreset(id - 1);
    presetShown = -2;
}

/** A new sound goes straight to the name; a saved one can also be replaced, renamed or deleted. */
void MainPanel::savePressed()
{
    const auto name = processor.getUserPresetName();
    if (name.isEmpty() || ! VND_AMPSAudioProcessor::userPresetExists(name)) { askPresetName(); return; }

    juce::PopupMenu menu;
    menu.setLookAndFeel(&look);
    menu.addItem(1, "Save over \"" + name + "\"");
    menu.addItem(2, "Save as new preset...");
    menu.addSeparator();
    menu.addItem(3, "Rename...");
    menu.addItem(4, "Delete...");
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(saveKey),
                       [safe = juce::Component::SafePointer<MainPanel>(this), name](int chosen)
    {
        if (safe == nullptr) return;
        if (chosen == 1) { safe->processor.saveUserPreset(name); safe->fillPresets(); }
        if (chosen == 2) safe->askPresetName();
        if (chosen == 3) safe->askRename(name);
        if (chosen == 4) safe->askDelete(name);
    });
}

void MainPanel::askPresetName()
{
    presetDialog.open("Name your preset", "SAVE", true, processor.getUserPresetName(),
                      [this](const juce::String& typed)
                      {
                          const auto error = processor.saveUserPreset(typed);
                          if (error.isEmpty()) { fillPresets(); presetShown = -2; }
                          return error;
                      },
                      [](const juce::String& typed) { return VND_AMPSAudioProcessor::userPresetExists(typed); });
}

void MainPanel::askRename(const juce::String& name)
{
    presetDialog.open("Rename \"" + name + "\"", "RENAME", true, name, [this, name](const juce::String& typed)
    {
        const auto error = processor.renameUserPreset(name, typed);
        if (error.isEmpty()) { fillPresets(); presetShown = -2; }
        return error;
    });
}

void MainPanel::askDelete(const juce::String& name)
{
    presetDialog.open("Delete the preset \"" + name + "\"?", "DELETE", false, {}, [this, name](const juce::String&)
    {
        const auto error = processor.deleteUserPreset(name);
        if (error.isEmpty()) { fillPresets(); presetShown = -2; }
        return error;
    });
}

/** Everything that only the bass side has: its knobs, pedals and toolbar controls. */
void MainPanel::makeBassControls()
{
    auto& front = pages[1][stage::front];
    const char* const amp[] { "b_gain", "b_clean", "b_bass", "b_loMid", "b_mid", "b_hiMid", "b_treble", "b_presence", "b_master", "b_midFreq" };
    for (int i = 0; i < stage::numBassKnobs; ++i) bassKnobs[i] = &addKnob(front, amp[i], (i - 4.5) * 0.9, -1.10, 1.64, 0.2);
    for (int i = 0; i < 5; ++i)
    {
        bassPhotoKeys[i].onClick = [this, i]
        {
            if (model < firstBassPicture || i >= (int) stage::bassKeys(model).size()) return;
            const auto& key = stage::bassKeys(model)[(size_t) i];
            const bool on = processor.parameters.getRawParameterValue(key.id)->load() > 0.5f;
            choose(key.id, (float) (key.sets < 0 ? (on ? 0 : 1) : key.sets));
            // BASS CUT and ULTRA LO are two ends of one switch
            if (! on && juce::String(key.id) == "b_bassCut") choose("b_ultraLo", 0);
            if (! on && juce::String(key.id) == "b_ultraLo") choose("b_bassCut", 0);
        };
        front.addChildComponent(bassPhotoKeys[i]);
    }

    auto& back = pages[1][stage::back];
    micPos[1] = &addKnob(back, "micPos", 2.72, 1.42, 1.60, 0.31);
    micDist[1] = &addKnob(back, "micDist", 4.42, 1.42, 1.60, 0.31);
    addKnob(back, "b_loCut", 2.72, 0.10, 1.60, 0.31);
    addKnob(back, "b_hiCut", 4.42, 0.10, 1.60, 0.31);
    addKnob(back, "b_width", 2.72, -1.22, 1.60, 0.31);
    back.addAndMakeVisible(switches.add(new PhotoSwitch(processor.parameters, "cabOn", stage::project(4.42, -1.22, 1.65, 0.28, 0.28),
                                                        stage::project(4.42, -1.22, 1.70), 9.0f, colours::red)));

    // Pedals: a gentle compressor and a drive, on their own rendered picture
    {
        auto& board = pages[1][stage::pedals];
        struct PedalKnob { const char* id; float x, y, radius; };
        for (const auto& k : { PedalKnob { "b_compAmt", 437, 268, 50 }, { "b_compLvl", 661, 268, 50 }, { "b_compAtk", 545, 388, 37 },
                               PedalKnob { "b_drvDrive", 1045, 235, 52 }, { "b_drvBlend", 1312, 235, 52 },
                               PedalKnob { "b_drvTone", 1045, 414, 45 }, { "b_drvLevel", 1318, 414, 45 } })
            addPedalKnob(board, k.id, k.x, k.y, k.radius);
        addFootswitch(board, "b_compOn", 540, 675);
        addFootswitch(board, "b_drvOn", 1188, 675);
    }

    bassValveOn.setBounds(576, toolTop + 6, 150, 20);
    const auto valves = processor.parameters.getParameter("b_valve")->getAllValueStrings();
    for (int i = 0; i < valves.size(); ++i)
    {
        auto* b = bassValveKeys.add(new juce::TextButton(valves[i].toUpperCase()));
        b->setBounds(576 + i * 75, toolTop + 30, 70, 30);
        b->onClick = [this, i] { choose("b_valve", (float) i); if (! bassValveOn.getToggleState()) choose("b_valveOn", 1); };
        addChildComponent(b);
        bassTools.push_back(b);
    }
    addChildComponent(bassValveOn);

    cabColumn.setBounds(designWidth - 140, 92, 122, 496);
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
    const auto add = [&](const juce::String& name, int id) { presets.addItem(name, id); presetOrder.push_back(id); };
    add(names[0], 1);
    userPresets = VND_AMPSAudioProcessor::getUserPresetNames(bass);
    if (! userPresets.isEmpty())
    {
        presets.addSectionHeading("MY PRESETS");
        for (int i = 0; i < userPresets.size(); ++i) add(userPresets[i], firstUserId + i);
    }
    presets.addSectionHeading(bass ? "V BASS" : "V AMPS");
    for (int i = bass ? firstBass : 1; i < (bass ? names.size() : firstBass); ++i) add(names[i], i + 1);
    presets.setSelectedId(presetIdNow(), juce::dontSendNotification);
}

void MainPanel::chooseSide(int side)
{
    processor.sideChosen = true;
    if ((side == 1) != processor.isBass()) processor.forgetPreset();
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
    showCabPage(false);
    if (bass) pages[1][stage::back].addAndMakeVisible(cabScreen);
    cabScreen.setBass(bass);
    for (int i = 0; i < viewTabs.size(); ++i) viewTabs[i]->setToggleState(i == view, juce::dontSendNotification);
    pedalsKey.setToggleState(false, juce::dontSendNotification);
    turnLeft.setVisible(true); turnRight.setVisible(true);
    turnRight.setBounds(bass ? designWidth - 196 : designWidth - 58, 318, 44, 44);
    ampList.setVisible(true); chain.setVisible(false);
    for (auto* c : guitarTools) c->setVisible(! bass);
    for (auto* c : bassTools) c->setVisible(bass);
    cabColumn.setVisible(bass);
    guitarKey.setToggleState(! bass, juce::dontSendNotification);
    bassKey.setToggleState(bass, juce::dontSendNotification);
    fillPresets();
    presetShown = -2;
    model = -1;                       // the next picture is put up without a fade
    frameCount = 0;
    startScreen.setBounds(getLocalBounds());
    if (onWidthChange != nullptr) onWidthChange();
    repaint();
}

void MainPanel::showCabPage(bool on)
{
    if (on == cabView.isVisible()) return;
    cabView.setVisible(on);
    picture.setVisible(! on);
    if (on)
    {
        cabView.refresh();
        underCab.clear();
        for (auto* c : getChildren())
            if (c->isVisible() && c != &cabView && c->getY() >= toolTop) underCab.push_back(c);
        for (auto* c : underCab) c->setVisible(false);
        turnLeft.setVisible(false); turnRight.setVisible(false);
    }
    else
    {
        for (auto* c : underCab) c->setVisible(true);
        underCab.clear();
        turnLeft.setVisible(view != stage::pedals); turnRight.setVisible(view != stage::pedals);
    }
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
            for (const char* id : { "b_gain", "b_clean", "b_bass", "b_loMid", "b_mid", "b_hiMid", "b_treble", "b_presence", "b_master",
                                    "b_midFreq", "b_dirty", "b_ultraHi", "b_ultraLo", "b_bassCut", "b_power" }) restart(id);
        if (newModel != model) processor.forgetPreset();
        choose("b_model", (float) (newModel - firstBassPicture));
        return;
    }
    const int cab = (int) processor.parameters.getRawParameterValue("cabType")->load();
    if (cab == vnd::matchingCab(model) && newModel != model) choose("cabType", (float) vnd::matchingCab(newModel));
    if (newModel != model)
    {
        processor.forgetPreset();      // no longer the sound of that preset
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
    pedalsKey.setToggleState(view == stage::pedals, juce::dontSendNotification);
    turnLeft.setVisible(view != stage::pedals); turnRight.setVisible(view != stage::pedals);
    ampList.setVisible(view != stage::pedals); chain.setVisible(view == stage::pedals);
    if (bass) cabColumn.setVisible(view != stage::pedals);
    showCabPage(! bass && view == stage::back);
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
        makeBackdrop();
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
        if (bass)
        {
            for (int i = 0; i < stage::numBassKnobs; ++i)
            {
                const auto spot = stage::bassKnobOnPhoto(model, i);
                bassKnobs[i]->setVisible(spot.radius >= 0);
                if (spot.radius < 0) continue;
                bassKnobs[i]->setFace({}, stage::turning(model));
                bassKnobs[i]->placeOnPhoto({ spot.x, spot.y }, spot.radius);
                bassKnobs[i]->setArc(model == 13 && i < 2 ? juce::Colour(i == 0 ? 0xffff2f55 : 0xff4a6bff) : juce::Colours::transparentBlack);
            }
            const auto& keys = stage::bassKeys(model);
            for (int i = 0; i < 5; ++i)
            {
                bassPhotoKeys[i].setVisible(i < (int) keys.size());
                if (i < (int) keys.size()) bassPhotoKeys[i].setBounds(stage::onStage(keys[(size_t) i]).expanded(4).toNearestInt());
            }
        }
        repaint();
    }
    if (bass)
    {
        const auto& keys = stage::bassKeys(model);
        int lights = 0;
        for (size_t i = 0; i < keys.size(); ++i)
        {
            const bool on = get(keys[i].id) > 0.5f;
            if (keys[i].sets == 0 ? ! on : on) lights |= 1 << i;
        }
        picture.setLights(lights);
    }
    picture.setChannel((int) get("channel"));
    picture.setBright(get("bright") > 0.5f);
    picture.advance(elapsed);

    // The rest does not need every refresh of the screen
    if (frameCount++ % 2 != 0) return;
    cabScreen.refresh();
    if (cabView.isVisible()) cabView.refresh();
    showUpdate();
    for (auto* k : { micPos[0], micDist[0], micPos[1], micDist[1] }) if (k != nullptr && k->isEnabled() == cabScreen.isUsingIR()) { k->setEnabled(! cabScreen.isUsingIR()); k->repaint(); }
    // A session may bring back a preset that was saved after the list was filled
    if (const auto name = processor.getUserPresetName(); name.isNotEmpty() && ! userPresets.contains(name)
        && VND_AMPSAudioProcessor::userPresetExists(name))
        fillPresets();
    if (const int preset = presetIdNow(); preset != presetShown)
    {
        presetShown = preset;
        presets.setSelectedId(preset, juce::dontSendNotification);
    }
    if (const int pitch = (int) get("pitch"); pitch != pitchShown) { pitchShown = pitch; repaint(pitchValue); }
    for (int i = 0; i < qualityKeys.size(); ++i) qualityKeys[i]->setToggleState(i == (int) get("quality"), juce::dontSendNotification);
    {
        const auto lit = [&](const char* id) { return get(id) > 0.5f; };
        if (bass)
        {
            chain.show({ { "COMP", juce::Colour(0xffffb428), lit("b_compOn") }, { "DRIVE", juce::Colour(0xffb06cff), lit("b_drvOn") } });
            picture.setPedals((lit("b_compOn") ? 1 : 0) | (lit("b_drvOn") ? 2 : 0));
        }
        else
        {
        chain.show({ { "OVERDRIVE", juce::Colour(0xffff5b4a), lit("odOn") }, { "DELAY", juce::Colour(0xff38e08a), lit("delayOn") },
                          { "ROOM", juce::Colour(0xff35d0ff), lit("roomOn") } });
        picture.setPedals((lit("odOn") ? 1 : 0) | (lit("delayOn") ? 2 : 0) | (lit("roomOn") ? 4 : 0));
        }
    }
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
    if (const bool open = processor.gateOpen.load(); open != gateLight) { gateLight = open; repaint(272, toolTop + 6, 20, 20); }

    // Tubes warm up with the playing and cool down slowly
    const float wanted = juce::jlimit(0.0f, 1.0f, (juce::Decibels::gainToDecibels(outLevel, -60.0f) + 42.0f) / 36.0f);
    glow += (wanted - glow) * (wanted > glow ? 0.30f : 0.05f);
    // and stay cold with the valves switched off
    const bool hot = processor.parameters.getRawParameterValue(bass ? "b_valveOn" : "valveOn")->load() > 0.5f;
    picture.setGlow(hot ? 0.12f + 0.88f * glow : 0.0f);
}

/** The amp picture far out of focus behind everything, its reflection, and the plate of the toolbar. */
void MainPanel::makeBackdrop()
{
    backdrop = juce::Image(juce::Image::RGB, designWidth, designHeight, true);
    juce::Graphics g(backdrop);
    g.fillAll(colours::ground);
    const auto photo = picture.photo(model);
    const auto soft = photo.rescaled(180, 93, juce::Graphics::highResamplingQuality).rescaled(36, 19, juce::Graphics::highResamplingQuality)
                           .convertedToFormat(juce::Image::RGB);
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    g.drawImage(soft, getLocalBounds().toFloat().expanded(60.0f));
    g.fillAll(juce::Colours::black.withAlpha(0.45f));
    const float scale = 1.08f * (float) stage::width / (float) photo.getWidth(), foot = -10.0f + scale * (float) photo.getHeight();
    g.setOpacity(0.22f);
    g.drawImageTransformed(photo, juce::AffineTransform::scale(scale, -scale).translated(30.0f, 2.0f * foot + 10.0f));
    g.setGradientFill(juce::ColourGradient(juce::Colours::transparentBlack, 0, foot, juce::Colours::black.withAlpha(0.75f), 0, (float) designHeight, false));
    g.fillRect(0.0f, foot, (float) designWidth, (float) designHeight - foot);
    plate(g, toolPlate, 26, 0x9c101012);
}

void MainPanel::paintTop(juce::Graphics& g)
{
    plate(g, logoPlate, 24, 0xc4141416); plate(g, centrePlate, 24, 0xc4141416); plate(g, sidePlate, 24, 0xc4141416);
    g.setColour(juce::Colours::white); g.setFont(uiFont(15, true, 0.08f));
    g.drawText("VND AMPS", logoPlate, juce::Justification::centred);
    g.setColour(juce::Colours::white.withAlpha(0.18f)); g.fillRect(735, 28, 1, 24);
}

void MainPanel::paint(juce::Graphics& g)
{
    if (backdrop.isValid()) g.drawImageAt(backdrop, 0, 0); else g.fillAll(colours::ground);
    if (cabView.isVisible()) return;          // it has its own bar
    g.setColour(juce::Colours::white.withAlpha(0.10f));
    for (int x : dividers) g.fillRect(x, toolTop + 18, 1, 58);

    g.setFont(uiFont(11.5f, true, 0.06f));
    g.setColour(colours::text);
    for (const auto& t : toolTitles) g.drawText(t.text, t.area, juce::Justification::centred);
    g.setFont(uiFont(10.5f, true, 0.05f));
    g.setColour(colours::dim);
    for (const auto& t : toolLabels)
        if (t.side < 0 || t.side == (bass ? 1 : 0)) g.drawText(t.text, t.area, juce::Justification::centred);

    static const char* const valves[] { "", "EL34", "6L6", "EL84" };
    g.drawText("STOCK TUBES OF THIS AMP:  " + juce::String(bass ? "6550" : valves[vnd::stockValve(model)]), 572, toolTop + 74, 300, 16, juce::Justification::centred);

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
    if (gateLight) drawLamp(g, { 282, (float) toolTop + 16 }, 3, colours::green);
    else { g.setColour(juce::Colour(0xff3b3a39)); g.fillEllipse(279, (float) toolTop + 13, 6, 6); }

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
