#pragma once

#include "Circuit.h"
#include "Pedals.h"

namespace vnd
{
// Order is stored in sessions: only add at the end
enum Model { clean, brit, solo, prog, bassGrind, us51, rectified,                // the VND style
             vClean, vrunch, varshal, veavy, vesa, voldano, numModels };       // the V series, see Circuit.h
static_assert(vClean == firstCircuit && numModels == firstCircuit + numCircuits, "same order as in Circuit.h");

/** The output valves each amp is built with. */
inline int stockValve(int model)
{
    return model >= firstCircuit ? getCircuit(model - firstCircuit).power.valve : model == brit ? (int) EL34 : (int) V6L6;
}

/** The cabinet each amp is usually heard through, see Cabinet.h for the numbers. */
inline int matchingCab(int model)
{
    static const int cabs[numModels] { 3, 1, 0, 2, 4, 6, 6, 25, 10, 8, 20, 12, 18 };
    return cabs[std::clamp(model, 0, (int) numModels - 1)];
}

/** How the GAIN knob travels, per amp. The hot ones had all their distortion in the first third
    of the turn when the guitar comes in loud: a higher number spreads it out. Both ends stay put. */
inline double gainTravel(int model)
{
    static const double travel[numModels] { 1, 1, 1.25, 1, 1, 1.15, 1.25, 1, 1.25, 1, 1.35, 1.15, 1.5 };
    return travel[std::clamp(model, 0, (int) numModels - 1)];
}

/** Knob position to the position the circuit sees, and back (for sessions saved before 0.7). */
inline double gainFromKnob(int model, double knob) { return 10.0 * std::pow(std::clamp(knob, 0.0, 10.0) / 10.0, gainTravel(model)); }
inline double knobFromGain(int model, double gain) { return 10.0 * std::pow(std::clamp(gain, 0.0, 10.0) / 10.0, 1.0 / gainTravel(model)); }

/** What keeps the high gain amps out of the mud: fewer lows going into the distortion,
    where they would smear every other note, and part of them back afterwards, clean and firm. */
struct Firmness { double inHz, inDb, mudHz, mudDb, outHz, outDb, levelDb; };

inline const Firmness& getFirmness(int model)
{
    static const Firmness none { 160, 0, 240, 0, 90, 0, 0 };
    static const Firmness all[numModels]
    {
        none, none,
        { 170, -5.0, 230, -2.0, 90, 0.5, 2.4 },      // Solo
        { 170, -3.0, 230, -1.5, 90, 0.0, 0.3 },      // Prog, tight already
        none,
        { 180, -6.0, 230, -2.0, 90, 0.5, 1.4 },      // US 51
        { 190, -12.0, 230, -4.0, 90, 0.0, 2.8 },      // Rectified
        none, none,
        none,                                   // Varshal, a rock amp: meant to be round
        { 190, -4.5, 230, -2.0, 90, 0.5, 1.2 },      // Veavy
        { 190, -6.5, 230, -2.5, 90, 0.5, 1.8 },      // Vesa
        { 180, -2.0, 230, -1.0, 90, 0.5, 1.0 },      // Voldano
    };
    return all[std::clamp(model, 0, (int) numModels - 1)];
}

struct AmpSettings
{
    double gain = 5, tight = 80, bass = 5, mid = 5, treble = 5, presence = 5, depth = 5, master = 4, blend = 70;
    double odOn = 0, odDrive = 2, odTone = 5, odLevel = 6;
    double distOn = 0, distDrive = 5, distTone = 5, distMid = 5, distLevel = 5;

    static constexpr int count = 18;
    double* begin() { return &gain; }
    const double* begin() const { return &gain; }

    bool closeTo(const AmpSettings& o) const
    {
        for (int i = 0; i < count; ++i) if (std::abs(begin()[i] - o.begin()[i]) > 1.0e-4) return false;
        return true;
    }

    void moveTowards(const AmpSettings& t, double k)
    {
        for (int i = 0; i < count; ++i)
        {
            double& a = begin()[i];
            const double b = t.begin()[i];
            a += k * (b - a);
            if (std::abs(b - a) < 1.0e-4) a = b;
        }
    }
};
static_assert(sizeof(AmpSettings) == AmpSettings::count * sizeof(double), "every setting must be smoothed");

struct ModelSpec
{
    struct Stage { TubeStage::Spec tube; double lossDb; };   // loss: the resistor divider after the stage

    int numStages;
    Stage stages[5];
    double gainMinDb, gainMaxDb;                 // GAIN sits after the first stage, as in the real amps
    double focusFreq, focusQ, focusDb;           // shaping before the distortion
    ToneStack::Parts stack;
    double stackMakeupDb;
    double voiceFreq, voiceQ, voiceDb;           // shaping after the distortion
    double bodyDb;                               // lows put back after the distortion: tight but not thin
    double powerDriveDb, sag, resonanceHz;
    double trimDb;                               // evens out loudness between amps
};

inline const ModelSpec& getModelSpec(int model)
{
    static const ToneStack::Parts fender { 250e3, 250e3, 10e3, 100e3, 250e-12, 100e-9, 47e-9 };
    static const ToneStack::Parts marshall { 220e3, 1e6, 22e3, 33e3, 470e-12, 22e-9, 22e-9 };
    static const ToneStack::Parts soldano { 250e3, 1e6, 25e3, 47e3, 470e-12, 22e-9, 22e-9 };
    static const ToneStack::Parts peavey { 250e3, 1e6, 25e3, 47e3, 500e-12, 22e-9, 22e-9 };
    static const ToneStack::Parts mesa { 250e3, 1e6, 25e3, 47e3, 500e-12, 22e-9, 22e-9 };

    // tube: curve, coupling Hz, cathode corner Hz, cathode cut dB, plate loss Hz, source kOhm
    static const ModelSpec specs[firstCircuit]
    {
        // Clean: two easy stages, plenty of headroom
        { 2, { { { warmStage, 12, 40, 0, 16000, 10 }, -34 }, { { warmStage, 12, 60, 1, 14000, 100 }, 0 } },
          -30, 14, 2500, 0.6, 1.5, fender, 14, 500, 0.6, 3.5, 0, -8, 0.10, 95, 1.5 },

        // Brit: hot rodded master volume head
        { 3, { { { warmStage, 25, 180, 6, 13000, 30 }, -12 }, { { coldStage, 30, 60, 0, 10000, 220 }, -17 },
               { { warmStage, 25, 100, 3, 9500, 220 }, 0 } },
          -38, 10, 1100, 0.5, 4, marshall, 12, 700, 0.7, 0.5, 2.5, 0, 0.16, 100, -10.5 },

        // Solo: thick, singing, compressed
        { 4, { { { hotStage, 20, 120, 4, 12000, 30 }, -12 }, { { hotStage, 40, 130, 4, 8500, 220 }, -24 },
               { { coldStage, 35, 60, 0, 8000, 220 }, -16 }, { { warmStage, 20, 60, 2, 8000, 220 }, 0 } },
          -46, -2, 900, 0.5, 3, soldano, 12, 700, 0.6, 0.0, 2.5, 1, 0.18, 95, -12 },

        // Prog: tight, open and articulate, low tunings stay readable
        { 4, { { { hotStage, 70, 320, 7, 12000, 30 }, -13 }, { { warmStage, 90, 260, 6, 9500, 220 }, -21 },
               { { coldStage, 60, 80, 0, 9000, 220 }, -16 }, { { warmStage, 25, 60, 2, 9000, 220 }, 0 } },
          -42, 4, 1300, 0.45, 5, soldano, 12, 900, 0.35, -6.0, 6, -2, 0.08, 90, -14 },

        // Bass Grind has its own path, see processBass
        { 0, {}, -12, 34, 900, 0.6, 3, fender, 0, 1000, 0.7, 0, 0, -8, 0.05, 70, -2 },

        // US 51: aggressive, saturated mids, the classic metal rhythm amp
        { 5, { { { hotStage, 35, 250, 6, 12000, 30 }, -12 }, { { warmStage, 60, 220, 5, 9000, 220 }, -24 },
               { { coldStage, 45, 80, 0, 8500, 220 }, -15 }, { { warmStage, 30, 100, 3, 8500, 220 }, -30 },
               { { warmStage, 20, 60, 0, 9500, 100 }, 0 } },
          -46, 0, 1000, 0.45, 5, peavey, 12, 900, 0.35, -4.0, 5, 0, 0.10, 100, -14 },

        // Rectified: huge lows, scooped, loose until a drive tightens it
        { 4, { { { hotStage, 15, 90, 3, 12000, 30 }, -12 }, { { warmStage, 30, 120, 3, 8500, 220 }, -21 },
               { { coldStage, 25, 60, 0, 7500, 220 }, -15 }, { { warmStage, 15, 50, 1, 7800, 220 }, 0 } },
          -46, 0, 1000, 0.5, 2, mesa, 12, 600, 0.45, -4.0, 3, 1, 0.24, 85, -12 },
    };
    return specs[std::clamp(model, 0, (int) firstCircuit - 1)];
}

/** One channel of pedals and amplifier, running at the oversampled rate. */
class AmpChannel
{
public:
    void prepare(double sampleRate) { fs = sampleRate; CircuitAmp::warmUp(); reset(); }

    void reset()
    {
        overdrive.reset(); distortion.reset(); power.reset(); stack.reset(); circuit.reset(); otherVoice.reset();
        for (auto& t : tubes) t.reset();
        for (auto* f : { &tight, &firm, &mud, &lowsBack, &focus, &voice, &body, &eqLow, &eqMid, &eqHigh, &xLow1, &xLow2, &xHigh1, &xHigh2 }) f->reset();
        for (int i = 0; i < 3; ++i) { bassHp[i].reset(); bassLp[i].reset(); }
        potBright.reset();
        compEnv = 0;
    }

    /** valve: see enum Valve. */
    void update(int newModel, int distType, int newValve, const AmpSettings& s)
    {
        model = newModel;
        const auto& m = getModelSpec(model);

        odMix = s.odOn; distMix = s.distOn;
        overdrive.set(fs, s.odDrive, s.odTone, s.odLevel);
        distortion.set(fs, distType, s.distDrive, s.distTone, s.distMid, s.distLevel);

        tight.highPass(fs, s.tight, 0.6);
        const auto& f = getFirmness(model);
        const double need = 1.0 - 0.85 * std::max(s.odOn, s.distOn);     // a pedal in front already thins the lows
        firm.lowShelf(fs, f.inHz, need * f.inDb);
        mud.peak(fs, f.mudHz, 0.8, need * f.mudDb);
        lowsBack.lowShelf(fs, f.outHz, need * f.outDb);
        level = dbToGain(need * f.levelDb);
        const double gainNow = gainFromKnob(model, s.gain);
        if (model >= firstCircuit)
        {
            circuit.set(fs, model - firstCircuit, newValve, gainNow, s.bass, s.mid, s.treble, s.presence, s.depth, s.master);
            return;
        }
        // The VND style amps keep their own output stage; another valve or none replaces only its curve
        valve = newValve == stockValve(model) ? (int) valveStock : newValve;
        if (valve != valveStock) otherVoice.set(fs, valve);
        focus.peak(fs, m.focusFreq, m.focusQ, m.focusDb);
        voice.peak(fs, m.voiceFreq, m.voiceQ, m.voiceDb);

        body.lowShelf(fs, 190, m.bodyDb);

        const double driveDb = m.powerDriveDb + (s.master - 4) * 2.2;
        power.set(fs, driveDb, m.sag, s.depth, s.presence, m.resonanceHz);
        trim = dbToGain(m.trimDb);

        if (model == bassGrind) { updateBass(s, m); return; }

        // Slow at the top of the travel and wide at the bottom, like an audio taper pot
        const double g = gainNow / 10.0;
        pot = dbToGain(m.gainMaxDb - (m.gainMaxDb - m.gainMinDb) * std::pow(1.0 - g, 1.45));
        potBright.setCutoff(fs, 1500);
        brightAmount = 0.8 * (1.0 - g);        // the bright cap matters most when the gain is low

        for (int i = 0; i < m.numStages; ++i)
        {
            tubes[i].set(fs, m.stages[i].tube);
            loss[i] = dbToGain(m.stages[i].lossDb);
        }
        const double taper = (std::pow(10.0, 1.2 * s.bass / 10.0) - 1.0) / (std::pow(10.0, 1.2) - 1.0);
        stack.set(fs, m.stack, 0.02 + 0.096 * s.treble, 0.02 + 0.096 * s.mid, 0.001 + 0.999 * taper);
        stackMakeup = dbToGain(m.stackMakeupDb) / 110.0;     // back from plate volts

        // The passive network alone moves little: these widen the reach of each knob, broad and gentle
        eqLow.lowShelf(fs, 130, (s.bass - 5) * 0.65);
        eqMid.peak(fs, 650, 0.45, (s.mid - 5) * 0.75);
        eqHigh.highShelf(fs, 2200, (s.treble - 5) * 0.55);
    }

    inline double process(double x)
    {
        x *= inputVolts;
        if (odMix > 0.0)   x += odMix * (overdrive.process(x) - x);
        if (distMix > 0.0) x += distMix * (distortion.process(x) - x);
        if (model >= firstCircuit) return finish(circuit.process(firm.process(tight.process(x))));
        return model == bassGrind ? processBass(x / inputVolts) : finish(processGuitar(x));
    }

    static constexpr double inputVolts = 3.0;     // what full scale means at the input jack

    CircuitAmp circuit;

private:
    inline double finish(double x) { return lowsBack.process(mud.process(x)) * level; }

    inline double output(double x)
    {
        if (valve == valveStock) return power.process(x);
        if (valve == valveOff)   return otherVoice.process(power.process(x, [](double v) { return v / std::pow(1.0 + std::pow(std::abs(v), 6.0), 1.0 / 6.0); }));
        const auto& curve = getPowerCurve(valve);
        const double push = 1.5 * valvePush(valve);
        return otherVoice.process(power.process(x, [&curve, push](double v) { return curve(push * v); })) * (valve == EL84 ? 0.80 : 0.90);
    }

    inline double processGuitar(double x)
    {
        x = focus.process(firm.process(tight.process(x)));
        const int n = getModelSpec(model).numStages;
        for (int i = 0; i < n; ++i)
        {
            x = tubes[i].process(x) * loss[i];
            if (i == 0) x = (x + brightAmount * potBright.high(x)) * pot;
            if (i < n - 1) x = -x;
        }
        x = stack.process(x) * stackMakeup;
        x = body.process(x);
        x = voice.process(eqHigh.process(eqMid.process(eqLow.process(x))));
        return output(x) * trim;
    }

    void updateBass(const AmpSettings& s, const ModelSpec& m)
    {
        static const double gains[3] { 2.5, 3.0, 2.0 }, biases[3] { 0.2, 0.3, 0.1 }, hps[3] { 120, 100, 60 }, lps[3] { 8000, 6000, 5500 };
        const double potDb = m.gainMaxDb - (m.gainMaxDb - m.gainMinDb) * std::pow(1.0 - s.gain / 10.0, 1.3);
        for (int i = 0; i < 3; ++i)
        {
            bassGain[i] = gains[i] * dbToGain(potDb / 3);
            bassBias[i] = biases[i];
            bassHp[i].setCutoff(fs, hps[i]);
            bassLp[i].setCutoff(fs, lps[i]);
        }
        eqLow.lowShelf(fs, 90, (s.bass - 5) * 2.2);
        eqMid.peak(fs, 500, 0.6, (s.mid - 5) * 2.2);
        eqHigh.highShelf(fs, 2800, (s.treble - 5) * 2.2);
        for (auto* f : { &xLow1, &xLow2 })   f->lowPass(fs, 220, 0.7071);
        for (auto* f : { &xHigh1, &xHigh2 }) f->highPass(fs, 220, 0.7071);
        compAttack = 1.0 - std::exp(-1.0 / (0.004 * fs));
        compRelease = 1.0 - std::exp(-1.0 / (0.120 * fs));
        blend = s.blend / 100.0;
    }

    inline double processBass(double x)
    {
        const double low = xLow2.process(xLow1.process(x));
        const double high = xHigh2.process(xHigh1.process(x));

        // Gentle 3:1 levelling keeps the clean lows steady under the drive
        const double level = std::abs(low);
        compEnv += (level > compEnv ? compAttack : compRelease) * (level - compEnv);
        const double over = compEnv / 0.08;
        const double levelled = low * (over > 1.0 ? std::pow(over, -0.66) : 1.0) * 2.0;

        double d = focus.process(tight.process(high));
        for (int i = 0; i < 3; ++i)
        {
            d = std::tanh(d * bassGain[i] + bassBias[i]) - std::tanh(bassBias[i]);
            d = -bassLp[i].low(bassHp[i].high(d));
        }
        const double y = levelled + (1.0 - blend) * high * 1.5 + blend * d * 0.35;
        return output(eqHigh.process(eqMid.process(eqLow.process(y)))) * trim;
    }

    double fs = 48000;
    int model = 0, valve = valveStock;
    ValveVoice otherVoice;
    Overdrive overdrive;
    Distortion distortion;
    TubeStage tubes[5];
    ToneStack stack;
    PowerAmp power;
    Biquad tight, firm, mud, lowsBack, focus, voice, body, eqLow, eqMid, eqHigh, xLow1, xLow2, xHigh1, xHigh2;
    OnePole potBright, bassHp[3], bassLp[3];
    double odMix = 0, distMix = 0, pot = 1, brightAmount = 0, loss[5] {}, stackMakeup = 1, trim = 1, level = 1;
    double bassGain[3] {}, bassBias[3] {}, blend = 0.7, compEnv = 0, compAttack = 0, compRelease = 0;
};
}
