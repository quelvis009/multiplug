// Procesamiento de audio de Rack 44. C++ puro (sin JUCE) para poder probarlo aparte.
#pragma once
#include <algorithm>
#include <cmath>

namespace r44 {

constexpr int kNumKnobs = 10;
constexpr double kPi = 3.14159265358979323846;

enum ModuleType { Empty = 0, Valvula, Cinta, EqConsola, EqSeda, CompRayo, CompLuz, DeEsser, Aire, Microfono, NumTypes };

struct KnobInfo { const char* name = ""; float min = 0, max = 1, def = 0; const char* unit = ""; bool isLog = false; };
struct ModuleInfo { const char* name; const char* category; unsigned colour; KnobInfo knobs[kNumKnobs]; };

#define NOKNOB { "", 0.f, 1.f, 0.f, "", false }

inline const ModuleInfo& info (int type)
{
    static const ModuleInfo table[NumTypes] = {
        { "Vacio", "", 0xff333344, { NOKNOB, NOKNOB, NOKNOB, NOKNOB, NOKNOB, NOKNOB } },
        { "Valvula", "SATURADOR", 0xffff7a3d, {
            { "Drive", 0, 24, 8, "dB", false }, { "Color", 0, 100, 30, "%", false }, { "Tono", 2000, 20000, 16000, "Hz", true },
            { "Salida", -12, 12, 0, "dB", false }, { "Mezcla", 0, 100, 100, "%", false }, NOKNOB } },
        { "Cinta", "SATURADOR", 0xffffb830, {
            { "Entrada", 0, 18, 6, "dB", false }, { "Cuerpo", 0, 6, 2, "dB", false }, { "Brillo", 6000, 20000, 15000, "Hz", true },
            { "Salida", -12, 12, 0, "dB", false }, { "Mezcla", 0, 100, 100, "%", false }, NOKNOB } },
        { "EQ Consola", "ECUALIZADOR", 0xff2ee6a6, {
            { "60", -12, 12, 0, "dB", false }, { "120", -12, 12, 0, "dB", false }, { "250", -12, 12, 0, "dB", false }, { "500", -12, 12, 0, "dB", false }, { "1k", -12, 12, 0, "dB", false }, { "2k", -12, 12, 0, "dB", false }, { "4k", -12, 12, 0, "dB", false }, { "8k", -12, 12, 0, "dB", false }, { "16k", -12, 12, 0, "dB", false }, 
            { "Salida", -12, 12, 0, "dB", false } } },
        { "EQ Seda", "ECUALIZADOR", 0xff35d0e8, {
            { "Sube graves", 0, 12, 0, "dB", false }, { "Baja graves", 0, 12, 0, "dB", false }, { "Sube agudos", 0, 12, 0, "dB", false },
            { "Frec. agudos", 3000, 16000, 10000, "Hz", true }, { "Ancho", 0.4f, 2.5f, 0.8f, "Q", false }, { "Baja agudos", 0, 12, 0, "dB", false } } },
        { "Comp Rayo", "COMPRESOR", 0xffff4d7d, {
            { "Entrada", 0, 30, 8, "dB", false }, { "Ratio", 2, 20, 4, ":1", true }, { "Ataque", 0.05f, 5, 0.5f, "ms", true },
            { "Release", 50, 800, 150, "ms", true }, { "Salida", -18, 18, 0, "dB", false }, { "Mezcla", 0, 100, 100, "%", false } } },
        { "Comp Luz", "COMPRESOR", 0xffb57bff, {
            { "Umbral", -40, 0, -18, "dB", false }, { "Ganancia", 0, 18, 3, "dB", false }, { "Filtro detector", 20, 500, 90, "Hz", true },
            { "Mezcla", 0, 100, 100, "%", false }, NOKNOB, NOKNOB } },
        { "De-Esser", "VOCES", 0xff6c8cff, {
            { "Frecuencia", 3000, 10000, 6000, "Hz", true }, { "Umbral", -50, 0, -28, "dB", false }, { "Rango", 0, 18, 8, "dB", false },
            { "Escuchar", 0, 1, 0, "", false }, NOKNOB, NOKNOB } },
        { "Aire", "VOCES", 0xff9be7ff, {
            { "Aire", 0, 12, 3, "dB", false }, { "Presencia", 0, 6, 1, "dB", false }, { "Salida", -12, 12, 0, "dB", false },
            NOKNOB, NOKNOB, NOKNOB } },
        { "Microfono", "MICROFONOS", 0xffe8e26a, {
            { "Modelo", 0, 4, 0, "", false }, { "Cantidad", 0, 100, 80, "%", false }, { "Cercania", -6, 6, 0, "dB", false },
            { "Aire", -6, 6, 0, "dB", false }, { "Salida", -12, 12, 0, "dB", false }, NOKNOB } },
    };
    return table[(type >= 0 && type < NumTypes) ? type : 0];
}

inline const char* micName (int i)
{
    static const char* names[] = { "Valvula brillante", "Valvula calida", "Condensador estudio", "Dinamico locucion", "Telefono" };
    return names[std::clamp (i, 0, 4)];
}

inline float toReal (const KnobInfo& k, float v)
{
    v = std::clamp (v, 0.f, 1.f);
    return k.isLog ? k.min * std::pow (k.max / k.min, v) : k.min + (k.max - k.min) * v;
}

inline float toNorm (const KnobInfo& k, float real)
{
    return k.isLog ? std::log (real / k.min) / std::log (k.max / k.min) : (real - k.min) / (k.max - k.min);
}

inline float dbToGain (float db) { return std::pow (10.f, db / 20.f); }
inline float gainToDb (float g)  { return 20.f * std::log10 (std::max (g, 1.0e-6f)); }

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] {}, z2[2] {};

    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }

    float run (int ch, float x)
    {
        const double y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return (float) y;
    }

    void set (double B0, double B1, double B2, double A0, double A1, double A2)
    {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }

    static double omega (double sr, double f) { return 2.0 * kPi * std::clamp (f, 10.0, sr * 0.45) / sr; }

    void lowPass (double sr, double f, double q)
    {
        const double w = omega (sr, f), c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highPass (double sr, double f, double q)
    {
        const double w = omega (sr, f), c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void peak (double sr, double f, double q, double db)
    {
        const double w = omega (sr, f), c = std::cos (w), al = std::sin (w) / (2 * q), A = std::pow (10.0, db / 40.0);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void shelf (double sr, double f, double db, bool high)
    {
        const double w = omega (sr, f), c = std::cos (w), A = std::pow (10.0, db / 40.0);
        const double k = 2 * std::sqrt (A) * std::sin (w) / 2 * std::sqrt (2.0);
        const double s = high ? -1.0 : 1.0;
        set (A * ((A + 1) - s * (A - 1) * c + k), 2 * s * A * ((A - 1) - s * (A + 1) * c), A * ((A + 1) - s * (A - 1) * c - k),
             (A + 1) + s * (A - 1) * c + k, -2 * s * ((A - 1) + s * (A + 1) * c), (A + 1) + s * (A - 1) * c - k);
    }
};

// Saturacion tanh con antialiasing por antiderivada (menos aspereza digital).
struct SoftClip
{
    double x1[2] {};
    void reset() { x1[0] = x1[1] = 0; }
    static double F (double x) { const double a = std::abs (x); return a + std::log1p (std::exp (-2 * a)) - std::log (2.0); }
    float run (int ch, float in, float bias)
    {
        const double x = in + bias, p = x1[ch] + bias, d = x - p;
        x1[ch] = in;
        const double y = std::abs (d) < 1.0e-4 ? std::tanh (0.5 * (x + p)) : (F (x) - F (p)) / d;
        return (float) (y - std::tanh ((double) bias));
    }
};

class Module
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }

    void reset()
    {
        for (auto& f : bq) { f = Biquad(); }
        clip.reset();
        env = env2 = 0; slow = 0; low[0] = low[1] = dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0;
        primed = false;
    }

    // knobs: valores normalizados 0..1. right puede ser igual a nullptr (mono).
    // Devuelve la reduccion de ganancia maxima en dB.
    float process (int type, float* left, float* right, int numSamples, const float* knobs)
    {
        if (type <= Empty || type >= NumTypes) return 0.f;
        float maxGr = 0.f;
        float* ch[2] = { left, right };
        const int nc = right != nullptr ? 2 : 1;

        for (int start = 0; start < numSamples; start += 32)
        {
            const int n = std::min (32, numSamples - start);
            float p[kNumKnobs];
            const float a = primed ? (float) (1.0 - std::exp (-n / (0.02 * sr))) : 1.f;
            for (int i = 0; i < kNumKnobs; ++i)
            {
                smooth[i] += a * (knobs[i] - smooth[i]);
                p[i] = toReal (info (type).knobs[i], smooth[i]);
            }
            primed = true;
            // Los selectores saltan de golpe, sin suavizado.
            if (type == Microfono) p[0] = toReal (info (type).knobs[0], knobs[0]);
            if (type == DeEsser)   p[3] = knobs[3];

            float* c[2] = { ch[0] + start, nc > 1 ? ch[1] + start : nullptr };
            switch (type)
            {
                case Valvula:   valvula (c, nc, n, p); break;
                case Cinta:     cinta (c, nc, n, p); break;
                case EqConsola: eqConsola (c, nc, n, p); break;
                case EqSeda:    eqSeda (c, nc, n, p); break;
                case CompRayo:  maxGr = std::max (maxGr, compRayo (c, nc, n, p)); break;
                case CompLuz:   maxGr = std::max (maxGr, compLuz (c, nc, n, p)); break;
                case DeEsser:   maxGr = std::max (maxGr, deEsser (c, nc, n, p)); break;
                case Aire:      aire (c, nc, n, p); break;
                case Microfono: microfono (c, nc, n, p); break;
                default: break;
            }
        }
        return maxGr;
    }

private:
    double sr = 44100.0;
    Biquad bq[9];
    SoftClip clip;
    float smooth[kNumKnobs] {};
    float env = 0, env2 = 0, slow = 0, low[2] {}, dcX[2] {}, dcY[2] {};
    bool primed = false;

    float coef (double seconds) const { return (float) std::exp (-1.0 / (seconds * sr)); }

    float dcBlock (int c, float x)
    {
        const float y = x - dcX[c] + (float) (1.0 - 2 * kPi * 10.0 / sr) * dcY[c];
        dcX[c] = x; dcY[c] = y;
        return y;
    }

    void valvula (float* const* c, int nc, int n, const float* p)
    {
        const float drive = dbToGain (p[0]), bias = p[1] * 0.006f, out = dbToGain (p[3]) / std::sqrt (drive), mix = p[4] * 0.01f;
        bq[0].lowPass (sr, p[2], 0.707);
        for (int ch = 0; ch < nc; ++ch)
            for (int i = 0; i < n; ++i)
            {
                const float dry = c[ch][i];
                const float wet = bq[0].run (ch, dcBlock (ch, clip.run (ch, dry * drive, bias))) * out;
                c[ch][i] = dry + mix * (wet - dry);
            }
    }

    void cinta (float* const* c, int nc, int n, const float* p)
    {
        const float drive = dbToGain (p[0]), out = dbToGain (p[3]) / std::sqrt (drive), mix = p[4] * 0.01f;
        bq[0].peak (sr, 90.0, 0.8, p[1]);
        bq[1].lowPass (sr, p[2], 0.6);
        for (int ch = 0; ch < nc; ++ch)
            for (int i = 0; i < n; ++i)
            {
                const float dry = c[ch][i];
                const float wet = bq[1].run (ch, clip.run (ch, bq[0].run (ch, dry) * drive, 0.f)) * out;
                c[ch][i] = dry + mix * (wet - dry);
            }
    }

    void runFilters (float* const* c, int nc, int n, int numFilters, float gain)
    {
        for (int ch = 0; ch < nc; ++ch)
            for (int i = 0; i < n; ++i)
            {
                float x = c[ch][i];
                for (int f = 0; f < numFilters; ++f) x = bq[f].run (ch, x);
                c[ch][i] = x * gain;
            }
    }

    // Ecualizador grafico de 9 bandas.
    void eqConsola (float* const* c, int nc, int n, const float* p)
    {
        static const double freqs[9] = { 60, 120, 250, 500, 1000, 2000, 4000, 8000, 16000 };
        for (int b = 0; b < 9; ++b) bq[b].peak (sr, freqs[b], 1.4, p[b]);
        runFilters (c, nc, n, 9, dbToGain (p[9]));
    }

    void eqSeda (float* const* c, int nc, int n, const float* p)
    {
        bq[0].shelf (sr, 70.0, p[0], false);
        bq[1].shelf (sr, 220.0, -p[1], false);
        bq[2].peak (sr, p[3], p[4], p[2]);
        bq[3].shelf (sr, 10000.0, -p[5], true);
        runFilters (c, nc, n, 4, 1.f);
    }

    void aire (float* const* c, int nc, int n, const float* p)
    {
        bq[0].shelf (sr, 12000.0, p[0], true);
        bq[1].peak (sr, 4800.0, 0.8, p[1]);
        runFilters (c, nc, n, 2, dbToGain (p[2]));
    }

    // Compresor rapido (estilo FET). Detector estereo enlazado.
    float compRayo (float* const* c, int nc, int n, const float* p)
    {
        const float in = dbToGain (p[0]), slope = 1.f - 1.f / p[1], out = dbToGain (p[4]), mix = p[5] * 0.01f;
        const float att = coef (p[2] * 0.001), rel = coef (p[3] * 0.001);
        float maxGr = 0;
        for (int i = 0; i < n; ++i)
        {
            float peak = 0;
            for (int ch = 0; ch < nc; ++ch) peak = std::max (peak, std::abs (c[ch][i] * in));
            const float target = std::max (0.f, gainToDb (peak) + 18.f) * slope;
            env = target + (target > env ? att : rel) * (env - target);
            maxGr = std::max (maxGr, env);
            const float g = dbToGain (-env);
            for (int ch = 0; ch < nc; ++ch)
            {
                const float dry = c[ch][i];
                const float wet = std::tanh (dry * in * g) * out;
                c[ch][i] = dry + mix * (wet - dry);
            }
        }
        return maxGr;
    }

    // Compresor suave (estilo optico): release que depende de cuanto tiempo lleva comprimiendo.
    float compLuz (float* const* c, int nc, int n, const float* p)
    {
        const float thr = p[0], out = dbToGain (p[1]), mix = p[3] * 0.01f;
        const float det = coef (0.010), att = coef (0.012), fast = coef (0.060), slowRel = coef (1.2), memory = coef (0.8);
        bq[0].highPass (sr, p[2], 0.707);
        float maxGr = 0;
        for (int i = 0; i < n; ++i)
        {
            float power = 0;
            for (int ch = 0; ch < nc; ++ch) { const float s = bq[0].run (ch, c[ch][i]); power = std::max (power, s * s); }
            env2 = power + det * (env2 - power);
            const float over = gainToDb (std::sqrt (env2)) - thr;
            // rodilla de 10 dB, ratio 3:1
            const float knee = 10.f;
            float target = over <= -knee / 2 ? 0.f : over >= knee / 2 ? over : (over + knee / 2) * (over + knee / 2) / (2 * knee);
            target *= 2.f / 3.f;
            slow = target + memory * (slow - target);
            const float rel = slow > 3.f ? slowRel : fast;
            env = target + (target > env ? att : rel) * (env - target);
            maxGr = std::max (maxGr, env);
            const float g = dbToGain (-env) * out;
            for (int ch = 0; ch < nc; ++ch) c[ch][i] *= 1.f + mix * (g - 1.f);
        }
        return maxGr;
    }

    float deEsser (float* const* c, int nc, int n, const float* p)
    {
        const float freq = p[0], thr = p[1], range = p[2];
        const bool listen = p[3] > 0.5f;
        const float k = (float) std::exp (-2 * kPi * std::min ((double) freq, sr * 0.45) / sr);
        const float att = coef (0.001), rel = coef (0.060);
        bq[0].highPass (sr, freq, 0.9);
        float maxGr = 0;
        for (int i = 0; i < n; ++i)
        {
            float peak = 0;
            for (int ch = 0; ch < nc; ++ch) peak = std::max (peak, std::abs (bq[0].run (ch, c[ch][i])));
            env = peak + (peak > env ? att : rel) * (env - peak);
            const float gr = std::clamp ((gainToDb (env) - thr) * 0.8f, 0.f, range);
            maxGr = std::max (maxGr, gr);
            const float g = dbToGain (-gr);
            for (int ch = 0; ch < nc; ++ch)
            {
                const float x = c[ch][i];
                low[ch] = (1 - k) * x + k * low[ch];
                const float high = x - low[ch];
                c[ch][i] = listen ? high : low[ch] + g * high;
            }
        }
        return maxGr;
    }

    // Color de microfono: curvas aproximadas de cada familia, no mediciones de un equipo real.
    void microfono (float* const* c, int nc, int n, const float* p)
    {
        struct Curve { float hp, bodyHz, bodyDb, mudHz, mudDb, presHz, presDb, presQ, airDb, lp, drive; };
        static const Curve curves[5] = {
            {  80, 180, 1.0f,  350, -3.0f, 5500, 3.0f, 0.8f,  5.0f, 20000, 1.2f },
            {  40, 130, 3.0f,  400, -1.0f, 3500, 2.0f, 0.7f,  1.5f, 17000, 1.8f },
            {  50, 120, 1.0f,  300, -1.0f, 4500, 2.0f, 0.9f,  2.0f, 19000, 1.0f },
            {  70, 160, 1.5f,  450, -1.5f, 3000, 3.0f, 0.9f, -2.0f, 14000, 1.3f },
            { 400, 800, 2.0f,  250, -6.0f, 1800, 6.0f, 1.0f, -6.0f,  3400, 2.5f },
        };
        const Curve& m = curves[std::clamp ((int) std::lround (p[0]), 0, 4)];
        const float amt = p[1] * 0.01f;
        bq[0].highPass (sr, 20.0 + (m.hp - 20.0) * amt, 0.707);
        bq[1].peak (sr, m.bodyHz, 0.8, m.bodyDb * amt + p[2]);
        bq[2].peak (sr, m.mudHz, 1.1, m.mudDb * amt);
        bq[3].peak (sr, m.presHz, m.presQ, m.presDb * amt);
        bq[4].shelf (sr, 11000.0, m.airDb * amt + p[3], true);
        const double top = std::min (20000.0, sr * 0.45);
        bq[5].lowPass (sr, top * std::pow (std::min ((double) m.lp, top) / top, (double) amt), 0.707);
        const float drive = 1.f + (m.drive - 1.f) * amt, out = dbToGain (p[4]);
        const float sat = std::clamp ((drive - 1.f) * 1.5f, 0.f, 1.f);
        for (int ch = 0; ch < nc; ++ch)
            for (int i = 0; i < n; ++i)
            {
                float x = c[ch][i];
                for (int f = 0; f < 6; ++f) x = bq[f].run (ch, x);
                const float wet = clip.run (ch, x * drive, 0.f) / drive;
                c[ch][i] = (x + sat * (wet - x)) * out;
            }
    }
};

} // namespace r44
