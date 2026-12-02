// Time-to-establish: how long after note-on until the fundamental dominates (stays dominant 3 windows in a row)
#include "../Source/ErhuEngine.h"
#include <cstdio>
#include <algorithm>
static double mag (const std::vector<double>& x, int a, int n, double fr, int fs)
{
    double re = 0, im = 0;
    for (int i = 0; i < n; ++i) { double w = 0.5 - 0.5 * std::cos (2 * erhu::kPi * i / n), ph = 2 * erhu::kPi * fr * (a + i) / fs; re += w * x[(size_t) (a + i)] * std::cos (ph); im -= w * x[(size_t) (a + i)] * std::sin (ph); }
    return std::sqrt (re * re + im * im);
}
static bool fundOK (const std::vector<double>& x, int a, int n, double f, int fs)
{
    double best = 0; for (double c = -80; c <= 80; c += 5) best = std::max (best, mag (x, a, n, f * std::pow (2.0, c / 1200), fs));
    double m2 = 0; for (double c = -80; c <= 80; c += 10) m2 = std::max (m2, mag (x, a, n, 2 * f * std::pow (2.0, c / 1200), fs));
    return best >= 0.25 * m2;
}
int main (int argc, char** argv)
{
    const int fs = 44100; const float human = argc > 1 ? (float) atof (argv[1]) : 0.5f;
    for (int vel : { 127, 100, 70, 40, 20, 8 })
    {
        std::vector<double> times; std::vector<int> slow;
        for (int note = 62; note <= 93; ++note)
        {
            erhu::Engine e; e.params.human = human; e.params.vibAuto = 25; e.prepare (fs); e.setModWheel (0.5);
            e.noteOn (note, vel);
            std::vector<double> x; for (int i = 0; i < (int) (0.9 * fs); ++i) x.push_back (e.tick());
            const double f = 440.0 * std::pow (2.0, (note - 69) / 12.0);
            const int n = 1536;                        // 35 ms windows
            double est = -1;
            for (int a = 0; a + 3 * 441 + n < (int) x.size(); a += 441)   // step 10 ms
            {
                if (fundOK (x, a, n, f, fs) && fundOK (x, a + 441, n, f, fs) && fundOK (x, a + 882, n, f, fs)) { est = (double) a / fs; break; }
            }
            if (est < 0) est = 9.99;
            times.push_back (est); if (est > 0.25) slow.push_back (note);
        }
        std::sort (times.begin(), times.end());
        printf ("human %.1f vel %3d : establish time  median %3.0f ms  90th pct %3.0f ms  max %4.0f ms   slower than 250 ms: ", human, vel,
                times[times.size() / 2] * 1000, times[(size_t) (times.size() * 0.9)] * 1000, times.back() * 1000);
        if (slow.empty()) printf ("none\n"); else { for (int s : slow) printf ("%d ", s); printf ("\n"); }
    }
}
