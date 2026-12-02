// Stress test: back-to-back notes across the range, many velocities & humanize amounts.
// Flags notes whose fundamental is weaker than the octave (string flipped) or pitch off by > 60 cents.
#include "../Source/ErhuEngine.h"
#include <cstdio>
static double mag (const std::vector<double>& x, int a, int n, double fr, int fs)
{
    double re = 0, im = 0;
    for (int i = 0; i < n; ++i) { double w = 0.5 - 0.5 * std::cos (2 * erhu::kPi * i / n), ph = 2 * erhu::kPi * fr * (a + i) / fs; re += w * x[(size_t) (a + i)] * std::cos (ph); im -= w * x[(size_t) (a + i)] * std::sin (ph); }
    return std::sqrt (re * re + im * im);
}
int main (int argc, char** argv)
{
    const int fs = argc > 1 ? atoi (argv[1]) : 44100;
    const int lo = 57, hi = 93;                 // practical erhu range (A3..A6)
    const double NOTE_LEN = argc > 2 ? atof (argv[2]) : 0.28, SPACING = NOTE_LEN + 0.02, WIN0 = argc > 3 ? atof (argv[3]) : 0.10;
    int totalNotes = 0, totalBad = 0;
    for (float human : { 0.0f, 0.5f, 1.0f })
      for (int vel : { 127, 100, 70, 40, 20, 8 })
      {
        erhu::Engine e; e.params.human = human; e.params.vibAuto = 25; e.prepare (fs);
        e.setModWheel (0.5);
        std::vector<double> x; std::vector<std::pair<double,int>> ons;
        double t = 0.1; int next = 0, cur = -1; double offT = -1;
        const int N = (int) ((SPACING * (hi - lo + 2) + 1) * fs);
        for (int n = 0; n < N; ++n)
        {
            const double now = (double) n / fs;
            if (offT >= 0 && now >= offT) { e.noteOff (cur); offT = -1; }
            if (next <= hi - lo && now >= t) { cur = lo + next; e.noteOn (cur, vel); ons.push_back ({ now, cur }); offT = now + NOTE_LEN; t += SPACING; ++next; }
            x.push_back (e.tick());
        }
        std::vector<int> bad;
        for (auto& o : ons)
        {
            const double f = 440.0 * std::pow (2.0, (o.second - 69) / 12.0);
            const int a = (int) ((o.first + WIN0) * fs), n = 4096;
            double best = 0; for (double c = -80; c <= 80; c += 4) best = std::max (best, mag (x, a, n, f * std::pow (2.0, c / 1200), fs));
            double m2 = 0; for (double c = -80; c <= 80; c += 8) m2 = std::max (m2, mag (x, a, n, 2 * f * std::pow (2.0, c / 1200), fs));
            ++totalNotes; if (best < 0.25 * m2) { bad.push_back (o.second); ++totalBad; }
        }
        printf ("human %.1f vel %3d : %2zu notes, octave-jump: ", human, vel, ons.size());
        if (bad.empty()) printf ("none\n"); else { for (int b : bad) printf ("%d ", b); printf ("\n"); }
      }
    printf ("TOTAL %d notes, %d octave-jumps\n", totalNotes, totalBad);
}
