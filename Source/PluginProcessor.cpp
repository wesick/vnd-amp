#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
constexpr int chunkSize = 32;   // how often knob movements reach the filters
constexpr int knobVersion = 3;  // 2: GAIN travels as in vnd::gainTravel. 3: the bass amp and its two presets are gone

struct Preset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;   // anything not listed goes to its default
};

const std::vector<Preset>& getPresets()
{
    using namespace vnd;
    static const std::vector<Preset> presets
    {
        { "Default", {} },
        { "Rhythm - Poison Tight (drive > 51)", { { "model", us51 }, { "odOn", 1 }, { "odDrive", 0.5f }, { "odTone", 5.5f }, { "odLevel", 7.5f }, { "gain", 5 }, { "bass", 5 }, { "mid", 5 }, { "treble", 5.8f }, { "cabType", 6 }, { "micType", 4 }, { "tight", 70 }, { "gateRel", 45 }, { "palmAmt", 55 } } },
        { "Rhythm - Prog Clarity", { { "model", prog }, { "odOn", 1 }, { "odDrive", 0.5f }, { "odTone", 5 }, { "odLevel", 6.5f }, { "gain", 4 }, { "bass", 5 }, { "mid", 5.8f }, { "treble", 5.8f }, { "cabType", 2 }, { "micType", 5 }, { "tight", 100 }, { "gateThr", -58 }, { "gateRel", 40 }, { "palmAmt", 60 } } },
        { "Rhythm - Hardcore Chug (metal > Rect)", { { "model", rectified }, { "distOn", 1 }, { "distType", 0 }, { "distDrive", 3.5f }, { "distMid", 6.5f }, { "distLevel", 4 }, { "gain", 3.8f }, { "bass", 5.8f }, { "mid", 6.6f }, { "treble", 5 }, { "cabType", 6 }, { "micType", 4 }, { "tight", 90 }, { "gateThr", -56 }, { "gateRel", 35 }, { "palmAmt", 65 } } },
        { "Rhythm - Rectified Wall", { { "model", rectified }, { "odOn", 1 }, { "odDrive", 1 }, { "odLevel", 7 }, { "gain", 5.7f }, { "bass", 4.2f }, { "mid", 5.8f }, { "treble", 5.8f }, { "cabType", 6 }, { "micType", 0 }, { "tight", 80 }, { "palmAmt", 60 } } },
        { "Rhythm - Brit Rock", { { "model", brit }, { "gain", 6.5f }, { "bass", 5 }, { "mid", 7.4f }, { "treble", 5.8f }, { "cabType", 1 }, { "micType", 4 }, { "gateThr", -68 }, { "palmAmt", 35 } } },
        { "Lead - Singing Solo", { { "model", solo }, { "odOn", 1 }, { "odDrive", 3 }, { "odTone", 4.5f }, { "odLevel", 6.5f }, { "gain", 6.6f }, { "bass", 5 }, { "mid", 7.4f }, { "treble", 5 }, { "cabType", 0 }, { "micType", 5 }, { "width", 30 }, { "roomOn", 1 }, { "roomType", 3 }, { "roomMix", 32 }, { "roomDecay", 5 }, { "gateRel", 160 }, { "palmAmt", 30 } } },
        { "Lead - Prog Fluid", { { "model", prog }, { "compOn", 1 }, { "compAmt", 45 }, { "odOn", 1 }, { "odDrive", 2.5f }, { "odLevel", 6.5f }, { "gain", 6 }, { "mid", 8.2f }, { "treble", 4.2f }, { "cabType", 0 }, { "micType", 5 }, { "width", 45 }, { "roomOn", 1 }, { "roomType", 2 }, { "roomMix", 30 }, { "gateRel", 180 }, { "palmAmt", 30 } } },
        { "Clean - Glass Hall", { { "model", clean }, { "compOn", 1 }, { "compAmt", 45 }, { "gain", 4 }, { "treble", 5.8f }, { "cabType", 3 }, { "micType", 3 }, { "gateOn", 0 }, { "palmOn", 0 }, { "width", 40 }, { "tight", 40 }, { "roomOn", 1 }, { "roomType", 3 }, { "roomMix", 35 } } },

        { "VND Style - US 51", { { "model", us51 }, { "cabType", 0 } } },

        { "Clean - Crystal", { { "model", vClean }, { "gain", 4 }, { "bass", 4.2f }, { "mid", 5.8f }, { "treble", 5 }, { "presence", 4.2f }, { "cabType", 25 }, { "micType", 3 }, { "tight", 30 }, { "compOn", 1 }, { "compAmt", 30 }, { "gateOn", 0 }, { "palmOn", 0 }, { "width", 25 }, { "roomOn", 1 }, { "roomType", 2 }, { "roomMix", 22 }, { "roomDecay", 4 } } },
        { "Clean - Edge Of Breakup", { { "model", vClean }, { "gain", 7 }, { "bass", 3.4f }, { "mid", 7.4f }, { "treble", 5 }, { "master", 5.5f }, { "cabType", 27 }, { "micType", 5 }, { "tight", 40 }, { "gateOn", 0 }, { "palmOn", 0 }, { "roomOn", 1 }, { "roomType", 0 }, { "roomMix", 18 } } },
        { "Vrunch - Vintage Crunch", { { "model", vrunch }, { "gain", 6.2f }, { "bass", 5.8f }, { "mid", 6.6f }, { "treble", 5 }, { "master", 5 }, { "cabType", 10 }, { "micType", 5 }, { "tight", 50 }, { "gateThr", -70 }, { "palmAmt", 25 } } },
        { "Vrunch - Doom Stack", { { "model", vrunch }, { "gain", 8.4f }, { "bass", 7.4f }, { "mid", 6.6f }, { "treble", 4.2f }, { "master", 6 }, { "depth", 6.6f }, { "cabType", 24 }, { "micType", 4 }, { "tight", 40 }, { "gateThr", -66 }, { "palmAmt", 35 } } },
        { "Varshal - Rock Rhythm", { { "model", varshal }, { "gain", 6.5f }, { "bass", 5 }, { "mid", 6.6f }, { "treble", 5 }, { "cabType", 8 }, { "micType", 4 }, { "tight", 60 }, { "gateThr", -68 }, { "palmAmt", 35 } } },
        { "Varshal - Hot Lead", { { "model", varshal }, { "odOn", 1 }, { "odDrive", 3 }, { "odTone", 5 }, { "odLevel", 7 }, { "gain", 7 }, { "mid", 7.4f }, { "cabType", 30 }, { "micType", 5 }, { "width", 30 }, { "roomOn", 1 }, { "roomType", 2 }, { "roomMix", 28 }, { "gateRel", 160 }, { "palmAmt", 25 } } },
        { "Veavy - Metal Rhythm", { { "model", veavy }, { "odOn", 1 }, { "odDrive", 0.5f }, { "odTone", 5 }, { "odLevel", 7 }, { "gain", 5.5f }, { "bass", 5 }, { "mid", 5 }, { "treble", 4.2f }, { "presence", 4.2f }, { "depth", 5.8f }, { "cabType", 14 }, { "micType", 4 }, { "tight", 90 }, { "gateThr", -58 }, { "gateRel", 45 }, { "palmAmt", 55 } } },
        { "Vesa - Modern Wall", { { "model", vesa }, { "odOn", 1 }, { "odDrive", 0.5f }, { "odLevel", 7 }, { "gain", 5.5f }, { "bass", 4.2f }, { "mid", 5 }, { "treble", 5.8f }, { "cabType", 12 }, { "micType", 4 }, { "tight", 80 }, { "gateThr", -58 }, { "gateRel", 50 }, { "palmAmt", 60 } } },
        { "Voldano - Big Rhythm", { { "model", voldano }, { "gain", 6.3f }, { "bass", 5 }, { "mid", 5.8f }, { "treble", 4.2f }, { "presence", 3.4f }, { "cabType", 18 }, { "micType", 4 }, { "tight", 75 }, { "gateThr", -62 }, { "gateRel", 60 }, { "palmAmt", 50 } } },
        { "Voldano - Super Lead", { { "model", voldano }, { "gain", 7.9f }, { "bass", 5 }, { "mid", 7.4f }, { "treble", 4.2f }, { "cabType", 16 }, { "micType", 5 }, { "width", 35 }, { "roomOn", 1 }, { "roomType", 3 }, { "roomMix", 30 }, { "gateRel", 180 }, { "palmAmt", 25 } } },
        { "Bass - Crystal Clarity", { { "b_model", 0 }, { "b_blend", 2 }, { "b_drive", 3 }, { "b_compOn", 1 }, { "b_compAmt", 35 }, { "b_cab", 1 } } },
        { "Bass - Picker", { { "b_model", 1 }, { "b_blend", 5 }, { "b_drive", 4 }, { "b_hiMid", 6 }, { "b_compOn", 1 }, { "b_cab", 0 } } },
        { "Bass - Growl", { { "b_model", 2 }, { "b_blend", 6 }, { "b_drive", 5 }, { "b_loMid", 5.5f }, { "b_cab", 0 } } },
        { "Bass - Grit N Smash", { { "b_model", 3 }, { "b_blend", 7 }, { "b_drive", 6 }, { "b_treble", 5.5f }, { "b_cab", 0 }, { "gateThr", -58 } } },
    };
    return presets;
}
}

VND_AMPSAudioProcessor::VND_AMPSAudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "VND_PARAMS", createParameters())
{
    startTimerHz(20);
}

VND_AMPSAudioProcessor::~VND_AMPSAudioProcessor()
{
    stopTimer();
}

juce::AudioProcessorValueTreeState::ParameterLayout VND_AMPSAudioProcessor::createParameters()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    const auto number = [&layout](const char* id, const char* name, float lo, float hi, float def,
                                  const char* unit = "", int decimals = 1, float centre = 0)
    {
        juce::NormalisableRange<float> range(lo, hi);
        if (centre > 0) range.setSkewForCentre(centre);
        const juce::String suffix(unit);
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { id, 1 }, name, range, def,
            juce::AudioParameterFloatAttributes().withLabel(suffix).withStringFromValueFunction(
                [suffix, decimals](float v, int)
                {
                    const auto text = decimals > 0 ? juce::String(v, decimals) : juce::String(juce::roundToInt(v));
                    return suffix.isEmpty() ? text : text + " " + suffix;
                })));
    };
    const auto choice = [&layout](const char* id, const char* name, juce::StringArray items, int def)
    {
        layout.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { id, 1 }, name, items, def));
    };
    const auto toggle = [&layout](const char* id, const char* name, bool def)
    {
        layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { id, 1 }, name, def));
    };

    choice("inMode", "Input Mode", { "Mono (Left)", "Mono (Right)", "Stereo" }, 0);
    number("inGain", "Input", -24, 24, 0, "dB");

    layout.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID { "pitch", 1 }, "Pitch", -4, 4, 0,
        juce::AudioParameterIntAttributes().withLabel("st").withStringFromValueFunction(
            [](int v, int) { return (v > 0 ? "+" : "") + juce::String(v) + " st"; })));
    choice("quality", "Quality", { "x4", "x8" }, 1);

    toggle("gateOn", "Gate On", true);
    number("gateThr", "Gate Threshold", -90, -20, -62, "dB");
    number("gateRel", "Gate Release", 10, 400, 80, "ms", 0, 80);

    choice("model", "Amp", { "VND Clean", "VND Brit", "VND Solo", "VND Prog", "(removed)", "VND US 51", "VND Rectified",
                             "Clean", "Vrunch", "Varshal", "Veavy", "Vesa", "Voldano" }, vnd::varshal);
    toggle("valveOn", "Valve Power On", true);
    choice("valve", "Power Valves", { "Stock", "EL34", "6L6", "EL84" }, vnd::valveStock);
    number("gain", "Gain", 0, 10, 5);
    number("tight", "Tight", 20, 350, 80, "Hz", 0, 100);
    number("bass", "Bass", 0, 10, 5);
    number("mid", "Mid", 0, 10, 5);
    number("treble", "Treble", 0, 10, 5);
    number("presence", "Presence", 0, 10, 5);
    number("depth", "Depth", 0, 10, 5);
    number("master", "Master", 0, 10, 4);
    number("blend", "(not used)", 0, 100, 70, "%", 0);

    toggle("compOn", "Compressor On", false);
    number("compAmt", "Compressor Amount", 0, 100, 40, "%", 0);
    number("compAtk", "Compressor Attack", 1, 60, 15, "ms", 0, 15);
    number("compLvl", "Compressor Level", -12, 12, 0, "dB");

    toggle("odOn", "Overdrive On", false);
    number("odDrive", "Overdrive Drive", 0, 10, 2);
    number("odTone", "Overdrive Tone", 0, 10, 5);
    number("odLevel", "Overdrive Level", 0, 10, 6);

    toggle("distOn", "Distortion On", false);
    choice("distType", "Distortion Type", { "Metal", "Vintage", "Modern", "Muff" }, 0);
    number("distDrive", "Distortion Drive", 0, 10, 5);
    number("distTone", "Distortion Tone", 0, 10, 5);
    number("distMid", "Distortion Mid", 0, 10, 5);
    number("distLevel", "Distortion Level", 0, 10, 5);

    toggle("roomOn", "Room On", false);
    choice("roomType", "Room Type", { "Studio Room", "Chamber", "Plate", "Hall", "Arena" }, 0);
    number("roomMix", "Room Mix", 0, 100, 25, "%", 0);
    number("roomDecay", "Room Decay", 0, 10, 5);

    toggle("palmOn", "Palm Control On", true);
    number("palmAmt", "Palm Control Amount", 0, 100, 50, "%", 0);
    number("palmSens", "Palm Control Sensitivity", 0, 100, 35, "%", 0);
    number("palmFreq", "Palm Control Freq", 70, 250, 120, "Hz", 0, 125);

    toggle("cabOn", "Cab On", true);
    choice("cabSrc", "Cab Source", { "Built-in", "User IR" }, 0);
    choice("cabType", "Cabinet", { "British 4x12 V30", "British 4x12 Greenback", "German 4x12 V30",
                                   "American 2x12 Open", "Bass 8x10", "Bass 4x10 + Tweeter", "American 4x12 Oversized V30",
                                   "2x12 Varshal 1960", "4x12 Varshal 1960",
                                   "2x12 Varshal Vintage", "4x12 Varshal Vintage",
                                   "2x12 Vesa Oversized", "4x12 Vesa Oversized",
                                   "2x12 Vnlg Pro", "4x12 Vnlg Pro",
                                   "2x12 Vrange", "4x12 Vrange",
                                   "2x12 Voldano", "4x12 Voldano",
                                   "2x12 Veavy", "4x12 Veavy",
                                   "2x12 Vogner", "4x12 Vogner",
                                   "2x12 Viezel", "4x12 Viezel",
                                   "2x12 Vender", "4x12 Vender",
                                   "2x12 Valnico Blue", "4x12 Valnico Blue",
                                   "2x12 Vriedman", "4x12 Vriedman" }, 7 + 1);
    choice("micType", "Microphone", { "Dynamic 57", "Dynamic 421", "Ribbon 121", "Condenser 87", "57 + 421", "57 + 121" }, 4);
    number("micPos", "Mic Position", 0, 100, 30, "%", 0);
    number("micDist", "Mic Distance", 0, 100, 10, "%", 0);

    number("loCut", "Low Cut", 20, 250, 70, "Hz", 0, 80);
    number("hiCut", "High Cut", 3000, 20000, 10000, "Hz", 0, 9000);
    number("width", "Width", 0, 100, 0, "%", 0);
    number("output", "Output", -30, 12, 0, "dB");

    // The bass side. Its own knobs, so switching sides never moves a guitar setting
    choice("side", "Instrument", { "Guitar", "Bass" }, 0);
    choice("b_model", "Bass Amp", { "Crystal Clarity", "Picker", "Growl", "Grit N Smash" }, 0);
    number("b_gain", "Bass Gain", 0, 10, 5);
    number("b_blend", "Bass Blend", 0, 10, 5);
    number("b_bass", "Bass Low", 0, 10, 5);
    number("b_loMid", "Bass Lo Mid", 0, 10, 5);
    number("b_hiMid", "Bass Hi Mid", 0, 10, 5);
    number("b_treble", "Bass Treble", 0, 10, 5);
    number("b_drive", "Bass Drive", 0, 10, 4);
    number("b_master", "Bass Master", 0, 10, 5);
    toggle("b_valveOn", "Bass Valve Power On", true);
    choice("b_valve", "Bass Power Valves", { "Stock", "6550", "KT88", "6L6" }, 0);
    choice("b_cab", "Bass Cabinet", { "8x10", "4x10", "1x15", "DI" }, 0);
    number("b_loCut", "Bass Low Cut", 20, 250, 30, "Hz", 0, 80);
    number("b_hiCut", "Bass High Cut", 3000, 20000, 16000, "Hz", 0, 9000);
    number("b_width", "Bass Width", 0, 100, 0, "%", 0);
    toggle("b_compOn", "Bass Compressor On", false);
    number("b_compAmt", "Bass Compressor Amount", 0, 100, 40, "%", 0);
    number("b_compAtk", "Bass Compressor Attack", 1, 60, 15, "ms", 0, 15);
    number("b_compLvl", "Bass Compressor Level", -12, 12, 0, "dB");
    toggle("b_darkOn", "DARK V On", false);
    number("b_darkLevel", "DARK V Level", 0, 10, 5);
    number("b_darkBlend", "DARK V Blend", 0, 10, 6);
    number("b_darkDrive", "DARK V Drive", 0, 10, 4);
    number("b_darkLow", "DARK V Low", 0, 10, 5);
    number("b_darkLoMid", "DARK V Lo Mids", 0, 10, 5);
    number("b_darkHiMid", "DARK V Hi Mids", 0, 10, 5);
    number("b_darkTreble", "DARK V Treble", 0, 10, 5);
    choice("b_darkAttack", "DARK V Attack", { "Cut", "Flat", "Boost" }, 1);
    choice("b_darkGrunt", "DARK V Grunt", { "Cut", "Flat", "Boost" }, 1);
    toggle("b_preOn", "V-AMP 1000 On", false);
    number("b_prePre", "V-AMP Pre", 0, 10, 4);
    number("b_preBuzz", "V-AMP Buzz", 0, 10, 5);
    number("b_prePunch", "V-AMP Punch", 0, 10, 5);
    number("b_preCrunch", "V-AMP Crunch", 0, 10, 5);
    number("b_preDrive", "V-AMP Drive", 0, 10, 4);
    number("b_preLow", "V-AMP Low", 0, 10, 5);
    number("b_preHigh", "V-AMP High", 0, 10, 5);
    number("b_preLevel", "V-AMP Level", 0, 10, 5);

    return layout;
}

bool VND_AMPSAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (in == mono && (out == mono || out == stereo)) || (in == stereo && out == stereo);
}

vnd::AmpSettings VND_AMPSAudioProcessor::readAmpSettings() const
{
    return { value("gain"), value("tight"), value("bass"), value("mid"), value("treble"),
             value("presence"), value("depth"), value("master"), value("blend"),
             value("odOn"), value("odDrive"), value("odTone"), value("odLevel"),
             value("distOn"), value("distDrive"), value("distTone"), value("distMid"), value("distLevel") };
}

vnd::BassSettings VND_AMPSAudioProcessor::readBassSettings() const
{
    return { value("b_gain"), value("b_blend"), value("b_bass"), value("b_loMid"), value("b_hiMid"), value("b_treble"), value("b_drive"), value("b_master"),
             value("b_darkOn"), value("b_darkLevel"), value("b_darkBlend"), value("b_darkDrive"), value("b_darkLow"), value("b_darkLoMid"),
             value("b_darkHiMid"), value("b_darkTreble"), value("b_darkAttack"), value("b_darkGrunt"),
             value("b_preOn"), value("b_prePre"), value("b_preBuzz"), value("b_prePunch"), value("b_preCrunch"), value("b_preDrive"),
             value("b_preLow"), value("b_preHigh"), value("b_preLevel") };
}

void VND_AMPSAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentRate = sampleRate;
    maxBlock = juce::jmax(chunkSize, samplesPerBlock);

    // x4 and x8 at 44.1/48k. Higher session rates need less to reach the same quality
    const int less = sampleRate < 60000 ? 0 : sampleRate < 120000 ? 1 : 2;
    for (int q = 0; q < 2; ++q)
    {
        oversampling[q] = std::make_unique<juce::dsp::Oversampling<float>>(
            (size_t) 2, (size_t) juce::jmax(1, 2 + q - less), juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversampling[q]->initProcessing((size_t) chunkSize);
    }
    qualityNow = (int) value("quality");
    pitch.prepare(sampleRate);
    tuner.prepare(sampleRate);
    updateLatency();

    ampNow = readAmpSettings();
    modelNow = (int) value("model");
    distTypeNow = (int) value("distType");
    valveNow = value("valveOn") > 0.5f ? (int) value("valve") : (int) vnd::valveOff;
    modelFade = 1.0;
    for (auto& a : amps)
    {
        a.prepare(oversampledRate(qualityNow));
        a.update(modelNow, distTypeNow, valveNow, ampNow);
    }
    sideNow = isBass() ? 1 : 0;
    bassModelNow = (int) value("b_model");
    bassValveNow = value("b_valveOn") > 0.5f ? (int) value("b_valve") : (int) vnd::bassValveOff;
    bassNow = readBassSettings();
    for (auto& b : basses)
    {
        b.prepare(oversampledRate(qualityNow));
        b.update(bassModelNow, bassValveNow, bassNow);
    }
    compressor.prepare(sampleRate);
    reverb.prepare(sampleRate);

    gate.prepare(sampleRate);
    palm.prepare(sampleRate);
    widener.prepare(sampleRate);

    work.setSize(2, maxBlock);
    dry.setSize(2, maxBlock);
    gateGains.assign((size_t) maxBlock, 1.0f);
    palmCuts.assign((size_t) maxBlock, 0.0f);
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < 2; ++i) { lowCut[c][i].reset(); highCut[c][i].reset(); }
    lowCutNow = highCutNow = 0;

    for (auto* s : { &inputGain, &outputGain, &width, &cabMix, &compMix, &roomMix, &tunerMute }) s->reset(sampleRate, 0.02);
    inputGain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(value("inGain")));
    outputGain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(value("output")));
    width.setCurrentAndTargetValue(value("width") * 0.008f);
    cabMix.setCurrentAndTargetValue(value("cabOn") > 0.5f ? 1.0f : 0.0f);

    compMix.setCurrentAndTargetValue(value(isBass() ? "b_compOn" : "compOn"));
    roomMix.setCurrentAndTargetValue(0.0f);
    tunerMute.setCurrentAndTargetValue(tunerOn ? 0.0f : 1.0f);

    // Loaded before prepare(), so the very first block already has its cabinet
    cabinetDirty = true;
    updateCabinet();
    cabinet.prepare({ sampleRate, (juce::uint32) maxBlock, 2 });
}

void VND_AMPSAudioProcessor::updateLatency()
{
    const auto& o = oversampling[(size_t) value("quality")];
    if (o == nullptr) return;
    const int wanted = juce::roundToInt(o->getLatencyInSamples())
                     + vnd::PitchShifter::latency((int) value("pitch"), isBass(), currentRate);
    if (wanted != getLatencySamples()) setLatencySamples(wanted);
}

void VND_AMPSAudioProcessor::updateCabinet()
{
    const juce::ScopedLock sl(irLock);

    static const int bassCabs[] { vnd::eightTen, vnd::fourTen, vnd::oneFifteen, vnd::eightTen };       // 8x10, 4x10, 1x15; DI bypasses
    const bool bass = isBass();
    const vnd::CabSettings wanted { bass ? bassCabs[(int) value("b_cab")] : (int) value("cabType"), (int) value("micType"), value("micPos"), value("micDist") };
    const int source = value("cabSrc") > 0.5f && ! userIR.samples.empty() ? 1 : 0;

    if (! cabinetDirty.exchange(false) && source == loadedSource && (source == 1 || wanted == loadedCab))
        return;

    loadedSource = source;
    loadedCab = wanted;

    const double rate = source == 1 ? userIR.rate : currentRate;
    const auto ir = source == 1 ? userIR.samples : vnd::makeCabinetIR(wanted, rate);

    juce::AudioBuffer<float> buffer(1, (int) ir.size());
    buffer.copyFrom(0, 0, ir.data(), (int) ir.size());
    cabinet.loadImpulseResponse(std::move(buffer), rate, juce::dsp::Convolution::Stereo::no,
                                juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
}

void VND_AMPSAudioProcessor::processAmp(int channels, int numSamples)
{
    const auto target = readAmpSettings();
    const int wantedModel = (int) value("model"), wantedType = (int) value("distType"), wantedQuality = (int) value("quality"),
              wantedValve = value("valveOn") > 0.5f ? (int) value("valve") : (int) vnd::valveOff;
    const auto bassTarget = readBassSettings();
    const int wantedSide = isBass() ? 1 : 0, wantedBass = (int) value("b_model"),
              wantedBassValve = value("b_valveOn") > 0.5f ? (int) value("b_valve") : (int) vnd::bassValveOff;
    const auto differs = [&] { return wantedModel != modelNow || wantedType != distTypeNow || wantedQuality != qualityNow || wantedValve != valveNow
                                   || wantedSide != sideNow || wantedBass != bassModelNow || wantedBassValve != bassValveNow; };
    const double knobSpeed = 1.0 - std::exp(-chunkSize / (0.015 * currentRate));
    const double fadeStep = 1.0 / (0.008 * currentRate);

    for (int start = 0; start < numSamples; start += chunkSize)
    {
        const int n = juce::jmin(chunkSize, numSamples - start);

        // Changing amp: fade out, swap, fade in, so there is no click
        const bool swapping = differs();
        if (swapping && modelFade <= 0.0)
        {
            modelNow = wantedModel;
            distTypeNow = wantedType;
            valveNow = wantedValve;
            if (qualityNow != wantedQuality)
            {
                qualityNow = wantedQuality;
                oversampling[qualityNow]->reset();
                for (auto& a : amps) a.prepare(oversampledRate(qualityNow));
                for (auto& b : basses) b.prepare(oversampledRate(qualityNow));
            }
            sideNow = wantedSide;
            bassModelNow = wantedBass;
            bassValveNow = wantedBassValve;
            bassNow = bassTarget;
            for (auto& b : basses) { b.reset(); b.update(bassModelNow, bassValveNow, bassNow); }
            ampNow = target;
            for (auto& a : amps) { a.reset(); a.update(modelNow, distTypeNow, valveNow, ampNow); }
        }
        else if (sideNow == 1 && ! bassNow.closeTo(bassTarget))
        {
            bassNow.moveTowards(bassTarget, knobSpeed);
            for (auto& b : basses) b.update(bassModelNow, bassValveNow, bassNow);
        }
        else if (sideNow == 0 && ! ampNow.closeTo(target))
        {
            ampNow.moveTowards(target, knobSpeed);
            for (auto& a : amps) a.update(modelNow, distTypeNow, valveNow, ampNow);
        }

        auto block = juce::dsp::AudioBlock<float>(work).getSubsetChannelBlock(0, (size_t) channels)
                         .getSubBlock((size_t) start, (size_t) n);
        auto up = oversampling[qualityNow]->processSamplesUp(block);
        for (int c = 0; c < channels; ++c)
        {
            auto* d = up.getChannelPointer((size_t) c);
            if (sideNow == 1)
                for (size_t i = 0; i < up.getNumSamples(); ++i)
                    d[i] = (float) basses[c].process(d[i]);
            else
                for (size_t i = 0; i < up.getNumSamples(); ++i)
                    d[i] = (float) amps[c].process(d[i]);
        }
        oversampling[qualityNow]->processSamplesDown(block);

        const double direction = differs() ? -fadeStep : fadeStep;
        for (int i = start; i < start + n; ++i)
        {
            modelFade = juce::jlimit(0.0, 1.0, modelFade + direction);
            for (int c = 0; c < channels; ++c)
                work.getWritePointer(c)[i] *= (float) modelFade;
        }
    }
}

void VND_AMPSAudioProcessor::processChunk(float* const* out, int numOut, int numSamples)
{
    const int inMode = (int) value("inMode");
    const int numIn = juce::jmin(2, getMainBusNumInputChannels());
    const int channels = inMode == 2 && numIn == 2 && numOut == 2 ? 2 : 1;
    const int firstInput = inMode == 1 && numIn == 2 ? 1 : 0;

    // A bass is all lows by nature, so there the control waits for a much bigger build-up
    const bool bass = isBass();
    palm.set(! bass && value("palmOn") > 0.5f, value("palmAmt"), value("palmFreq"),
             10.0 - 0.16 * value("palmSens") + (modelNow == vnd::bassGrind ? 14.0 : 0.0));

    // Input level, gate and palm mute detection on the clean signal
    gate.set(value("gateOn") > 0.5f, value("gateThr"), value("gateRel"));
    inputGain.setTargetValue(juce::Decibels::decibelsToGain(value("inGain")));
    pitch.set((int) value("pitch"), isBass());
    const bool tuning = tunerOn;
    float peakIn = 0;
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = inputGain.getNextValue();
        float detector = 0;
        double in[2] {};
        for (int c = 0; c < channels; ++c)
        {
            in[c] = out[channels == 2 ? c : firstInput][i] * g;
            if (! std::isfinite(in[c])) in[c] = 0;      // never let a broken plugin before us poison the filters
        }
        if (tuning) tuner.push((float) in[0]);
        pitch.process(in, channels);
        for (int c = 0; c < channels; ++c)
        {
            const float x = (float) in[c];
            work.getWritePointer(c)[i] = x;
            if (std::abs(x) > std::abs(detector)) detector = x;
        }
        peakIn = juce::jmax(peakIn, std::abs(detector));
        gateGains[(size_t) i] = (float) gate.next(detector);
        palmCuts[(size_t) i] = (float) palm.detect(detector);
    }
    if (peakIn > inputPeak.load()) inputPeak = peakIn;
    gateOpen = gate.isOpen();

    // Compressor pedal, both channels share one gain
    compMix.setTargetValue(value(bass ? "b_compOn" : "compOn"));
    if (compMix.isSmoothing() || compMix.getTargetValue() > 0.0f)
    {
        compressor.set(value(bass ? "b_compAmt" : "compAmt"), value(bass ? "b_compAtk" : "compAtk"), value(bass ? "b_compLvl" : "compLvl"));
        for (int i = 0; i < numSamples; ++i)
        {
            const float mix = compMix.getNextValue();
            float loudest = work.getSample(0, i);
            if (channels == 2 && std::abs(work.getSample(1, i)) > std::abs(loudest)) loudest = work.getSample(1, i);
            const float g = 1.0f + mix * ((float) compressor.gainFor(loudest) - 1.0f);
            for (int c = 0; c < channels; ++c) work.getWritePointer(c)[i] *= g;
        }
    }

    processAmp(channels, numSamples);

    for (int c = 0; c < channels; ++c)
        juce::FloatVectorOperations::multiply(work.getWritePointer(c), gateGains.data(), numSamples);
    if (channels == 1)
        work.copyFrom(1, 0, work, 0, 0, numSamples);

    // Cabinet
    const bool direct = bass && (int) value("b_cab") == 3 && value("cabSrc") < 0.5f;
    cabMix.setTargetValue(value("cabOn") > 0.5f && ! direct ? 1.0f : 0.0f);
    for (int c = 0; c < 2; ++c) dry.copyFrom(c, 0, work, c, 0, numSamples);
    {
        auto block = juce::dsp::AudioBlock<float>(work).getSubBlock(0, (size_t) numSamples);
        cabinet.process(juce::dsp::ProcessContextReplacing<float>(block));
    }

    // Mix section
    const double lc = value(bass ? "b_loCut" : "loCut"), hc = value(bass ? "b_hiCut" : "hiCut");
    const double k = 1.0 - std::exp(-numSamples / (0.02 * currentRate));
    const auto glide = [k](double& now, double target)
    {
        if (std::abs(now - target) < 1.0e-9) return false;
        now = now <= 0 || std::abs(target - now) < 0.05 ? target : now + k * (target - now);
        return true;
    };
    if (glide(lowCutNow, lc))
        for (auto& ch : lowCut) { ch[0].highPass(currentRate, lowCutNow, 0.541); ch[1].highPass(currentRate, lowCutNow, 1.307); }
    if (glide(highCutNow, hc))
        for (auto& ch : highCut) { ch[0].lowPass(currentRate, highCutNow, 0.541); ch[1].lowPass(currentRate, highCutNow, 1.307); }

    width.setTargetValue(value(bass ? "b_width" : "width") * 0.008f);
    const bool roomOn = ! bass && value("roomOn") > 0.5f;
    const float roomAmount = value("roomMix") * 0.01f;
    roomMix.setTargetValue(roomOn ? 1.6f * roomAmount * std::sqrt(roomAmount) : 0.0f);
    reverb.set((int) value("roomType"), value("roomDecay"));
    const bool roomActive = roomOn || roomMix.isSmoothing();
    tunerMute.setTargetValue(tuning ? 0.0f : 1.0f);
    outputGain.setTargetValue(juce::Decibels::decibelsToGain(value("output")));

    float peakOut = 0;
    for (int i = 0; i < numSamples; ++i)
    {
        const float mix = cabMix.getNextValue();
        double x[2];
        for (int c = 0; c < 2; ++c)
        {
            x[c] = dry.getSample(c, i) + mix * (work.getSample(c, i) - dry.getSample(c, i));
            x[c] = lowCut[c][1].process(lowCut[c][0].process(x[c]));
            x[c] = highCut[c][1].process(highCut[c][0].process(x[c]));
            x[c] = palm.process(c, x[c], palmCuts[(size_t) i]);
        }
        if (numOut == 2) widener.process(x[0], x[1], width.getNextValue());

        if (roomActive)
        {
            double l = 0, r = 0;
            const double wet = roomMix.getNextValue();
            reverb.process(0.5 * (x[0] + x[1]), l, r);
            x[0] += wet * (numOut == 2 ? l : 0.7 * (l + r));
            x[1] += wet * r;
        }

        const float g = outputGain.getNextValue() * tunerMute.getNextValue();
        for (int c = 0; c < numOut; ++c)
        {
            // Protects ears and speakers: untouched up to -2 dBFS, then rounds off below 0
            double y = x[c] * g;
            if (std::abs(y) > 0.8) y = std::copysign(0.8 + 0.2 * std::tanh((std::abs(y) - 0.8) / 0.2), y);
            out[c][i] = (float) y;
            peakOut = juce::jmax(peakOut, std::abs(out[c][i]));
        }
    }
    if (peakOut > outputPeak.load()) outputPeak = peakOut;
    palmReductionDb = *std::max_element(palmCuts.begin(), palmCuts.begin() + numSamples);
}

void VND_AMPSAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numOut = juce::jmin(2, getMainBusNumOutputChannels());
    if (oversampling[0] == nullptr || numOut == 0) return;

    for (int start = 0; start < buffer.getNumSamples(); start += maxBlock)
    {
        float* channels[2] { buffer.getWritePointer(0, start),
                             buffer.getNumChannels() > 1 ? buffer.getWritePointer(1, start) : nullptr };
        processChunk(channels, numOut, juce::jmin(maxBlock, buffer.getNumSamples() - start));
    }
}

//==============================================================================
juce::StringArray VND_AMPSAudioProcessor::getPresetNames()
{
    juce::StringArray names;
    for (const auto& p : getPresets()) names.add(p.name);
    return names;
}

void VND_AMPSAudioProcessor::applyPreset(int index)
{
    if (! juce::isPositiveAndBelow(index, (int) getPresets().size())) return;
    const auto& preset = getPresets()[(size_t) index];
    currentPreset = index;

    bool bassPreset = false;
    for (const auto& [name, plain] : preset.values) { juce::ignoreUnused(plain); bassPreset = bassPreset || juce::String(name).startsWith("b_"); }
    if (index > 0 && bassPreset != isBass()) return;
    bassPreset = bassPreset || isBass();

    for (auto* p : getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p);
        if (ranged == nullptr) continue;
        const auto id = ranged->getParameterID();
        // Level matching belongs to the player's guitar and interface, not to the preset
        if (id == "inGain" || id == "inMode" || id == "output" || id == "pitch" || id == "quality" || id == "side") continue;
        const bool shared = id.startsWith("gate") || id.startsWith("mic");
        if (! shared && id.startsWith("b_") != bassPreset) continue;

        float v = ranged->getDefaultValue();
        for (const auto& [name, plain] : preset.values)
            if (id == name) v = ranged->convertTo0to1(plain);

        if (std::abs(ranged->getValue() - v) < 1.0e-6f) continue;
        ranged->beginChangeGesture();
        ranged->setValueNotifyingHost(v);
        ranged->endChangeGesture();
    }
}

juce::String VND_AMPSAudioProcessor::loadUserIR(const juce::File& file)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (reader == nullptr || reader->lengthInSamples < 16 || reader->sampleRate <= 0)
        return "This file could not be read as an impulse response.";
    if (reader->lengthInSamples > (juce::int64) (reader->sampleRate * 10.0))
        return "This file is longer than 10 seconds, so it is probably not a cabinet IR.";

    const int length = (int) juce::jmin(reader->lengthInSamples, (juce::int64) (reader->sampleRate * 0.2));
    juce::AudioBuffer<float> buffer(juce::jmax(1, (int) reader->numChannels), length);
    reader->read(&buffer, 0, length, 0, true, true);
    if (buffer.getMagnitude(0, 0, length) < 1.0e-5f)
        return "This impulse response is silent.";

    UserIR ir;
    ir.name = file.getFileNameWithoutExtension();
    ir.path = file.getFullPathName();
    ir.rate = reader->sampleRate;
    ir.samples.assign(buffer.getReadPointer(0), buffer.getReadPointer(0) + length);
    const int fade = juce::jmin(length / 8, (int) (0.01 * ir.rate));
    for (int i = 0; i < fade; ++i) ir.samples[(size_t) (length - 1 - i)] *= (float) i / (float) fade;
    vnd::normaliseIR(ir.samples, ir.rate);

    {
        const juce::ScopedLock sl(irLock);
        userIR = std::move(ir);
        cabinetDirty = true;
    }
    for (const auto* id : { "cabSrc", "cabOn" })
        if (auto* p = parameters.getParameter(id)) p->setValueNotifyingHost(1.0f);
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    return {};
}

void VND_AMPSAudioProcessor::stepUserIR(int direction)
{
    const auto current = getUserIRFile();
    if (! current.getParentDirectory().isDirectory()) return;
    auto files = current.getParentDirectory().findChildFiles(juce::File::findFiles, false, "*.wav;*.aif;*.aiff");
    files.sort();
    const int count = files.size(), at = files.indexOf(current);
    for (int i = 1; i <= count; ++i)     // skip over anything that will not load
        if (loadUserIR(files[(((at + direction * i) % count) + count) % count]).isEmpty()) return;
}

juce::String VND_AMPSAudioProcessor::getUserIRName() const
{
    const juce::ScopedLock sl(irLock);
    return userIR.name;
}

juce::File VND_AMPSAudioProcessor::getUserIRFile() const
{
    const juce::ScopedLock sl(irLock);
    return juce::File::isAbsolutePath(userIR.path) ? juce::File(userIR.path) : juce::File();
}

//==============================================================================
void VND_AMPSAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    state.setProperty("preset", currentPreset.load(), nullptr);
    state.setProperty("knobs", knobVersion, nullptr);
    state.setProperty("sideChosen", sideChosen.load(), nullptr);
    {
        const juce::ScopedLock sl(irLock);
        if (! userIR.samples.empty())
        {
            juce::ValueTree ir("USER_IR");
            ir.setProperty("name", userIR.name, nullptr);
            ir.setProperty("path", userIR.path, nullptr);
            ir.setProperty("rate", userIR.rate, nullptr);
            ir.setProperty("data", juce::MemoryBlock(userIR.samples.data(), userIR.samples.size() * sizeof(float)).toBase64Encoding(), nullptr);
            state.appendChild(ir, nullptr);
        }
    }
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void VND_AMPSAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName(parameters.state.getType())) return;

    auto state = juce::ValueTree::fromXml(*xml);
    currentPreset = state.getProperty("preset", -1);
    sideChosen = (bool) state.getProperty("sideChosen", true);      // older sessions are guitar sessions
    if ((int) state.getProperty("knobs", 1) < 2)
    {
        // The knob goes to where the amp distorts as much as it did
        auto gain = state.getChildWithProperty("id", "gain");
        const auto model = state.getChildWithProperty("id", "model");
        if (gain.isValid() && model.isValid())
            gain.setProperty("value", vnd::knobFromGain((int) model["value"], (double) gain["value"]), nullptr);
    }
    if ((int) state.getProperty("knobs", 1) < 3)      // the bass presets were numbers 9 and 10
        if (const int preset = currentPreset; preset >= 9)
            currentPreset = preset <= 10 ? -1 : preset - 2;
    // A session that used the bass amp opens on the clean one
    if (auto model = state.getChildWithProperty("id", "model"); model.isValid() && (int) model["value"] == vnd::bassGrind)
    {
        model.setProperty("value", (int) vnd::clean, nullptr);
        if (auto cab = state.getChildWithProperty("id", "cabType"); cab.isValid())
            cab.setProperty("value", vnd::matchingCab(vnd::clean), nullptr);
    }
    const auto ir = state.getChildWithName("USER_IR");
    UserIR loaded;
    if (ir.isValid())
    {
        juce::MemoryBlock block;
        const double rate = ir["rate"];
        if (block.fromBase64Encoding(ir["data"].toString()) && rate > 0 && block.getSize() >= 16 * sizeof(float))
        {
            loaded.name = ir["name"].toString();
            loaded.path = ir["path"].toString();
            loaded.rate = rate;
            loaded.samples.resize(block.getSize() / sizeof(float));
            std::memcpy(loaded.samples.data(), block.getData(), loaded.samples.size() * sizeof(float));
        }
        state.removeChild(ir, nullptr);
    }
    {
        const juce::ScopedLock sl(irLock);
        userIR = std::move(loaded);
        cabinetDirty = true;
    }
    parameters.replaceState(state);
}

juce::AudioProcessorEditor* VND_AMPSAudioProcessor::createEditor()
{
    return new VND_AMPSAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VND_AMPSAudioProcessor();
}
