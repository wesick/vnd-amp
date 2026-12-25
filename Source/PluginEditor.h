#pragma once

#include "PluginProcessor.h"
#include "gui/AmpList.h"
#include "gui/Controls.h"
#include "gui/Screens.h"
#include "gui/BassParts.h"

/** Everything is laid out once at 1540 x 780 and scaled with the window. */
class MainPanel : public juce::Component,
                  public juce::FileDragAndDropTarget
{
public:
    static constexpr int barHeight = 54, toolHeight = 109, listWidth = 210,
                         designWidth = listWidth + stage::width, designHeight = barHeight + stage::height + toolHeight;

    explicit MainPanel(VND_AMPSAudioProcessor&);
    ~MainPanel() override;

    void paint(juce::Graphics&) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&, int, int) override;

    /** Turns the amp to stage::front, stage::back or stage::pedals. */
    void turnTo(int view);
    void showTuner(bool);
    /** The guitar window, or the wider bass window with its cabinet column. */
    int widthNow() const { return designWidth + (bass ? CabColumn::width : 0); }
    std::function<void()> onWidthChange;
    /** One picture of the animation; the time is in seconds. */
    void animate(double now);
    juce::Component& stagePicture() { return picture; }      // for the tests

private:
    struct Page : juce::Component { Page() { setInterceptsMouseClicks(false, true); } };

    PhotoKnob& addKnob(juce::Component& parent, const char* id, double x, double y, double z, double r);
    PhotoKnob& addToolKnob(const char* id, const juce::String& name, int x);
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
    void makeBassControls();

    VND_AMPSAudioProcessor& processor;
    Look look;
    stage::Stage picture;
    Page pages[2][stage::numViews];       // guitar, bass
    CabScreen cabScreen;
    TunerScreen tunerScreen;
    AmpList ampList;
    CabColumn cabColumn;
    StartScreen startScreen;
    juce::TextButton guitarKey { "GUITAR" }, bassKey { "BASS" };
    juce::ToggleButton compOn { "COMPRESSOR" }, bassValveOn { "VALVE POWER" };
    APVTS::ButtonAttachment compLink, bassValveLink;
    juce::OwnedArray<juce::TextButton> bassValveKeys;
    std::vector<juce::Component*> guitarTools, bassTools;
    bool bass = false;
    ValueTag tag;

    juce::OwnedArray<PhotoKnob> knobs;
    juce::OwnedArray<PhotoSwitch> switches;
    juce::OwnedArray<juce::ComboBox> combos;
    juce::OwnedArray<APVTS::ComboBoxAttachment> comboLinks;
    juce::OwnedArray<juce::TextButton> viewTabs, qualityKeys, valveKeys;
    PhotoKnob *micPos[2] {}, *micDist[2] {}, *frontKnobs[stage::numFront] {};
    ChannelKey rhythmKey { "Rhythm" }, leadKey { "Lead" }, brightKey { "Bright" };
    juce::Image toolKnob;

    juce::TextButton updateKey;
    vnd::update::State updateShown = vnd::update::State::quiet;

    juce::ComboBox presets;
    std::vector<int> presetOrder;
    juce::TextButton previousPreset { "<" }, nextPreset { ">" };
    TurnButton turnLeft { false }, turnRight { true };
    PedalsButton pedalsKey;
    juce::ToggleButton gateOn { "NOISE GATE" }, palmOn { "PALM MUTE" }, valveOn { "VALVE POWER" };
    APVTS::ButtonAttachment gateLink, palmLink, valveLink;
    juce::TextButton pitchDown { "-" }, pitchUp { "+" }, tunerKey { "TUNE" };
    struct ToolLabel { juce::String text; juce::Rectangle<int> area; int side = -1; };     // -1: both
    std::vector<ToolLabel> toolLabels, toolTitles;
    std::vector<int> dividers;

    int model = -1, pitchShown = 99, presetShown = -2, frameCount = 0;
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
