#include "../Source/Dsp.h"
#include <cstdio>
#include <random>
#include <vector>
using namespace r44;

int main()
{
    int fails = 0;
    std::mt19937 rng (44);
    std::uniform_real_distribution<float> u (0.f, 1.f);

    for (double sr : { 44100.0, 48000.0, 192000.0 })
        for (int type = 1; type < NumTypes; ++type)
        {
            Module m; m.prepare (sr);
            float peak = 0; bool bad = false;
            for (int block = 0; block < 600; ++block)
            {
                float k[kNumKnobs];
                for (float& v : k) v = block < 100 ? 0.f : block < 200 ? 1.f : u (rng);
                std::vector<float> l (257), r (257);
                for (size_t i = 0; i < l.size(); ++i) { l[i] = u (rng) - 0.5f; r[i] = u (rng) - 0.5f; }
                m.process (type, l.data(), block % 2 ? r.data() : nullptr, (int) l.size(), k);
                for (float x : l) { if (! std::isfinite (x)) bad = true; peak = std::max (peak, std::abs (x)); }
            }
            if (bad || peak > 200.f) ++fails;
            printf ("%6.0f Hz  %-11s pico %7.2f %s\n", sr, info (type).name, peak, bad ? "NO FINITO" : "");
        }

    // Valores por defecto con un tono de 1 kHz a -12 dBFS
    for (int type = 1; type < NumTypes; ++type)
    {
        Module m; m.prepare (48000);
        float k[kNumKnobs];
        for (int i = 0; i < kNumKnobs; ++i) k[i] = toNorm (info (type).knobs[i], info (type).knobs[i].def);
        std::vector<float> l (48000);
        for (size_t i = 0; i < l.size(); ++i) l[i] = 0.25f * std::sin (2 * kPi * 1000.0 * i / 48000.0);
        const float gr = m.process (type, l.data(), nullptr, (int) l.size(), k);
        float peak = 0; for (size_t i = 24000; i < l.size(); ++i) peak = std::max (peak, std::abs (l[i]));
        printf ("%-11s 1k: %+.1f dB, reduccion %.1f dB\n", info (type).name, gainToDb (peak / 0.25f), gr);
    }
    printf ("fallos: %d\n", fails);
    return fails;
}
