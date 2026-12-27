#pragma once

#include "PluginProcessor.h"
#include "gui/AmpList.h"
#include "gui/Controls.h"
#include "gui/Screens.h"
#include "gui/BassParts.h"
#include "gui/CabView.h"
#include "gui/PresetParts.h"

/** Everything is laid out once at 1410 x 780 and scaled with the window. */
class MainPanel : public juce::Component,
                  public juce::FileDragAndDropTarget
{
public:
    static constexpr int designWidth = 1410, designHeight = 780;

    explicit MainPanel(VND_AMPSAudioProcessor&);
    ~MainPanel() override;

    void paint(juce::Graphics&) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&, int, int) override;

    /** Turns the amp to stage::front, stage::back or stage::pedals. */
    void turnTo(int view);
    void showTuner(bool);
    int widthNow() const { return designWidth; }
    std::function<void()> onWidthChange;
    /** One picture of the animation; the time is in seconds. */
    void animate(double now);
    juce::Component& stagePicture() { return picture; }      // for the tests
    juce::ComboBox& presetList() { return presets; }         // for the tests
    PresetDialog& presetCard() { return presetDialog; }      // for the tests
    void askPresetName();                                    // SAVE AS NEW

private:
    struct Page : juce::Component { Page() { setInterceptsMouseClicks(false, true); } };

    PhotoKnob& addKnob(juce::Component& parent, const char* id, double x, double y, double z, double r);
    void addPedalKnob(juce::Component& board, const char* id, float x, float y, float radius);
    void addFootswitch(juce::Component& board, const char* id, float x, float y);
    PhotoKnob& addToolKnob(juce::Component& parent, const char* id, juce::Point<int> middle, int radius);
    void makeCards();
    /** A drawer over the bar: its module opens it, and only one is open at a time. */
    void makeDrawer(BarModule&, console::Card&, int width);
    void closeDrawers();
    /** The on/off key inside a drawer, the same switch as the lamp in the bar. */
    juce::ToggleButton& addDrawerKey(console::Card&, const char* id);
    void showBar();
    juce::String stockTube() const;
    /** Puts the modules of the bar side by side; the bass has no palm mute. */
    void layOutConsole();
    juce::ComboBox& addCombo(juce::Component& parent, const char* id, juce::Rectangle<int> bounds, bool onPicture);
    void choose(const char* id, float plainValue);
    void updateMeters();
    void showUpdate();
    void stepPreset(int by);
    void chooseAmp(int newModel);
    void showSide(bool bassSide);
    void chooseSide(int side);
    void showPage(int which, bool shown);
    void fillPresets();
    int presetIdNow() const;
    void applyPresetId(int id);
    void savePressed();
    void askRename(const juce::String&);
    void askDelete(const juce::String&);
    void makeBassControls();
    void makeBackdrop();
    /** The guitar's Cab / IR tab takes the whole window under the top row, toolbar included. */
    void showCabPage(bool);
    std::vector<juce::Component*> underCab;
    void paintTop(juce::Graphics&);
    /** The floating plates of the top row, over the picture. */
    struct Glass : juce::Component
    {
        explicit Glass(MainPanel& m) : panel(m) { setInterceptsMouseClicks(false, false); }
        void paint(juce::Graphics& g) override { panel.paintTop(g); }
        MainPanel& panel;
    };

    VND_AMPSAudioProcessor& processor;
    Look look;
    stage::Stage picture;
    Page pages[2][stage::numViews];       // guitar, bass
    CabScreen cabScreen;          // the bass side's
    CabView cabView;              // the guitar side's
    TunerScreen tunerScreen;
    AmpList ampList;
    PedalChain chain;
    Glass top { *this };
    juce::Image backdrop;
    CabColumn cabColumn;
    StartScreen startScreen;
    juce::TextButton guitarKey { "GUITAR" }, bassKey { "BASS" };
    juce::ToggleButton bassValveOn { "ON" };
    APVTS::ButtonAttachment bassValveLink;
    juce::OwnedArray<juce::TextButton> bassValveKeys;
    PhotoKnob* bassKnobs[stage::numBassKnobs] {};
    ChannelKey bassPhotoKeys[5] { ChannelKey("Key 1"), ChannelKey("Key 2"), ChannelKey("Key 3"), ChannelKey("Key 4"), ChannelKey("Key 5") };
    std::vector<juce::Component*> guitarTools, bassTools;
    bool bass = false;
    ValueTag tag;

    juce::OwnedArray<PhotoKnob> knobs;
    juce::OwnedArray<PhotoSwitch> switches;
    juce::OwnedArray<juce::ComboBox> combos;
    juce::OwnedArray<APVTS::ComboBoxAttachment> comboLinks;
    juce::OwnedArray<juce::TextButton> viewTabs, qualityKeys, inputKeys, valveKeys;
    PhotoKnob *micPos[2] {}, *micDist[2] {}, *frontKnobs[stage::numFront] {};
    ChannelKey rhythmKey { "Rhythm" }, leadKey { "Lead" }, brightKey { "Bright" };

    juce::TextButton updateKey;
    vnd::update::State updateShown = vnd::update::State::quiet;

    PresetBox presets;
    std::vector<int> presetOrder;               // the ids of the list, in order
    juce::StringArray userPresets;              // ids from firstUserId
    static constexpr int firstUserId = 1000;
    juce::TextButton previousPreset { "<" }, nextPreset { ">" }, saveKey { "SAVE" };
    PresetDialog presetDialog;
    TurnButton turnLeft { false }, turnRight { true };
    juce::TextButton pedalsKey { "Pedals" };
    juce::ToggleButton gateOn { "ON" }, palmOn { "ON" }, valveOn { "ON" };
    APVTS::ButtonAttachment gateLink, palmLink, valveLink;

    // The bar under the picture
    BarModule gateModule { "Gate settings", "gate", false, true }, palmModule { "Palm mute settings", "palm mute", false, true },
              tubesModule { "Power tube settings", "tubes", false, true }, pitchModule { "Pitch settings", "pitch", true, true },
              tunerModule { "Tuner", "tuner", true, false };
    GearButton settingsGear { "Settings" };
    console::Card gateCard, palmCard, tubesCard, pitchCard, settingsCard;
    struct Drawer { BarModule* module; console::Card* card; };
    std::vector<Drawer> drawers;
    juce::OwnedArray<juce::ToggleButton> drawerKeys;
    juce::OwnedArray<APVTS::ButtonAttachment> drawerLinks;
    juce::TextButton pitchDown { "-1" }, pitchUp { "+1" };
    PhotoKnob* inputKnob = nullptr;
    std::vector<int> seams;
    juce::Rectangle<int> inMeter, palmMeter;

    int model = -1, presetShown = -2, frameCount = 0;
    int view = stage::front;
    double lastTime = -1;
    float inLevel = 0, outLevel = 0, reduction = 0, glow = 0;
    bool gateLight = false;

    juce::VBlankAttachment screenRefresh;
};

class VND_AMPSAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit VND_AMPSAudioProcessorEditor(VND_AMPSAudioProcessor&);
    void resized() override;
    void paint(juce::Graphics& g) override { g.fillAll(colours::ground); }

    MainPanel panel;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VND_AMPSAudioProcessorEditor)
};
