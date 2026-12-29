#pragma once

#include <JuceHeader.h>
#include "dsp/AmpModel.h"
#include "dsp/BassRig.h"
#include "dsp/Cabinet.h"
#include "dsp/Dynamics.h"
#include "dsp/Pitch.h"
#include "dsp/Delay.h"
#include "dsp/Reverb.h"
#include "update/Updater.h"

class VND_AMPSAudioProcessor : public juce::AudioProcessor,
                               private juce::Timer
{
public:
    juce::SharedResourcePointer<vnd::update::Updater> updater;      // one for all the open amps; a download outlives the window

    VND_AMPSAudioProcessor();
    ~VND_AMPSAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "VND AMPS"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // Presets and impulse responses, called from the editor
    static juce::StringArray getPresetNames();
    void applyPreset(int index);

    // The player's own presets: one file each, outside the plugin, so they survive updates
    static juce::File userPresetFolder();
    /** For the tests only: keeps them away from the real presets. */
    static void setUserPresetFolder(const juce::File&);
    /** The names of the saved presets of the guitar or the bass side, in alphabetical order. */
    static juce::StringArray getUserPresetNames(bool bassSide);
    /** The name as it will be saved, or empty if it cannot be used. */
    static juce::String cleanPresetName(const juce::String&);
    static bool userPresetExists(const juce::String& name);
    /** These return an empty string, or a message for the user. Saving replaces a preset of the same name. */
    juce::String saveUserPreset(const juce::String& name);
    juce::String loadUserPreset(const juce::String& name);
    juce::String renameUserPreset(const juce::String& from, const juce::String& to);
    juce::String deleteUserPreset(const juce::String& name);
    /** The saved preset that is loaded now, or empty. */
    juce::String getUserPresetName() const;
    /** Which way microphone 1 or 2 of the Cab tab stands from the middle of its speaker (m is 0 or 1), in radians:
        0 is to the right, negative is up. The sound follows only the distance from the middle, so this is not a
        parameter; projects and presets keep it so that the microphones are found where they were put. */
    float getMicAngle(int m) const { return micAngle[m].load(); }
    void setMicAngle(int m, float radians) { micAngle[m] = radians; }
    static constexpr float usualMicAngle[2] { -2.858f, -0.988f };
    /** The sound no longer belongs to any preset. */
    void forgetPreset() { currentPreset = -1; setUserPresetName({}); }

    /** Loads a WAV/AIFF impulse response and switches the cabinet to it.
        Returns an empty string, or a message for the user. */
    juce::String loadUserIR(const juce::File&);
    /** Next/previous IR in the folder of the current one. */
    void stepUserIR(int direction);
    juce::String getUserIRName() const;
    juce::File getUserIRFile() const;

    /** Rebuilds the cabinet if its settings changed (timer, or directly in tests). */
    void updateCabinet();
    /** Microphone 1 or 2 of the guitar cabinet, as set now. */
    vnd::MicSettings readMic(int number) const;
    /** Tells the host when quality or pitch changed the delay (timer, or directly in tests). */
    void updateLatency();

    /** The oversampling, in the order of its parameter. */
    enum Quality { qualityX4, qualityX2, qualityX8, numQualities };

    juce::AudioProcessorValueTreeState parameters;

    std::atomic<float> inputPeak { 0 }, outputPeak { 0 }, palmReductionDb { 0 };
    std::atomic<bool> gateOpen { false };

    /** While on, the output is silent. Not part of the session, so nobody opens a muted project. */
    std::atomic<bool> tunerOn { false };
    vnd::Tuner tuner;
    std::atomic<int> currentPreset { -1 };
    /** False only for a plugin that was just added: its window asks GUITAR or BASS. */
    std::atomic<bool> sideChosen { false };
    bool isBass() const { return value("side") > 0.5f; }

    /** Loudest input to the output stage since the last call, for calibration. */
    double takePeakDrive() { return std::exchange(amps[0].circuit.peakDrive, 0.0); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameters();
    void timerCallback() override { updateCabinet(); updateLatency(); }
    float value(const char* id) const { return parameters.getRawParameterValue(id)->load(); }
    vnd::AmpSettings readAmpSettings() const;
    vnd::BassSettings readBassSettings() const;
    void processChunk(float* const* out, int numOut, int numSamples);
    void processAmp(int numAmpChannels, int numSamples);

    double currentRate = 48000;
    int maxBlock = 512;

    vnd::NoiseGate gate;
    vnd::PalmControl palm;
    vnd::Widener widener;
    vnd::AmpChannel amps[2];
    vnd::AmpSettings ampNow;
    vnd::Compressor compressor;
    vnd::RoomReverb reverb;
    vnd::EchoDelay delay;
    bool delayWas = false;
    int modelNow = -1, distTypeNow = 0, valveNow = 0;
    bool leadNow = true;
    vnd::BassChannel basses[2];
    vnd::BassSettings bassNow;
    int sideNow = 0, bassModelNow = 0, bassValveNow = 0;
    double modelFade = 1.0;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling[numQualities];
    int qualityNow = qualityX2;
    vnd::PitchShifter pitch;
    double oversampledRate(int quality) const { return currentRate * (double) oversampling[quality]->getOversamplingFactor(); }

    juce::dsp::Convolution cabinet, roomFeed;
    vnd::RoomReverb micRoom;
    juce::AudioBuffer<float> feed;
    vnd::MicSettings loadedMics[2];
    bool micRoomNow = false, micRoomWas = false;
    std::atomic<bool> micRoomOn { false };
    juce::AudioBuffer<float> work;
    std::vector<float> gateGains, palmCuts;
    vnd::Biquad lowCut[2][2], highCut[2][2];
    double lowCutNow = 0, highCutNow = 0;
    juce::SmoothedValue<float> inputGain, outputGain, width, cabMix, compMix, roomMix, delayMix, tunerMute;
    juce::AudioBuffer<float> dry;

    // User IR. It is stored inside the session, so projects open on another computer.
    struct UserIR
    {
        juce::String name, path;
        double rate = 0;
        std::vector<float> samples;
    };
    /** Everything that a session or a preset file keeps. */
    juce::ValueTree writeState();
    /** Brings a saved state up to date and takes the impulse response out of it. */
    UserIR readState(juce::ValueTree&);
    void setUserPresetName(const juce::String&);
    juce::String userPresetName;       // guarded by irLock
    UserIR userIR;
    juce::CriticalSection irLock;
    std::atomic<float> micAngle[2] { usualMicAngle[0], usualMicAngle[1] };
    void readMicAngles(const juce::ValueTree&);
    std::atomic<bool> cabinetDirty { true };
    vnd::CabSettings loadedCab;
    int loadedSource = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VND_AMPSAudioProcessor)
};
