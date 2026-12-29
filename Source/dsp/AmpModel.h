#pragma once

#include "FullRectifier.h"
#include "FullClean.h"
#include "Dynamics.h"
#include "Pedals.h"

namespace vnd
{
// Order is stored in sessions: only add at the end
enum Model { clean, brit, solo, prog, bassGrind, us51, rectified,                // the VND style, no longer offered
             vender, noSmoking, varshal, magma, v65, voldano, numModels };       // the V series. V65: FullCircuit.h, Dark Magma: FullRectifier.h, Clean: FullClean.h, the others: Circuit.h
constexpr int firstV = vender;

/** The VND style amps are gone: a project that used one opens on the nearest of the others. */
inline int livingModel(int model)
{
    static const int now[numModels] { vender, varshal, voldano, v65, vender, v65, magma, vender, noSmoking, varshal, magma, v65, voldano };
    return now[std::clamp(model, 0, (int) numModels - 1)];
}
inline int circuitOf(int model) { return model == voldano ? voldanoCircuit : model == noSmoking ? orangeCircuit : varshalCircuit; }

/** The output valves each amp is built with. */
inline int stockValve(int model)
{
    return model == vender || model == magma || model == v65 ? (int) V6L6 : model >= firstV ? getCircuit(circuitOf(model)).power.valve : model == brit ? (int) EL34 : (int) V6L6;
}

/** The cabinet each amp is usually heard through, see Cabinet.h for the numbers. */
inline int matchingCab(int model)
{
    static const int cabs[numModels] { 3, 1, 0, 2, 4, 6, 6, 25, 16, 8, 12, 20, 18 };
    return cabs[std::clamp(model, 0, (int) numModels - 1)];
}

/** How the GAIN knob travels, per amp. The hot ones had all their distortion in the first third
    of the turn when the guitar comes in loud: a higher number spreads it out. Both ends stay put. */
inline double gainTravel(int model)
{
    static const double travel[numModels] { 1, 1, 1.25, 1, 1, 1.15, 1.25, 1, 1, 1, 1, 1, 1.5 };
    return travel[std::clamp(model, 0, (int) numModels - 1)];
}

/** Knob position to the position the circuit sees, and back (for sessions saved before 0.7). */
inline double gainFromKnob(int model, double knob) { return 10.0 * std::pow(std::clamp(knob, 0.0, 10.0) / 10.0, gainTravel(model)); }
inline double knobFromGain(int model, double gain) { return 10.0 * std::pow(std::clamp(gain, 0.0, 10.0) / 10.0, 1.0 / gainTravel(model)); }

/** The gate of the amps that have been rebuilt, from how loud the hiss of the guitar gets in each (Tests: noise).
    The more GAIN, the sooner it closes. The others share the plain one until their turn comes. */
inline GateFeel gateFeel(int model, bool lead, double gain)
{
    const double more = 0.5 * (gain - 5.0);
    if (model == varshal) return { -4 + more, 10 };
    if (model == noSmoking) return { 2 + more, 9 };       // some 6 dB more hiss than the Poor Kid
    if (model == magma)   return { 2 + more, 8 };
    if (model == v65)     return lead ? GateFeel { 3 + more, 8 } : GateFeel { -2 + more, 9 };
    return {};
}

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
        none,                                   // Poor Kid, a rock amp: meant to be round
        none, none,                             // Dark Magma and V65, all in their circuits
        { 180, -2.0, 230, -1.0, 90, 0.5, 1.0 },      // Black Waters
    };
    return all[std::clamp(model, 0, (int) numModels - 1)];
}

struct AmpSettings
{
    double gain = 5, tight = 80, bass = 5, mid = 5, treble = 5, presence = 5, depth = 5, master = 4, blend = 70;
    double odOn = 0, odDrive = 2, odTone = 5, odLevel = 6;
    double distOn = 0, distDrive = 5, distTone = 5, distMid = 5, distLevel = 5;
    double drive = 0;
    double bright = 0, hiMid = 5, spring = 2.5;

    static constexpr int count = 22;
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
    static const ModelSpec specs[firstV]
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
    return specs[std::clamp(model, 0, (int) firstV - 1)];
}

/** One channel of pedals and amplifier, running at the oversampled rate. */
class AmpChannel
{
public:
    void prepare(double sampleRate) { fs = sampleRate; CircuitAmp::warmUp(); full::Amp::warmUp(); full::Rectifier::warmUp(); full::Clean::warmUp(); reset(); }

    void reset()
    {
        overdrive.reset(); distortion.reset(); power.reset(); stack.reset(); circuit.reset(); complete.reset(); rectifier.reset(); clean2x12.reset(); driveEdge.reset(); otherVoice.reset();
        for (auto& t : tubes) t.reset();
        for (auto* f : { &tight, &grip, &weight, &floorCut, &floorCut2, &air, &firm, &mud, &lowsBack, &focus, &voice, &body, &eqLow, &eqMid, &eqHigh, &xLow1, &xLow2, &xHigh1, &xHigh2 }) f->reset();
        for (int i = 0; i < 3; ++i) { bassHp[i].reset(); bassLp[i].reset(); }
        potBright.reset();
        compEnv = 0;
    }

    /** valve: see enum Valve. lead: the channel, for the amps that have two. */
    void update(int newModel, int distType, int newValve, bool lead, const AmpSettings& s)
    {
        model = newModel;
        const auto& m = getModelSpec(model);

        odMix = s.odOn; distMix = s.distOn;
        overdrive.set(fs, s.odDrive, s.odTone, s.odLevel);
        distortion.set(fs, distType, s.distDrive, s.distTone, s.distMid, s.distLevel);

        if (model == v65)       // the drawing, and what every record does around this head
        {
            // The lows go into the distortion thinned, where they would smear the other notes, and come back after it,
            // clean and on the beat: the chug. The crunch channel is pushed harder, on its own it was weak
            tight.highPass(fs, 70, 0.7); grip.lowShelf(fs, 250, lead ? -6.0 : -8.0); push = dbToGain(lead ? 0.0 : 7.0);
            weight.peak(fs, 105, 0.7, 3.0); air.highShelf(fs, 3000, -4.0); floorCut.highPass(fs, 35, 0.7);
            // The lead has all its distortion in the first third of the real pot: spread over the whole turn
            complete.set(fs, lead, newValve, lead ? 10.0 * std::pow(std::clamp(s.gain / 10.0, 0.0, 1.0), 1.4) : s.gain, s.bass, s.mid, s.treble, s.presence, s.depth, s.master);
            return;
        }
        if (model == vender)
        {
            clean2x12.set(fs, newValve, s.gain, s.bright, s.bass, s.mid, s.hiMid, s.treble, s.spring, s.master);
            return;
        }

        tight.highPass(fs, s.tight, 0.6);
        if (model == magma)     // the same, with TIGHT and DRIVE in front of its first valve. DRIVE at 0 adds nothing
        {
            // TIGHT takes lows away before the valves clip them, where they would smear every note, and gives the body back after.
            // DRIVE is the pedal every player puts in front of this head: more of the mids and highs, less of the lows
            // The knobs where the player wants their middles: GAIN and TIGHT travel slowly up to 5 and keep their tops
            const double cut = s.tight * s.tight / 320.0;
            tight.highPass(fs, std::max(20.0, cut * 1.2), 0.6); grip.lowShelf(fs, 250, -6.0);
            driveLow = dbToGain(-0.6 * s.drive); driveHigh = dbToGain(1.6 * s.drive); driveEdge.setCutoff(fs, 720);
            // Without feedback this head booms when MASTER is low and thins out when it is high: the lows after it lean the other way
            weight.peak(fs, 125, 0.8, 3.0 + 0.01 * std::max(0.0, cut - 80) + (s.master < 5 ? 2.2 : 0.6) * (s.master - 5.0));
            air.highShelf(fs, 2500, -2.5);
            // A chord makes a tone an octave under its root in there, heard as a wrong note: it stays below this
            floorCut.highPass(fs, 82, 0.541); floorCut2.highPass(fs, 82, 1.307);
            rectifier.set(fs, newValve, s.gain <= 5 ? 0.34 * s.gain : 1.7 + 1.66 * (s.gain - 5), s.bass, s.mid, s.treble, s.presence, s.master);
            return;
        }
        const auto& f = getFirmness(model);
        const double need = 1.0 - 0.85 * std::max(s.odOn, s.distOn);     // a pedal in front already thins the lows
        firm.lowShelf(fs, f.inHz, need * f.inDb);
        mud.peak(fs, f.mudHz, 0.8, need * f.mudDb);
        lowsBack.lowShelf(fs, f.outHz, need * f.outDb);
        level = dbToGain(need * f.levelDb);
        const double gainNow = gainFromKnob(model, s.gain);
        if (model >= firstV)
        {
            circuit.set(fs, circuitOf(model), newValve, gainNow, s.bass, s.mid, s.treble, s.presence, s.depth, s.master);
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
        if (model == v65) return air.process(floorCut.process(weight.process(complete.process(push * grip.process(tight.process(x))))));
        if (model == vender) return clean2x12.process(x);
        if (model == magma) {
            const double in = grip.process(tight.process(x));
            return air.process(floorCut2.process(floorCut.process(weight.process(rectifier.process(driveLow * in + (driveHigh - driveLow) * driveEdge.high(in))))));
        }
        if (model >= firstV) return finish(circuit.process(firm.process(tight.process(x))));
        return model == bassGrind ? processBass(x / inputVolts) : finish(processGuitar(x));
    }

    static constexpr double inputVolts = 3.0;     // what full scale means at the input jack

    CircuitAmp circuit;
    full::Amp complete;
    full::Rectifier rectifier;
    full::Clean clean2x12;
    Biquad grip, weight, floorCut, floorCut2, air; OnePole driveEdge; double push = 1, driveLow = 1, driveHigh = 1;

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
    double odMix = 0, distMix = 0, front = 1, pot = 1, brightAmount = 0, loss[5] {}, stackMakeup = 1, trim = 1, level = 1;
    double bassGain[3] {}, bassBias[3] {}, blend = 0.7, compEnv = 0, compAttack = 0, compRelease = 0;
};
}
