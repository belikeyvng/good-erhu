// Offline test harness: drives erhu::Engine with MIDI-style events and writes mono WAVs.
#include "../Source/ErhuEngine.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <functional>

struct Ev { double t; std::function<void(erhu::Engine&)> f; };

static void writeWav (const std::string& path, const std::vector<float>& x, int fs)
{
    FILE* f = fopen (path.c_str(), "wb");
    int n = (int) x.size(), dataBytes = n * 2, riff = 36 + dataBytes, sr = fs, br = fs * 2;
    short fmt = 1, ch = 1, ba = 2, bits = 16; int fmtLen = 16;
    fwrite ("RIFF", 1, 4, f); fwrite (&riff, 4, 1, f); fwrite ("WAVEfmt ", 1, 8, f);
    fwrite (&fmtLen, 4, 1, f); fwrite (&fmt, 2, 1, f); fwrite (&ch, 2, 1, f); fwrite (&sr, 4, 1, f);
    fwrite (&br, 4, 1, f); fwrite (&ba, 2, 1, f); fwrite (&bits, 2, 1, f);
    fwrite ("data", 1, 4, f); fwrite (&dataBytes, 4, 1, f);
    for (float v : x) { float c = std::max (-1.f, std::min (1.f, v)); short s = (short) (c * 32767.f); fwrite (&s, 2, 1, f); }
    fclose (f);
}

static void render (const std::string& name, double dur, std::vector<Ev> evs, int fs, erhu::Params p)
{
    erhu::Engine e; e.params = p; e.prepare (fs);
    std::sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t; });
    std::vector<float> out ((size_t) (dur * fs));
    size_t k = 0;
    for (size_t n = 0; n < out.size(); ++n)
    {
        while (k < evs.size() && evs[k].t * fs <= (double) n) { evs[k].f (e); ++k; }
        out[n] = e.tick();
    }
    writeWav (name, out, fs);
    double pk = 0, ss = 0; for (float v : out) { pk = std::max (pk, (double) std::fabs (v)); ss += (double) v * v; }
    printf ("%-28s %5.1fs  peak %.3f  rms %.4f\n", name.c_str(), dur, pk, std::sqrt (ss / out.size()));
}

#define ON(t, n, v)  Ev { t, [=] (erhu::Engine& e) { e.noteOn (n, v); } }
#define OFF(t, n)    Ev { t, [=] (erhu::Engine& e) { e.noteOff (n); } }
#define CC1(t, v)    Ev { t, [=] (erhu::Engine& e) { e.setModWheel ((v) / 127.0); } }
#define CC11(t, v)   Ev { t, [=] (erhu::Engine& e) { e.setExpression ((v) / 127.0); } }
#define ART(t, a)    Ev { t, [=] (erhu::Engine& e) { e.setArticulation (a); } }
#define BEND(t, v)   Ev { t, [=] (erhu::Engine& e) { e.setPitchBend (v); } }

int main (int argc, char** argv)
{
    std::string dir = argc > 1 ? argv[1] : ".";
    int fs = argc > 2 ? atoi (argv[2]) : 44100;
    erhu::Params p; p.human = 0.5f; p.vibAuto = 0;

    // 1 long tone B4 with mod-wheel vibrato
    render (dir + "/c1_long_tone.wav", 5.0, { ON (0.1, 71, 100), CC1 (0.1, 0), CC1 (1.0, 90), OFF (4.4, 71) }, fs, p);
    // 2 legato slides A4 -> E5 -> A4 (overlapping notes), then a fast jump to A5
    render (dir + "/c2_legato.wav", 6.0, { ON (0.1, 69, 90), ON (1.5, 76, 90), OFF (1.55, 69), ON (3.0, 69, 90), OFF (3.05, 76),
                                          OFF (4.0, 69), ON (4.4, 81, 100), OFF (5.4, 81) }, fs, p);
    // 3 soft, low velocity with CC11 swell
    render (dir + "/c3_soft.wav", 6.0, { ON (0.1, 74, 22), CC1 (0.1, 40), OFF (1.6, 74), ON (2.0, 81, 28), CC11 (2.0, 60),
                                        CC11 (3.0, 127), CC11 (4.2, 50), OFF (5.2, 81) }, fs, p);
    // 4 tremolo articulation
    render (dir + "/c4_tremolo.wav", 4.0, { ART (0.0, 1), ON (0.1, 71, 90), OFF (2.0, 71), ON (2.3, 76, 50), OFF (3.7, 76) }, fs, p);
    // 5 low register on the inner string range, scoop, fall-off
    render (dir + "/c5_low_scoop_fall.wav", 8.0, { ON (0.1, 62, 80), OFF (1.6, 62), ON (2.0, 64, 80), OFF (3.0, 64),
                                                 ART (3.4, 2), ON (3.5, 69, 90), OFF (4.9, 69), ART (5.2, 3), ON (5.3, 74, 90), OFF (6.3, 74) }, fs, p);
    // 6 pitch bend
    render (dir + "/c6_bend.wav", 4.0, { ON (0.1, 71, 100), BEND (1.0, 0.0), BEND (1.2, 1.0), BEND (2.2, 0.0), OFF (3.5, 71) }, fs, p);
    // 7 stress: full range chromatic, high velocity
    { std::vector<Ev> ev; double t = 0.1; for (int n = 55; n <= 100; ++n) { ev.push_back (ON (t, n, 110)); ev.push_back (OFF (t + 0.28, n)); t += 0.3; }
      render (dir + "/c7_range_sweep.wav", t + 0.5, ev, fs, p); }
    // 8 stress: softest velocity across the range
    { std::vector<Ev> ev; double t = 0.1; for (int n = 55; n <= 100; ++n) { ev.push_back (ON (t, n, 8)); ev.push_back (OFF (t + 0.28, n)); t += 0.3; }
      render (dir + "/c8_range_soft.wav", t + 0.5, ev, fs, p); }
    return 0;
}
