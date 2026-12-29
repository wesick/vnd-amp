#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
constexpr int chunkSize = 32;   // how often knob movements reach the filters
constexpr int knobVersion = 6;  // 2: GAIN travels as in vnd::gainTravel. 3: the old bass amp is gone. 4: the VND style is gone. 5: three new bass amps. 6: x2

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
        { "Clean Vender - Relaxed Blues", { { "model", vender }, { "gain", 6.5f }, { "bass", 4.5f }, { "mid", 6 }, { "hiMid", 5 }, { "treble", 5.5f }, { "spring", 2.5f }, { "master", 6 }, { "cabType", 25 }, { "micType", 5 }, { "gateOn", 0 }, { "palmOn", 0 } } },
        { "Clean Vender - Warm Jazz", { { "model", vender }, { "gain", 4 }, { "bass", 4 }, { "mid", 6.5f }, { "hiMid", 4 }, { "treble", 3.5f }, { "spring", 2 }, { "master", 5 }, { "cabType", 25 }, { "micType", 2 }, { "gateOn", 0 }, { "palmOn", 0 } } },
        { "Clean Vender - Crystal", { { "model", vender }, { "gain", 4 }, { "bright", 1 }, { "bass", 3.5f }, { "mid", 5 }, { "hiMid", 5 }, { "treble", 5.5f }, { "spring", 3 }, { "master", 5 }, { "cabType", 25 }, { "micType", 3 }, { "gateOn", 0 }, { "palmOn", 0 }, { "width", 25 } } },
        { "Clean Vender - Edge Of Breakup", { { "model", vender }, { "gain", 8 }, { "bass", 3 }, { "mid", 7 }, { "hiMid", 6 }, { "treble", 5 }, { "spring", 2 }, { "master", 8 }, { "cabType", 25 }, { "micType", 5 }, { "gateOn", 0 }, { "palmOn", 0 } } },
        { "No Smoking - Fat Crunch", { { "model", noSmoking }, { "gain", 6 }, { "bass", 5 }, { "mid", 6.5f }, { "treble", 5.5f }, { "master", 5 }, { "cabType", 16 }, { "micType", 4 }, { "tight", 60 }, { "gateThr", -68 }, { "palmAmt", 30 } } },
        { "No Smoking - Desert Fuzz Wall", { { "model", noSmoking }, { "gain", 8.5f }, { "bass", 6.5f }, { "mid", 6 }, { "treble", 5 }, { "master", 6 }, { "cabType", 16 }, { "micType", 4 }, { "tight", 45 }, { "gateThr", -64 }, { "palmAmt", 30 } } },
        { "Varshal - Rock Rhythm", { { "model", varshal }, { "gain", 6.5f }, { "bass", 5 }, { "mid", 6.6f }, { "treble", 5 }, { "cabType", 8 }, { "micType", 4 }, { "tight", 60 }, { "gateThr", -68 }, { "palmAmt", 35 } } },
        { "Varshal - Hot Lead", { { "model", varshal }, { "odOn", 1 }, { "odDrive", 3 }, { "odTone", 5 }, { "odLevel", 7 }, { "gain", 7 }, { "mid", 7.4f }, { "cabType", 30 }, { "micType", 5 }, { "width", 30 }, { "roomOn", 1 }, { "roomType", 2 }, { "roomMix", 28 }, { "gateRel", 160 }, { "palmAmt", 25 } } },
        { "Dark Magma - Metal Rhythm", { { "model", magma }, { "odOn", 1 }, { "odDrive", 0.5f }, { "odTone", 5 }, { "odLevel", 6 }, { "gain", 5 }, { "bass", 4 }, { "mid", 5.5f }, { "treble", 5.5f }, { "presence", 5 }, { "master", 3.5f }, { "cabType", 12 }, { "micType", 4 }, { "tight", 90 }, { "gateThr", -58 }, { "gateRel", 45 }, { "palmAmt", 55 } } },
        { "V65 - Stage Metal", { { "model", v65 }, { "odOn", 1 }, { "odDrive", 0.5f }, { "odLevel", 6 }, { "gain", 6 }, { "bass", 5 }, { "mid", 5 }, { "treble", 5 }, { "presence", 5 }, { "depth", 5 }, { "master", 4 }, { "cabType", 20 }, { "micType", 4 }, { "tight", 80 }, { "gateThr", -58 }, { "gateRel", 50 }, { "palmAmt", 60 } } },
        { "Black Waters - Big Rhythm", { { "model", voldano }, { "gain", 6.3f }, { "bass", 5 }, { "mid", 5.8f }, { "treble", 4.2f }, { "presence", 3.4f }, { "cabType", 18 }, { "micType", 4 }, { "tight", 75 }, { "gateThr", -62 }, { "gateRel", 60 }, { "palmAmt", 50 } } },
        { "Black Waters - Super Lead", { { "model", voldano }, { "gain", 7.9f }, { "bass", 5 }, { "mid", 7.4f }, { "treble", 4.2f }, { "cabType", 16 }, { "micType", 5 }, { "width", 35 }, { "roomOn", 1 }, { "roomType", 3 }, { "roomMix", 30 }, { "gateRel", 180 }, { "palmAmt", 25 } } },
        { "Bass - HEY!! Clean", { { "b_model", 0 }, { "b_dirty", 0 }, { "b_compOn", 1 }, { "b_compAmt", 35 }, { "b_cab", 1 } } },
        { "Bass - HEY!! Dirty", { { "b_model", 0 }, { "b_gain", 6 }, { "b_clean", 6 }, { "b_cab", 0 }, { "gateThr", -58 } } },
        { "Bass - Clean AF Classic", { { "b_model", 1 }, { "b_gain", 5.5f }, { "b_ultraLo", 1 }, { "b_cab", 0 } } },
        { "Bass - Grit Mud Grind", { { "b_model", 2 }, { "b_gain", 7 }, { "b_mid", 6 }, { "b_cab", 0 } } },
        { "Bass - BlackDeath Mist", { { "b_model", 3 }, { "b_gain", 6.5f }, { "b_treble", 5.5f }, { "b_cab", 0 }, { "gateThr", -55 } } },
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
    // x2 in the middle: x4 and x8 stay at the two ends, where the automation of older projects has them
    choice("quality", "Quality", { "x4", "x2", "x8" }, qualityX2);

    toggle("gateOn", "Gate On", true);
    number("gateThr", "Gate Threshold", -90, -20, -62, "dB");
    number("gateRel", "Gate Release", 10, 400, 80, "ms", 0, 80);

    choice("model", "Amp", { "(removed)", "(removed) ", "(removed)  ", "(removed)   ", "(removed)    ", "(removed)     ", "(removed)      ",
                             "Clean Vender", "No Smoking", "Varshal", "Dark Magma", "V65", "Black Waters" }, vnd::varshal);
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

    toggle("odOn", "Overdrive On", false);
    number("odDrive", "Overdrive Drive", 0, 10, 2);
    number("odTone", "Overdrive Tone", 0, 10, 5);
    number("odLevel", "Overdrive Level", 0, 10, 6);


    toggle("delayOn", "Delay On", false);
    number("delayTime", "Delay Time", 40, 1000, 350, "ms", 0, 300);
    number("delayFb", "Delay Feedback", 0, 10, 3.5f);
    number("delayMix", "Delay Mix", 0, 100, 30, "%", 0);
    toggle("roomOn", "Room On", false);
    choice("roomType", "Room Type", { "Studio Room", "Chamber", "Plate", "Hall", "Arena" }, 0);
    number("roomMix", "Room Mix", 0, 100, 25, "%", 0);
    number("roomDecay", "Room Decay", 0, 10, 5);

    toggle("palmOn", "Palm Control On", false);      // off until the player wants it; guitar only
    number("palmAmt", "Palm Control Amount", 0, 100, 50, "%", 0);
    number("palmSens", "Palm Control Sensitivity", 0, 100, 35, "%", 0);
    number("palmFreq", "Palm Control Freq", 70, 250, 120, "Hz", 0, 125);

    toggle("cabOn", "Cab On", true);
    choice("cabSrc", "Cab Source", { "Built-in", "User IR" }, 0);
    choice("cabType", "Cabinet", { "British 4x12 V30", "British 4x12 Greenback", "German 4x12 V30",
                                   "American 2x12 Open", "Bass 8x10", "Bass 4x10 + Tweeter", "American 4x12 Oversized V30",
                                   "2x12 Varshal 1960", "4x12 Varshal 1960",
                                   "2x12 Varshal Vintage", "4x12 Varshal Vintage",
                                   "2x12 Dark Magma", "4x12 Dark Magma",
                                   "2x12 Vnlg Pro", "4x12 Vnlg Pro",
                                   "2x12 Vrange", "4x12 Vrange",
                                   "2x12 Voldano", "4x12 Voldano",
                                   "2x12 V65", "4x12 V65",
                                   "2x12 Vogner", "4x12 Vogner",
                                   "2x12 Viezel", "4x12 Viezel",
                                   "2x12 Vender", "4x12 Vender",
                                   "2x12 Valnico Blue", "4x12 Valnico Blue",
                                   "2x12 Vriedman", "4x12 Vriedman" }, 7 + 1);
    choice("micType", "Microphone", { "Dynamic 57", "Dynamic 421", "Ribbon 121", "Condenser 87", "57 + 421", "57 + 121" }, 4);
    number("micPos", "Mic Position", 0, 100, 30, "%", 0);
    number("micDist", "Mic Distance", 0, 100, 10, "%", 0);

    {
        const juce::StringArray names { "Dynamic 57", "Dynamic 421", "Ribbon 121", "Condenser 87", "Flat 609", "Tube 47", "Tube 251" };
        auto second = names;
        second.insert(0, "Off");
        choice("mic1Type", "Mic 1", names, 0);
        choice("mic2Type", "Mic 2", second, 2);          // the 421
        number("mic2Pos", "Mic 2 Position", 0, 100, 30, "%", 0);
        number("mic2Dist", "Mic 2 Distance", 0, 100, 10, "%", 0);
        for (int i = 1; i <= 2; ++i)
        {
            const juce::String id = "mic" + juce::String(i), name = "Mic " + juce::String(i) + " ";
            number((id + "Level").toRawUTF8(), (name + "Level").toRawUTF8(), -24, 12, 0, "dB");
            number((id + "Pan").toRawUTF8(), (name + "Pan").toRawUTF8(), -100, 100, 0, "", 0);
            toggle((id + "Phase").toRawUTF8(), (name + "Phase Flip").toRawUTF8(), false);
            toggle((id + "RoomOn").toRawUTF8(), (name + "Room Send On").toRawUTF8(), false);
            number((id + "Room").toRawUTF8(), (name + "Room Send").toRawUTF8(), -24, 6, -6, "dB");
        }
        choice("micRoomType", "Mic Room", { "Studio Room", "Chamber", "Plate", "Hall", "Arena" }, 0);
    }

    number("loCut", "Low Cut", 20, 250, 70, "Hz", 0, 80);
    number("hiCut", "High Cut", 3000, 20000, 10000, "Hz", 0, 9000);
    number("width", "Width", 0, 100, 0, "%", 0);
    number("output", "Output", -30, 12, 0, "dB");

    // The bass side. Its own knobs, so switching sides never moves a guitar setting
    choice("side", "Instrument", { "Guitar", "Bass" }, 0);
    choice("b_model", "Bass Amp", { "HEY!!", "Clean AF", "Grit Mud", "BlackDeath Mist" }, 0);
    number("b_gain", "Bass Gain", 0, 10, 5);
    number("b_clean", "Bass Clean (Clarity)", 0, 10, 5);
    number("b_bass", "Bass Low", 0, 10, 5);
    number("b_loMid", "Bass Lo Mid", 0, 10, 5);
    number("b_mid", "Bass Middle", 0, 10, 5);
    number("b_hiMid", "Bass Hi Mid", 0, 10, 5);
    number("b_treble", "Bass Treble", 0, 10, 5);
    number("b_presence", "Bass Presence", 0, 10, 5);
    number("b_master", "Bass Master", 0, 10, 5);
    choice("b_midFreq", "Bass Mid Frequency", { "220 Hz", "800 Hz", "3 kHz" }, 1);
    toggle("b_dirty", "Bass Dirty Channel", true);
    toggle("b_ultraHi", "Bass Ultra Hi", false);
    toggle("b_ultraLo", "Bass Ultra Lo", false);
    toggle("b_bassCut", "Bass Cut", false);
    toggle("b_power", "Bass Amp Power", true);
    toggle("b_valveOn", "Bass Valve Power On", true);
    choice("b_valve", "Bass Power Valves", { "Stock", "6550", "KT88", "6L6" }, 0);
    choice("b_cab", "Bass Cabinet", { "8x10", "4x10", "1x15", "DI" }, 0);
    number("b_loCut", "Bass Low Cut", 20, 250, 30, "Hz", 0, 80);
    number("b_hiCut", "Bass High Cut", 3000, 20000, 16000, "Hz", 0, 9000);
    number("b_width", "Bass Width", 0, 100, 0, "%", 0);
    toggle("b_compOn", "Bass Compressor On", false);
    number("b_compAmt", "Bass Compressor Amount", 0, 100, 40, "%", 0);
    number("b_compAtk", "Bass Compressor Attack", 1, 60, 25, "ms", 0, 15);
    number("b_compLvl", "Bass Compressor Level", -12, 12, 0, "dB");
    toggle("b_drvOn", "Bass Drive On", false);
    number("b_drvDrive", "Bass Drive", 0, 10, 4);
    number("b_drvBlend", "Bass Drive Blend", 0, 10, 5);
    number("b_drvTone", "Bass Drive Tone", 0, 10, 5);
    number("b_drvLevel", "Bass Drive Level", 0, 10, 5);
    choice("channel", "Channel", { "Rhythm", "Lead" }, 1);        // for the amps with two channels
    number("drive", "Drive", 0, 10, 0);                          // only on the Dark Magma
    toggle("bright", "Bright", false);                           // these three only on the Clean Vender
    number("hiMid", "High Mid", 0, 10, 5);
    number("spring", "Spring Reverb", 0, 10, 2.5f);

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
             0, 5, 5, 5, 5, value("drive"),      // no distortion pedal
             value("bright"), value("hiMid"), value("spring") };
}

vnd::BassSettings VND_AMPSAudioProcessor::readBassSettings() const
{
    return { value("b_gain"), value("b_clean"), value("b_bass"), value("b_loMid"), value("b_mid"), value("b_hiMid"), value("b_treble"), value("b_presence"), value("b_master"),
             value("b_midFreq"), value("b_dirty"), value("b_ultraHi"), value("b_ultraLo"), value("b_bassCut"), value("b_power"),
             value("b_drvOn"), value("b_drvDrive"), value("b_drvBlend"), value("b_drvTone"), value("b_drvLevel") };
}

void VND_AMPSAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentRate = sampleRate;
    maxBlock = juce::jmax(chunkSize, samplesPerBlock);

    // x2, x4 and x8 at 44.1/48k. Higher session rates need less to reach the same quality
    const int less = sampleRate < 60000 ? 0 : sampleRate < 120000 ? 1 : 2;
    for (int q = 0; q < numQualities; ++q)
    {
        const int doublings = q == qualityX2 ? 1 : q == qualityX4 ? 2 : 3;
        oversampling[q] = std::make_unique<juce::dsp::Oversampling<float>>(
            (size_t) 2, (size_t) juce::jmax(1, doublings - less), juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversampling[q]->initProcessing((size_t) chunkSize);
    }
    qualityNow = (int) value("quality");
    pitch.prepare(sampleRate);
    tuner.prepare(sampleRate);
    updateLatency();

    ampNow = readAmpSettings();
    modelNow = vnd::livingModel((int) value("model"));
    distTypeNow = 0;
    valveNow = value("valveOn") > 0.5f ? (int) value("valve") : (int) vnd::valveOff;
    leadNow = value("channel") > 0.5f;
    modelFade = 1.0;
    for (auto& a : amps)
    {
        a.prepare(oversampledRate(qualityNow));
        a.update(modelNow, distTypeNow, valveNow, leadNow, ampNow);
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
    delay.prepare(sampleRate);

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

    for (auto* s : { &inputGain, &outputGain, &width, &cabMix, &compMix, &roomMix, &delayMix, &tunerMute }) s->reset(sampleRate, 0.02);
    inputGain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(value("inGain")));
    outputGain.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(value("output")));
    width.setCurrentAndTargetValue(value("width") * 0.008f);
    cabMix.setCurrentAndTargetValue(value("cabOn") > 0.5f ? 1.0f : 0.0f);

    compMix.setCurrentAndTargetValue(isBass() ? value("b_compOn") : 0.0f);
    roomMix.setCurrentAndTargetValue(0.0f);
    delayMix.setCurrentAndTargetValue(0.0f);
    tunerMute.setCurrentAndTargetValue(tunerOn ? 0.0f : 1.0f);

    // Loaded before prepare(), so the very first block already has its cabinet
    cabinetDirty = true;
    updateCabinet();
    cabinet.prepare({ sampleRate, (juce::uint32) maxBlock, 2 });
    roomFeed.prepare({ sampleRate, (juce::uint32) maxBlock, 2 });
    micRoom.prepare(sampleRate);
    feed.setSize(2, maxBlock);
    micRoomWas = false;
}

void VND_AMPSAudioProcessor::updateLatency()
{
    const auto& o = oversampling[(size_t) value("quality")];
    if (o == nullptr) return;
    const int wanted = juce::roundToInt(o->getLatencyInSamples())
                     + vnd::PitchShifter::latency((int) value("pitch"), isBass(), currentRate);
    if (wanted != getLatencySamples()) setLatencySamples(wanted);
}

vnd::MicSettings VND_AMPSAudioProcessor::readMic(int number) const
{
    const bool first = number == 1;
    vnd::MicSettings m;
    m.mic = first ? (int) value("mic1Type") : (int) value("mic2Type") - 1;
    m.position = value(first ? "micPos" : "mic2Pos");
    m.distance = value(first ? "micDist" : "mic2Dist");
    m.levelDb = value(first ? "mic1Level" : "mic2Level");
    m.pan = value(first ? "mic1Pan" : "mic2Pan");
    m.flip = value(first ? "mic1Phase" : "mic2Phase") > 0.5f;
    m.toRoom = m.mic >= 0 && value(first ? "mic1RoomOn" : "mic2RoomOn") > 0.5f;
    m.roomDb = value(first ? "mic1Room" : "mic2Room");
    return m;
}

void VND_AMPSAudioProcessor::updateCabinet()
{
    const juce::ScopedLock sl(irLock);

    static const int bassCabs[] { vnd::eightTen, vnd::fourTen, vnd::oneFifteen, vnd::eightTen };       // 8x10, 4x10, 1x15; DI bypasses
    const bool bass = isBass();
    const vnd::CabSettings wanted { bass ? bassCabs[(int) value("b_cab")] : (int) value("cabType"),
                                    bass ? (int) value("micType") : 0, bass ? value("micPos") : 0.0f, bass ? value("micDist") : 0.0f };
    const vnd::MicSettings one = bass ? vnd::MicSettings {} : readMic(1), two = bass ? vnd::MicSettings {} : readMic(2);
    const int source = value("cabSrc") > 0.5f && ! userIR.samples.empty() ? 1 : 0;

    if (! cabinetDirty.exchange(false) && source == loadedSource && (source == 1 || (wanted == loadedCab && one == loadedMics[0] && two == loadedMics[1])))
        return;

    loadedSource = source;
    loadedCab = wanted;
    loadedMics[0] = one;
    loadedMics[1] = two;

    const double rate = source == 1 ? userIR.rate : currentRate;
    const auto load = [rate](juce::dsp::Convolution& into, const std::vector<float>& left, const std::vector<float>* right)
    {
        juce::AudioBuffer<float> buffer(right != nullptr ? 2 : 1, (int) left.size());
        buffer.copyFrom(0, 0, left.data(), (int) left.size());
        if (right != nullptr) buffer.copyFrom(1, 0, right->data(), (int) right->size());
        into.loadImpulseResponse(std::move(buffer), rate, right != nullptr ? juce::dsp::Convolution::Stereo::yes : juce::dsp::Convolution::Stereo::no,
                                 juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
    };

    // The room send belongs to the two microphones: the bass cabinets and the user's own IR have none
    const bool sends = source == 0 && ! bass && (one.toRoom || two.toRoom);
    if (source == 1)     load(cabinet, userIR.samples, nullptr);
    else if (bass)       load(cabinet, vnd::makeCabinetIR(wanted, rate), nullptr);
    else
    {
        const auto mix = vnd::mixMics(wanted.cab, one, two, rate);
        load(cabinet, mix.left, &mix.right);
        if (sends) load(roomFeed, mix.room, nullptr);
    }
    micRoomOn = sends;
}

void VND_AMPSAudioProcessor::processAmp(int channels, int numSamples)
{
    const auto target = readAmpSettings();
    const int wantedModel = vnd::livingModel((int) value("model")), wantedType = 0, wantedQuality = (int) value("quality"),
              wantedValve = value("valveOn") > 0.5f ? (int) value("valve") : (int) vnd::valveOff;
    const bool wantedLead = value("channel") > 0.5f;
    const auto bassTarget = readBassSettings();
    const int wantedSide = isBass() ? 1 : 0, wantedBass = (int) value("b_model"),
              wantedBassValve = value("b_valveOn") > 0.5f ? (int) value("b_valve") : (int) vnd::bassValveOff;
    const auto differs = [&] { return wantedModel != modelNow || wantedType != distTypeNow || wantedLead != leadNow || wantedQuality != qualityNow || wantedValve != valveNow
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
            leadNow = wantedLead;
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
            for (auto& a : amps) { a.reset(); a.update(modelNow, distTypeNow, valveNow, leadNow, ampNow); }
        }
        else if (sideNow == 1 && ! bassNow.closeTo(bassTarget))
        {
            bassNow.moveTowards(bassTarget, knobSpeed);
            for (auto& b : basses) b.update(bassModelNow, bassValveNow, bassNow);
        }
        else if (sideNow == 0 && ! ampNow.closeTo(target))
        {
            ampNow.moveTowards(target, knobSpeed);
            for (auto& a : amps) a.update(modelNow, distTypeNow, valveNow, leadNow, ampNow);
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
             10.0 - 0.16 * value("palmSens"));

    // Input level, gate and palm mute detection on the clean signal
    gate.set(value("gateOn") > 0.5f, value("gateThr"), value("gateRel"), bass, bass ? vnd::GateFeel {} : vnd::gateFeel(modelNow, leadNow, ampNow.gain));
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
    compMix.setTargetValue(bass ? value("b_compOn") : 0.0f);      // the guitar has no compressor
    if (compMix.isSmoothing() || compMix.getTargetValue() > 0.0f)
    {
        compressor.set(value("b_compAmt"), value("b_compAtk"), value("b_compLvl"));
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
        // What the microphones send to the room is picked up from the same speaker
        if (micRoomOn && ! bass && value("cabOn") > 0.5f)
        {
            for (int c = 0; c < 2; ++c) feed.copyFrom(c, 0, work, c, 0, numSamples);
            auto send = juce::dsp::AudioBlock<float>(feed).getSubBlock(0, (size_t) numSamples);
            roomFeed.process(juce::dsp::ProcessContextReplacing<float>(send));
            micRoom.set((int) value("micRoomType"), 5.0);
            micRoomNow = true;
        }
        else
        {
            if (micRoomNow) { micRoom.clear(); roomFeed.reset(); }
            micRoomNow = false;
        }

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
    const bool delayOn = ! bass && value("delayOn") > 0.5f;
    delayMix.setTargetValue(delayOn ? value("delayMix") * 0.01f : 0.0f);
    delay.set(value("delayTime"), value("delayFb"));
    const bool delayActive = delayOn || delayMix.isSmoothing();
    if (! delayActive && delayWas) delay.clear();          // switched on again, it starts from silence
    delayWas = delayActive;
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

        if (delayActive)            // in front of the room, so that the echoes stand in it too
        {
            const double echo = delayMix.getNextValue() * delay.process(0.5 * (x[0] + x[1]));
            x[0] += echo;
            x[1] += echo;
        }

        if (roomActive)
        {
            double l = 0, r = 0;
            const double wet = roomMix.getNextValue();
            reverb.process(0.5 * (x[0] + x[1]), l, r);
            x[0] += wet * (numOut == 2 ? l : 0.7 * (l + r));
            x[1] += wet * r;
        }

        if (micRoomNow)
        {
            double l = 0, r = 0;
            micRoom.process(0.5 * (feed.getSample(0, i) + feed.getSample(1, i)), l, r);
            x[0] += numOut == 2 ? l : 0.7 * (l + r);
            x[1] += r;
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

/** The two microphones (mic1Type, mic2Type) that the old single switch stood for. */
static std::array<int, 2> micsOfSwitch(int old)
{
    if (old == 4) return { 0, 2 };       // 57 + 421
    if (old == 5) return { 0, 3 };       // 57 + 121
    return { juce::jlimit(0, 3, old), 0 };
}

/** Whether a parameter belongs to a preset of the guitar side or of the bass side. The gate, the position of the first
    microphone and the cabinet's switch and source serve both. */
static bool partOfSide(const juce::String& id, bool bass)
{
    if (id.startsWith("gate") || id == "micPos" || id == "micDist" || id == "cabOn" || id == "cabSrc") return true;
    if (id == "micType") return bass;                    // the guitar has mic1Type and mic2Type
    if (id.startsWith("mic")) return ! bass;
    return id.startsWith("b_") == bass;
}

void VND_AMPSAudioProcessor::readMicAngles(const juce::ValueTree& state)
{
    // Older projects and presets have none: the microphones stand where they always did
    micAngle[0] = (float) state.getProperty("mic1Angle", usualMicAngle[0]);
    micAngle[1] = (float) state.getProperty("mic2Angle", usualMicAngle[1]);
}

void VND_AMPSAudioProcessor::applyPreset(int index)
{
    if (! juce::isPositiveAndBelow(index, (int) getPresets().size())) return;
    const auto& preset = getPresets()[(size_t) index];
    currentPreset = index;
    setUserPresetName({});

    bool bassPreset = false;
    for (const auto& [name, plain] : preset.values) { juce::ignoreUnused(plain); bassPreset = bassPreset || juce::String(name).startsWith("b_"); }
    if (index > 0 && bassPreset != isBass()) return;
    bassPreset = bassPreset || isBass();
    if (! bassPreset) readMicAngles({});

    for (auto* p : getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p);
        if (ranged == nullptr) continue;
        const auto id = ranged->getParameterID();
        // Level matching belongs to the player's guitar and interface, not to the preset
        if (id == "inGain" || id == "inMode" || id == "output" || id == "pitch" || id == "quality" || id == "side") continue;
        if (! partOfSide(id, bassPreset)) continue;

        float v = ranged->getDefaultValue();
        for (const auto& [name, plain] : preset.values)
        {
            if (id == name) v = ranged->convertTo0to1(plain);
            if (juce::String(name) == "micType" && (id == "mic1Type" || id == "mic2Type"))
                v = ranged->convertTo0to1((float) micsOfSwitch((int) plain)[id == "mic1Type" ? 0 : 1]);
        }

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
juce::ValueTree VND_AMPSAudioProcessor::writeState()
{
    auto state = parameters.copyState();
    state.setProperty("preset", currentPreset.load(), nullptr);
    state.setProperty("knobs", knobVersion, nullptr);
    state.setProperty("sideChosen", sideChosen.load(), nullptr);
    state.setProperty("userPreset", getUserPresetName(), nullptr);
    state.setProperty("mic1Angle", micAngle[0].load(), nullptr);
    state.setProperty("mic2Angle", micAngle[1].load(), nullptr);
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
    return state;
}

void VND_AMPSAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (auto xml = writeState().createXml()) copyXmlToBinary(*xml, destData);
}

void VND_AMPSAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName(parameters.state.getType())) return;

    auto state = juce::ValueTree::fromXml(*xml);
    currentPreset = state.getProperty("preset", -1);
    sideChosen = (bool) state.getProperty("sideChosen", true);      // older sessions are guitar sessions
    setUserPresetName(state.getProperty("userPreset", "").toString());
    readMicAngles(state);
    auto loaded = readState(state);
    {
        const juce::ScopedLock sl(irLock);
        userIR = std::move(loaded);
        cabinetDirty = true;
    }
    parameters.replaceState(state);
}

VND_AMPSAudioProcessor::UserIR VND_AMPSAudioProcessor::readState(juce::ValueTree& state)
{
    if ((int) state.getProperty("knobs", 1) < 2)
    {
        // The knob goes to where the amp distorts as much as it did
        auto gain = state.getChildWithProperty("id", "gain");
        const auto model = state.getChildWithProperty("id", "model");
        if (gain.isValid() && model.isValid())
            gain.setProperty("value", vnd::knobFromGain((int) model["value"], (double) gain["value"]), nullptr);
    }
    // The four bass amps before these: their numbers mean other amps now
    if ((int) state.getProperty("knobs", 1) < 5)
        if (auto model = state.getChildWithProperty("id", "b_model"); model.isValid())
        {
            if ((bool) (state.getChildWithProperty("id", "side").getProperty("value", 0.0).operator double() > 0.5)) currentPreset = -1;
            model.setProperty("value", 0, nullptr);
        }
    if ((int) state.getProperty("knobs", 1) < 4)      // presets have left the list since: the numbers no longer fit
        currentPreset = -1;
    // An amp that is gone: the nearest one takes its place, with its cabinet if it had its own
    if (auto model = state.getChildWithProperty("id", "model"); model.isValid())
    {
        const int old = (int) model["value"], now = vnd::livingModel(old);
        if (now != old)
        {
            model.setProperty("value", now, nullptr);
            if (auto cab = state.getChildWithProperty("id", "cabType"); cab.isValid() && (int) cab["value"] == vnd::matchingCab(old))
                cab.setProperty("value", vnd::matchingCab(now), nullptr);
            currentPreset = -1;
        }
    }
    // Before x2 there were only x4 (0) and x8 (1), and x8 was what a new plugin had
    if ((int) state.getProperty("knobs", 1) < 6)
    {
        auto quality = state.getChildWithProperty("id", "quality");
        if (! quality.isValid())
        {
            quality = juce::ValueTree("PARAM");
            quality.setProperty("id", "quality", nullptr);
            quality.setProperty("value", 1, nullptr);
            state.appendChild(quality, nullptr);
        }
        quality.setProperty("value", (double) quality["value"] > 0.5 ? (int) qualityX8 : (int) qualityX4, nullptr);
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
    // Sessions from before there were two microphones
    if (! state.getChildWithProperty("id", "mic1Type").isValid())
    {
        const auto saved = [&state](const char* id, double otherwise)
        {
            const auto child = state.getChildWithProperty("id", id);
            return child.isValid() ? (double) child["value"] : otherwise;
        };
        const auto put = [&state](const char* id, double v)
        {
            auto child = state.getChildWithProperty("id", id);
            if (! child.isValid())
            {
                child = juce::ValueTree("PARAM");
                child.setProperty("id", id, nullptr);
                state.appendChild(child, nullptr);
            }
            child.setProperty("value", v, nullptr);
        };
        const auto mics = micsOfSwitch((int) saved("micType", 4));
        put("mic1Type", mics[0]);
        put("mic2Type", mics[1]);
        put("mic2Pos", saved("micPos", 30));
        put("mic2Dist", saved("micDist", 10));
    }
    return loaded;
}

//==============================================================================
namespace
{
juce::File presetFolderOverride;
const char* const presetEnding = ".vndpreset";

juce::File presetFile(const juce::String& cleanName)
{
    return VND_AMPSAudioProcessor::userPresetFolder().getChildFile(cleanName + presetEnding);
}
}

juce::File VND_AMPSAudioProcessor::userPresetFolder()
{
    if (presetFolderOverride != juce::File()) return presetFolderOverride;
    auto base = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile("Application Support");
   #endif
    return base.getChildFile("VND").getChildFile("VND AMPS").getChildFile("Presets");
}

void VND_AMPSAudioProcessor::setUserPresetFolder(const juce::File& folder) { presetFolderOverride = folder; }

juce::String VND_AMPSAudioProcessor::cleanPresetName(const juce::String& typed)
{
    auto name = juce::File::createLegalFileName(typed.trim()).substring(0, 40).trim();
    while (name.endsWithChar('.') || name.startsWithChar('.')) name = name.trimCharactersAtStart(".").trimCharactersAtEnd(".").trim();
    // Names that Windows keeps for itself
    const auto stem = name.upToFirstOccurrenceOf(".", false, false).toUpperCase();
    if (juce::StringArray { "CON", "PRN", "AUX", "NUL" }.contains(stem)
        || (stem.length() == 4 && (stem.startsWith("COM") || stem.startsWith("LPT")) && juce::CharacterFunctions::isDigit(stem[3])))
        return {};
    return name;
}

bool VND_AMPSAudioProcessor::userPresetExists(const juce::String& name)
{
    const auto clean = cleanPresetName(name);
    return clean.isNotEmpty() && presetFile(clean).existsAsFile();
}

juce::StringArray VND_AMPSAudioProcessor::getUserPresetNames(bool bassSide)
{
    juce::StringArray names;
    for (const auto& file : userPresetFolder().findChildFiles(juce::File::findFiles, false, juce::String("*") + presetEnding))
    {
        const auto xml = juce::parseXML(file);
        if (xml == nullptr || ! xml->hasTagName("VND_PARAMS")) continue;
        bool isBassPreset = false;
        for (const auto* child : xml->getChildWithTagNameIterator("PARAM"))
            if (child->getStringAttribute("id") == "side") isBassPreset = child->getDoubleAttribute("value") > 0.5;
        // The file name is what counts, so that a file renamed by hand still loads
        if (isBassPreset == bassSide) names.add(file.getFileNameWithoutExtension());
    }
    names.sortNatural();
    return names;
}

juce::String VND_AMPSAudioProcessor::getUserPresetName() const
{
    const juce::ScopedLock sl(irLock);
    return userPresetName;
}

void VND_AMPSAudioProcessor::setUserPresetName(const juce::String& name)
{
    const juce::ScopedLock sl(irLock);
    userPresetName = name;
}

juce::String VND_AMPSAudioProcessor::saveUserPreset(const juce::String& typed)
{
    const auto name = cleanPresetName(typed);
    if (name.isEmpty()) return "Please type a different name.";
    if (userPresetFolder().createDirectory().failed()) return "The presets folder could not be made.";

    const auto before = getUserPresetName();
    const int factory = currentPreset.load();
    currentPreset = -1;
    setUserPresetName(name);
    const auto xml = writeState().createXml();
    if (xml == nullptr || ! xml->writeTo(presetFile(name)))
    {
        currentPreset = factory;
        setUserPresetName(before);
        return "The preset could not be saved.";
    }
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    return {};
}

juce::String VND_AMPSAudioProcessor::loadUserPreset(const juce::String& name)
{
    const juce::String failed("This preset could not be read.");
    const auto xml = juce::parseXML(presetFile(name));
    if (xml == nullptr || ! xml->hasTagName(parameters.state.getType())) return failed;
    auto state = juce::ValueTree::fromXml(*xml);
    auto ir = readState(state);

    const auto side = state.getChildWithProperty("id", "side");
    const bool bassPreset = side.isValid() && (double) side["value"] > 0.5;
    if (bassPreset != isBass()) return failed;
    if (! ir.samples.empty())
    {
        const juce::ScopedLock sl(irLock);
        userIR = std::move(ir);
        cabinetDirty = true;
    }
    if (! bassPreset) readMicAngles(state);

    for (auto* p : getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p);
        if (ranged == nullptr) continue;
        const auto id = ranged->getParameterID();
        // These belong to the guitar, the interface and the computer, not to the sound
        if (id == "inGain" || id == "inMode" || id == "quality" || id == "side") continue;
        if (id != "output" && id != "pitch" && ! partOfSide(id, bassPreset)) continue;

        // A knob that did not exist when the preset was saved goes to its default
        const auto child = state.getChildWithProperty("id", id);
        const float v = child.isValid() ? ranged->convertTo0to1((float) (double) child["value"]) : ranged->getDefaultValue();
        if (std::abs(ranged->getValue() - v) < 1.0e-6f) continue;
        ranged->beginChangeGesture();
        ranged->setValueNotifyingHost(v);
        ranged->endChangeGesture();
    }
    currentPreset = -1;
    setUserPresetName(name);
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    return {};
}

juce::String VND_AMPSAudioProcessor::renameUserPreset(const juce::String& from, const juce::String& typed)
{
    const auto name = cleanPresetName(typed);
    if (name.isEmpty()) return "Please type a different name.";
    const auto source = presetFile(from), target = presetFile(name);
    if (! source.existsAsFile()) return "This preset is no longer there.";
    if (source != target && target.existsAsFile()) return "There is already a preset with this name.";
    // Through a third name, so that changing only capital letters works too
    const auto between = source.getSiblingFile("renaming.tmp");
    if (! source.moveFileTo(between)) return "The preset could not be renamed.";
    if (! between.moveFileTo(target)) { between.moveFileTo(source); return "The preset could not be renamed."; }
    if (getUserPresetName() == from) setUserPresetName(name);
    return {};
}

juce::String VND_AMPSAudioProcessor::deleteUserPreset(const juce::String& name)
{
    const auto file = presetFile(name);
    if (file.existsAsFile() && ! file.moveToTrash() && ! file.deleteFile()) return "The preset could not be deleted.";
    if (getUserPresetName() == name) setUserPresetName({});
    return {};
}

juce::AudioProcessorEditor* VND_AMPSAudioProcessor::createEditor()
{
    return new VND_AMPSAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VND_AMPSAudioProcessor();
}
