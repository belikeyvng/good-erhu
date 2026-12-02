// ErhuEngine.h  -  real-time erhu physical model (header only, no JUCE dependency)
//
// String : bowed digital waveguide with stick-slip friction, bow tracks string length
// Body   : parallel modal resonators (skin + soundbox, placeholder modes) + voicing filters
// Player : legato/portamento, scoop, fall-off, tremolo, vibrato (CC1 + auto), expression
//          (CC11), human imperfections.  Monophonic, last-note priority.
//
// Port of erhu_proto.py ("v3" path).  All state is in plain members; process() does no
// allocation, so it is safe to call from an audio thread after prepare().
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace erhu
{
constexpr double kPi = 3.14159265358979323846;

inline double smoothstep (double u)
{
    u = u < 0 ? 0 : (u > 1 ? 1 : u);
    return u * u * (3.0 - 2.0 * u);
}
inline double clampd (double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }

// ------------------------------------------------------------------ random + noise
struct Rng
{
    uint32_t s = 0x2545F491u;
    double white() // uniform [-1,1)
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (double) (int32_t) s * (1.0 / 2147483648.0);
    }
    double gauss() // ~unit variance
    {
        return (white() + white() + white() + white()) * 0.8660254;
    }
    double uniform01() { return white() * 0.5 + 0.5; }
};

// one-pole low-passed gaussian noise, scaled to a given rms
struct LPNoise
{
    double a = 0, y = 0, scale = 1;
    void set (double fc, double rms, double fs)
    {
        a = std::exp (-2.0 * kPi * fc / fs);
        scale = rms / std::sqrt ((1.0 - a) / (1.0 + a));
    }
    double tick (Rng& r)
    {
        y = (1.0 - a) * r.gauss() + a * y;
        return y * scale;
    }
};

// ------------------------------------------------------------------ biquad (RBJ)
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double tick (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
    static Biquad bandpass (double f, double Q, double fs) // constant 0 dB peak gain
    {
        const double w0 = 2 * kPi * f / fs, alpha = std::sin (w0) / (2 * Q), a0 = 1 + alpha;
        Biquad q; q.b0 = alpha / a0; q.b1 = 0; q.b2 = -alpha / a0;
        q.a1 = -2 * std::cos (w0) / a0; q.a2 = (1 - alpha) / a0; return q;
    }
    static Biquad lowpass (double f, double fs) // Butterworth 2nd order
    {
        const double w0 = 2 * kPi * f / fs, alpha = std::sin (w0) / (2 * 0.70710678), c = std::cos (w0), a0 = 1 + alpha;
        Biquad q; q.b0 = (1 - c) / 2 / a0; q.b1 = (1 - c) / a0; q.b2 = q.b0;
        q.a1 = -2 * c / a0; q.a2 = (1 - alpha) / a0; return q;
    }
    static Biquad highpass (double f, double fs)
    {
        const double w0 = 2 * kPi * f / fs, alpha = std::sin (w0) / (2 * 0.70710678), c = std::cos (w0), a0 = 1 + alpha;
        Biquad q; q.b0 = (1 + c) / 2 / a0; q.b1 = -(1 + c) / a0; q.b2 = q.b0;
        q.a1 = -2 * c / a0; q.a2 = (1 - alpha) / a0; return q;
    }
};

// ------------------------------------------------------------------ delay line
struct DelayLine
{
    std::vector<double> buf;
    int mask = 0;
    long w = 0;
    void init (int minSize)
    {
        int n = 1;
        while (n < minSize) n <<= 1;
        buf.assign ((size_t) n, 0.0);
        mask = n - 1; w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0); w = 0; }
    inline void push (double x) { buf[(size_t) (w & mask)] = x; ++w; }
    // value written d samples ago (cubic Lagrange); d >= 3
    inline double read (double d) const
    {
        const double p = (double) w - d;
        const double fl = std::floor (p);
        const long i = (long) fl;
        const double t = p - fl;
        const double c0 = -t * (t - 1) * (t - 2) * (1.0 / 6.0);
        const double c1 = (t + 1) * (t - 1) * (t - 2) * 0.5;
        const double c2 = -(t + 1) * t * (t - 2) * 0.5;
        const double c3 = (t + 1) * t * (t - 1) * (1.0 / 6.0);
        return c0 * buf[(size_t) ((i - 1) & mask)] + c1 * buf[(size_t) (i & mask)]
             + c2 * buf[(size_t) ((i + 1) & mask)] + c3 * buf[(size_t) ((i + 2) & mask)];
    }
};

// ------------------------------------------------------------------ parameters
struct Params
{
    float masterDb    = 0.0f;   // output trim
    float vibAuto     = 0.0f;   // auto-vibrato depth, cents (0..50); mod wheel overrides if larger
    float vibRate     = 5.4f;   // Hz
    float vibDelay    = 0.35f;  // seconds before vibrato fades in
    float pressure    = 0.0f;   // bow pressure offset (-0.15..0.15)
    float bowPos      = 0.14f;  // bow-bridge distance as fraction of vibrating length (0.10..0.20)
    float brightness  = 0.5f;   // 0 dark .. 1 bright
    float body        = 1.0f;   // body resonance amount (0.4..1.6)
    float noise       = 1.0f;   // bow/rosin/finger noise amount (0..2)
    float human       = 0.5f;   // human imperfection amount (0..1)
    float portamento  = 0.14f;  // base legato slide time, seconds
    float scoopCents  = 250.0f; // scoop depth
    float scoopTime   = 0.16f;  // scoop duration
    float tremRate    = 12.0f;  // tremolo, bow strokes per second
    float bendRange   = 2.0f;   // pitch-bend range, semitones
    float attack      = 0.06f;  // base attack time at full dynamics
    float release     = 0.10f;  // base release time
    bool  legato      = true;   // overlapping notes slur
};

enum Articulation { ArtSustain = 0, ArtTremolo, ArtScoop, ArtFallOff, ArtStaccato, kNumArticulations };
static const char* const kArticulationNames[kNumArticulations] = { "Sustain", "Tremolo", "Scoop", "Fall-off", "Staccato" };

// ------------------------------------------------------------------ the engine
class Engine
{
public:
    Params params;
    double driveTrim = 1.0;   // test hook: scales bow speed

    // output calibration: raw model output -> roughly -12 dBFS rms at forte
    static constexpr double kOutScale = 0.55;
    static constexpr double kBowFloor = 0.05;   // lowest bow speed simulated directly

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        dt = 1.0 / fs;
        bridge.init ((int) (fs / 60.0) + 16);
        nut.init ((int) (fs / 60.0) + 16);

        const double modes[8][3] = { { 350, 6, 0.10 }, { 700, 8, 0.25 }, { 1100, 7, 0.60 }, { 1600, 6, 1.00 },
                                     { 2300, 5, 1.10 }, { 3200, 4, 0.90 }, { 4400, 3, 0.60 }, { 5800, 3, 0.35 } };
        for (int i = 0; i < 8; ++i) { bp[i] = Biquad::bandpass (modes[i][0], modes[i][1], fs); modeGain[i] = modes[i][2]; }
        hp330 = Biquad::highpass (330.0, fs);
        presence = Biquad::bandpass (3000.0, 1.0, fs);
        lp2200 = Biquad::lowpass (2200.0, fs);

        dynA = 1.0 - std::exp (-dt / 0.015);
        ampSmA = 1.0 - std::exp (-2.0 * kPi * 15.0 / fs);
        rateSmA = 1.0 - std::exp (-2.0 * kPi * 20.0 / fs);

        nRate.set (0.4, 0.35, fs);      nDepth.set (0.7, 0.10, fs);
        nJit1.set (9.0, 1.2, fs);       nJit2.set (0.6, 2.5, fs);
        nBowSpeed.set (2500.0, 0.025, fs);
        nPres.set (1.5, 0.025, fs);     nWob.set (3.0, 0.03, fs);
        nFing1.set (3500.0, 1.0, fs);   nFing2.set (500.0, 1.0, fs);
        nTrem.set (2.0, 0.05, fs);
        reset();
    }

    void reset()
    {
        bridge.clear(); nut.clear();
        lpb = lpn = 0;
        for (auto& b : bp) b.reset();
        hp330.reset(); presence.reset(); lp2200.reset();
        dcX1 = dcY1 = 0; tiltW1 = tiltY1 = tilt2W1 = tilt2Y1 = 0;
        stage = Idle; held.clear(); curNote = -1; haveNote = false;
        ampS = 0; slideRate = 0; prevBase = baseCents;
        lfoPhase = 0;
    }

    // ---- MIDI-ish input ---------------------------------------------------------
    void setArticulation (int a) { artic = (a >= 0 && a < kNumArticulations) ? a : 0; }
    int  getArticulation() const { return artic; }
    double getPitchMidi() const { return outMidi; }   // current sounding pitch incl. vibrato/bend (for UI)
    double getLevel() const { return ampS; }           // smoothed bow-speed level (for UI)
    void setModWheel (double v01)   { cc1 = clampd (v01, 0, 1); }
    void setExpression (double v01) { expr = clampd (v01, 0, 1); updateDynTarget(); }
    void setPitchBend (double n)    { bendNorm = clampd (n, -1, 1); }

    void noteOn (int note, int vel127)
    {
        held.erase (std::remove (held.begin(), held.end(), note), held.end());
        held.push_back (note);
        const double v = clampd (vel127 / 127.0, 1.0 / 127.0, 1.0);
        const double newDyn = 0.08 + 0.82 * v;
        const double tgt = noteCents (note) + gauss01() * 5.0 * params.human;

        const bool slur = params.legato && haveNote && stage == Active && artic != ArtStaccato;
        curNote = note;
        if (slur)
        {
            dynVel = 0.5 * dynVel + 0.5 * newDyn;
            const double d = std::fabs (tgt - baseCents);
            startGlide (baseCents, tgt, params.portamento * (0.5 + d / 400.0), true);
            tNote = 0; tAcc = 0; accOn = true;
            settleC = gauss01() * 9.0 * params.human;
        }
        else
        {
            dynVel = newDyn;
            // new bow stroke
            // very soft strokes are simulated at a stable bow speed and turned down afterwards
            // (the string equations are scale-free, so this is the same motion, just quieter)
            strokeK = std::min (1.0, levelOf (clampd (dynVel * expr, 0.03, 0.95)) / kBowFloor);
            stage = Active; tStroke = 0; tNote = 0; tRel = 0; accOn = false; fallActive = false;
            direction = -direction;
            scratch = (params.human > 0 && rng.uniform01() < 0.15 * params.human) ? 1.7 : 1.0;
            strokeDynf = std::min (1.0, newDyn / 0.7);
            burstOn = true;
            tremPhase = rng.uniform01() * 0.5; tremCycle = -1; tremAmp = 1.0;
            if (! haveNote) { baseCents = tgt; gS = gE = tgt; gDur = 0; }
            else if (artic == ArtScoop)
                startGlide (tgt - params.scoopCents, tgt, params.scoopTime, false);
            else
                startGlide (baseCents, tgt, 0.008, false);
            settleC = gauss01() * 9.0 * params.human;
        }
        haveNote = true;
        updateDynTarget();
    }

    void noteOff (int note)
    {
        const bool wasCurrent = (note == curNote);
        held.erase (std::remove (held.begin(), held.end(), note), held.end());
        if (! wasCurrent) return;
        if (! held.empty())
        {
            curNote = held.back();
            const double tgt = noteCents (curNote);
            startGlide (baseCents, tgt, params.portamento * (0.5 + std::fabs (tgt - baseCents) / 400.0), true);
            tNote = 0; tAcc = 0; accOn = true;
        }
        else
        {
            startRelease();
        }
    }

    void allNotesOff() { held.clear(); if (stage == Active) startRelease(); }

    // ---- audio ------------------------------------------------------------------
    // returns one mono sample
    float tick()
    {
        tStroke += dt; tNote += dt; tAcc += dt;
        dyn += dynA * (dynTarget - dyn);

        // ---------------- bow envelope
        // env  : the perceived envelope (slow for soft strokes)
        // envP : what the string is driven with (never slower than 60 ms, so the Helmholtz
        //        motion locks in at once); the difference is applied as an output fade
        double env = 0.0, envP = 0.0, relFactor = 1.0;
        const double attT = std::max (0.01, (double) params.attack * (1.0 + 2.2 * (1.0 - strokeDynf))
                                            * (artic == ArtStaccato ? 0.4 : 1.0));
        const double attP = std::min (attT, 0.06);
        const double bite = (artic == ArtStaccato ? 0.4 : 0.25) * strokeDynf;
        double rampRatio = 1.0;
        if (stage != Idle)
        {
            double bf = 1.0, bfP = 1.0;
            if (tStroke >= 0.5 * attT) bf = 1.0 + bite * std::exp (-std::max (tStroke - attT, 0.0) / 0.07);
            if (tStroke >= 0.5 * attP) bfP = 1.0 + bite * std::exp (-std::max (tStroke - attP, 0.0) / 0.07);
            const double ss = smoothstep (tStroke / attT), ssP = smoothstep (tStroke / attP);
            env = ss * bf; envP = ssP * bfP;
            rampRatio = ssP > 1e-9 ? std::min (1.0, ss / ssP) : 1.0;
            if (stage == Release)
            {
                tRel += dt;
                relFactor = smoothstep ((relDur - tRel) / relDur);
                if (tRel >= relDur) { stage = Idle; fallActive = false; }
            }
            env *= relFactor; envP *= relFactor;
            if (accOn) { const double acc = 0.07 * strokeDynf * std::exp (-tAcc / 0.09); env += acc; envP += acc; }
        }
        const double level = levelOf (dyn);
        const double amp = level * env;
        const double ampP = level * envP;
        ampS += ampSmA * (amp - ampS);
        const double soft = clampd (1.0 - ampS / 0.13, 0.0, 1.0);

        // ---------------- pitch
        double base = baseCents;
        if (gDur > 0)
        {
            gT += dt;
            const double u = gT / gDur;
            if (u >= 1.0) { base = gE; gDur = 0; }
            else base = gS + (gE - gS) * (smoothstep (u) + gOvershoot * std::sin (kPi * u));
            baseCents = base;
        }
        double fall = 0.0;
        if (fallActive)
        {
            fallT += dt;
            fall = -250.0 * smoothstep (fallT / fallDur);
        }
        settleC *= settleDecay();
        const double rate = std::fabs (base - prevBase) * fs;
        prevBase = base;
        slideRate += rateSmA * (rate - slideRate);

        // vibrato
        lfoRate = (double) params.vibRate + nRate.tick (rng) * (1.0);
        lfoPhase += 2.0 * kPi * lfoRate * dt;
        if (lfoPhase > 2.0 * kPi * 1000.0) lfoPhase -= 2.0 * kPi * 1000.0;
        const double lfo = std::sin (lfoPhase) + 0.12 * std::sin (2.0 * lfoPhase + 0.6);
        double vibEnv = smoothstep ((tNote - params.vibDelay) / 0.35);
        if (stage == Release) vibEnv *= smoothstep ((relDur - tRel) / 0.08);
        const double autoDepth = (double) params.vibAuto * vibEnv;
        const double depth = std::max (autoDepth, cc1 * 45.0) * (1.0 + nDepth.tick (rng));
        const double vibC = depth * lfo;
        const double jitter = nJit1.tick (rng) + nJit2.tick (rng);

        const double cents = base + settleC + fall + bendNorm * (double) params.bendRange * 100.0 + vibC + jitter;
        const double f0 = clampd (440.0 * std::exp2 (cents / 1200.0), 60.0, 3500.0);

        // ---------------- bow speed
        double dirn = direction, rev = 0.0;
        if (artic == ArtTremolo && stage != Idle)
        {
            tremPhase += 2.0 * kPi * (0.5 * (double) params.tremRate) * (1.0 + nTrem.tick (rng)) * dt;
            const long cyc = (long) std::floor (tremPhase / kPi);
            if (cyc != tremCycle) { tremCycle = cyc; tremAmp = 0.88 + 0.20 * rng.uniform01(); }
            dirn = std::tanh (3.0 * std::sin (tremPhase)) / std::tanh (3.0) * tremAmp;
            rev = (1.0 - std::fabs (dirn)) * (1.0 - std::fabs (dirn));
        }
        // near the pitch extremes of the instrument the string flips to its octave if driven hard;
        // ease the bow speed there, only at high dynamics (soft playing needs the full drive)
        const double midiF = 69.0 + cents / 100.0;
        outMidi = midiF;
        const double ext = std::max (clampd ((57.0 - midiF) / 4.0, 0.0, 1.0), clampd ((midiF - 90.0) / 3.0, 0.0, 1.0));
        const double extTrim = 1.0 - 0.40 * clampd (dyn / 0.7, 0.0, 1.0) * ext;
        double vel = dirn * ampP / strokeK * driveTrim * extTrim * (1.0 + 0.04 * depth / 30.0 * lfo);
        const double human = (double) params.human;
        if (human > 0) vel *= 1.0 + nWob.tick (rng) * human;
        vel *= 1.0 + nBowSpeed.tick (rng);

        // ---------------- bow pressure
        double pres = (0.42 + 0.18 * dyn) + (double) params.pressure
                      + 0.22 * (0.4 + 0.6 * strokeDynf) * scratch * std::exp (-tStroke / 0.06) + 0.025;
        if (human > 0) pres += nPres.tick (rng) * human;
        pres = clampd (pres, 0.2, 0.95);
        const double slope = (5.0 - 4.0 * pres) * strokeK;

        // ---------------- string
        const double aB0 = clampd (0.30 + 0.38 * soft + (0.5 - (double) params.brightness) * 0.3, 0.05, 0.85);
        const double aB = std::exp (std::log (aB0) * 44100.0 / fs);
        const double aN = std::exp (std::log (0.25) * 44100.0 / fs);
        const double w = 2.0 * kPi * f0 / fs;
        const double comp = std::atan2 (aB * std::sin (w), 1.0 - aB * std::cos (w)) / w
                          + std::atan2 (aN * std::sin (w), 1.0 - aN * std::cos (w)) / w;
        const double Ltot = fs / f0 - comp;
        const double beta = clampd ((double) params.bowPos, 0.08, 0.22);
        const double db = beta * Ltot;
        const double dn = std::max (3.0, Ltot - db);

        const double bo = bridge.read (std::max (3.0, db));
        const double no = nut.read (dn);
        lpb = (1.0 - aB) * bo + aB * lpb;
        const double bridgeRefl = -0.994 * lpb;
        lpn = (1.0 - aN) * no + aN * lpn;
        const double nutRefl = -0.985 * lpn;
        const double stringV = bridgeRefl + nutRefl;
        const double vd = vel - stringV;
        const double s = (vd + 0.001) * slope;
        double tab = std::pow (std::fabs (s) + 0.75, -4.0);
        tab = clampd (tab, 0.01, 0.98);
        const double nv = vd * tab;
        nut.push (bridgeRefl + nv);
        bridge.push (nutRefl + nv);
        double dry = bo * strokeK * rampRatio;   // back to output level, with the slow soft attack

        // ---------------- noise (hair/rosin, bow-change thump, finger rustle)
        const double noiseAmt = (double) params.noise;
        const double nf = 1.0 + 0.7 * soft;
        const double w1 = rng.gauss();
        const double tilt = w1 - tiltW1 + 0.6 * tiltY1; tiltW1 = w1; tiltY1 = tilt;
        double hair = 0.0;
        if (stage != Idle)
        {
            hair = 0.55 * scratch * std::exp (-tStroke / 0.05) + 0.25 + 0.5 * rev;
            if (stage == Release) hair += 0.4 * std::exp (-std::max (relDur - tRel, 0.0) / 0.05);
            hair *= std::fabs (env) / 1.25;
        }
        dry += 0.010 * tilt * hair * amp / 0.144 * nf * noiseAmt;
        if (human > 0)
        {
            const double w2 = rng.gauss();
            const double t2 = w2 - tilt2W1 + 0.5 * tilt2Y1; tilt2W1 = w2; tilt2Y1 = t2;
            double burst = 0.0;
            if (burstOn && tStroke < 0.08) burst = (0.15 + 0.85 * std::pow (strokeDynf, 1.5)) * std::exp (-tStroke / 0.014);
            else burstOn = false;
            const double hs = std::min (1.0, human * 2.0);
            dry += 0.012 * burst * t2 * noiseAmt * hs;
            const double fn = nFing1.tick (rng) - nFing2.tick (rng);
            dry += 0.004 * human * fn * clampd (slideRate / 1500.0, 0.0, 1.5) * clampd (ampS / 0.10, 0.0, 1.2) * noiseAmt;
        }

        // ---------------- body
        const double dcY = dry - dcX1 + 0.995 * dcY1; dcX1 = dry; dcY1 = dcY;
        double y = 0.15 * dcY;
        for (int i = 0; i < 8; ++i) y += modeGain[i] * (double) params.body * bp[i].tick (dcY);
        y = hp330.tick (y);
        y += 0.35 * presence.tick (y);
        const double m = 0.75 * soft;
        y = (1.0 - m) * y + m * lp2200.tick (y);

        // ---------------- output
        double out = y * kOutScale * std::pow (10.0, (double) params.masterDb / 20.0);
        if (! std::isfinite (out)) { reset(); return 0.0f; }
        const double a = std::fabs (out);
        if (a > 0.8) out = (out < 0 ? -1.0 : 1.0) * (0.8 + 0.2 * std::tanh ((a - 0.8) / 0.2));
        return (float) out;
    }

private:
    // ---- helpers
    static double noteCents (int note) { return (note - 69) * 100.0; }
    double gauss01() { return rng.gauss(); }
    double settleDecay() const { return std::exp (-dt / 0.09); }

    static double levelOf (double d)
    {
        // same curve as the Python v3 path
        if (d >= 0.7) return 0.06 + 0.12 * d;
        return (0.06 + 0.12 * 0.7) * std::pow (d / 0.7, 1.3);
    }

    void updateDynTarget() { dynTarget = clampd (dynVel * expr, 0.03, 0.95); }

    void startGlide (double from, double to, double dur, bool overshoot)
    {
        gS = from; gE = to; gDur = std::max (0.002, dur); gT = 0;
        gOvershoot = overshoot ? 0.008 : 0.0;
    }

    void startRelease()
    {
        stage = Release; tRel = 0;
        double r = (double) params.release;
        if (artic == ArtStaccato) r *= 0.4;
        if (artic == ArtFallOff) r *= 3.5;
        relDur = std::max (0.02, r);
        if (artic == ArtFallOff) { fallActive = true; fallT = 0; fallDur = relDur * 1.1; }
    }

    // ---- state
    double fs = 44100.0, dt = 1.0 / 44100.0;
    Rng rng;
    DelayLine bridge, nut;
    double lpb = 0, lpn = 0;
    Biquad bp[8]; double modeGain[8] {};
    Biquad hp330, presence, lp2200;
    double dcX1 = 0, dcY1 = 0, tiltW1 = 0, tiltY1 = 0, tilt2W1 = 0, tilt2Y1 = 0;
    LPNoise nRate, nDepth, nJit1, nJit2, nBowSpeed, nPres, nWob, nFing1, nFing2, nTrem;

    enum Stage { Idle, Active, Release };
    Stage stage = Idle;
    std::vector<int> held;
    int curNote = -1; bool haveNote = false;
    int artic = ArtSustain;

    double cc1 = 0, expr = 1.0, bendNorm = 0;
    double dynVel = 0.7, dynTarget = 0.7, dyn = 0.7, dynA = 0.001, strokeDynf = 1.0;
    double ampS = 0, ampSmA = 0.01, rateSmA = 0.01, slideRate = 0;
    double tStroke = 0, tNote = 0, tRel = 0, tAcc = 0, relDur = 0.1;
    bool accOn = false, burstOn = false;
    double direction = 1.0, scratch = 1.0, strokeK = 1.0;
    double baseCents = 0, prevBase = 0, settleC = 0;
    double gS = 0, gE = 0, gT = 0, gDur = 0, gOvershoot = 0;
    bool fallActive = false; double fallT = 0, fallDur = 0.35;
    double lfoPhase = 0, lfoRate = 5.4, outMidi = 69.0;
    double tremPhase = 0, tremAmp = 1.0; long tremCycle = -1;
};

} // namespace erhu
