#pragma once
// ============================================================================
//  Análisis de audio: picos coloreados para la pantalla (estilo Serato),
//  detección de onsets, BPM y tonalidad (cromagrama + perfiles de Krumhansl).
//  C++ puro, compartido entre el plugin y los tests locales.
// ============================================================================

#include "ShabaniDefs.h"
#include "ShabaniFFT.h"

#include <algorithm>

namespace shabani
{

// ---------------------------------------------------------------------------
//  Picos por bloque y banda:  rojo = graves, verde = medios, azul = agudos
// ---------------------------------------------------------------------------
struct WaveformPeaks
{
    int blockSize = 512;
    std::vector<float> low, mid, high, peak;

    void compute (const float* mono, int n, double sampleRate)
    {
        low.clear(); mid.clear(); high.clear(); peak.clear();
        if (mono == nullptr || n < 16) return;

        const double sr = sampleRate;
        constexpr double kPi = 3.14159265358979323846;
        const float a1 = (float) (1.0 - std::exp (-2.0 * kPi * 200.0 / sr));
        const float a2 = (float) (1.0 - std::exp (-2.0 * kPi * 2000.0 / sr));

        float y1 = 0.0f, y2 = 0.0f;
        double sL = 0, sM = 0, sH = 0, pk = 0;
        int inBlock = 0;

        auto flush = [&]()
        {
            const float inv = 1.0f / (float) std::max (1, inBlock);
            low .push_back ((float) std::sqrt (sL * inv));
            mid .push_back ((float) std::sqrt (sM * inv));
            high.push_back ((float) std::sqrt (sH * inv));
            peak.push_back ((float) pk);
            sL = sM = sH = pk = 0.0; inBlock = 0;
        };

        for (int i = 0; i < n; ++i)
        {
            const float x = mono[i];
            y1 += a1 * (x - y1);
            y2 += a2 * (x - y2);
            const float l = y1, m = y2 - y1, h = x - y2;
            sL += (double) l * l; sM += (double) m * m; sH += (double) h * h;
            pk = std::max (pk, (double) std::fabs (x));
            if (++inBlock == blockSize) flush();
        }
        if (inBlock > 0) flush();
    }
};

// ---------------------------------------------------------------------------
//  Onsets (inicios): pares (posición normalizada 0..1, fuerza 0..1)
// ---------------------------------------------------------------------------
inline std::vector<std::pair<float, float>> detectOnsets (const std::vector<float>& blockRms,
                                                          int blockSize, int totalSamples)
{
    std::vector<std::pair<float, float>> out;
    const int n = (int) blockRms.size();
    if (n < 8 || blockSize <= 0 || totalSamples <= 0) return out;

    std::vector<float> flux (n, 0.0f);
    for (int i = 1; i < n; ++i)
        flux[i] = std::max (0.0f, blockRms[i] - blockRms[i - 1]);

    const int W = 16;
    const float minGap = (float) (4.0 * blockSize / (double) totalSamples);
    for (int i = 2; i < n - 2; ++i)
    {
        double mean = 0.0; int cnt = 0;
        for (int k = std::max (0, i - W); k <= std::min (n - 1, i + W); ++k)
            { mean += flux[k]; ++cnt; }
        mean /= std::max (1, cnt);
        const float thr = (float) mean * 1.35f + 1e-4f;
        if (flux[i] > thr && flux[i] >= flux[i - 1] && flux[i] >= flux[i + 1])
        {
            const float pos = std::min (1.0f, std::max (0.0f,
                (float) ((double) i * blockSize / (double) totalSamples)));
            if (out.empty() || pos - out.back().first > minGap)
                out.push_back ({ pos, std::min (1.0f, flux[i] * 8.0f) });
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
//  BPM por autocorrelación del flujo de onsets (rango 60–190 BPM)
// ---------------------------------------------------------------------------
struct BpmResult { float bpm = 0.0f; float confidence = 0.0f; };

inline BpmResult detectBpm (const std::vector<float>& blockRms, int blockSize, double sampleRate)
{
    BpmResult res;
    const int n = (int) blockRms.size();
    if (n < 32 || blockSize <= 0) return res;

    std::vector<float> f (n, 0.0f);
    double mean = 0.0;
    for (int i = 1; i < n; ++i)
        { f[i] = std::max (0.0f, blockRms[i] - blockRms[i - 1]); mean += f[i]; }
    mean /= std::max (1, n - 1);
    for (auto& v : f) v -= (float) mean;

    const double bps = sampleRate / (double) blockSize;     // bloques por segundo
    const int lagMin = (int) std::max (8.0, bps * 60.0 / 190.0);
    const int lagMax = (int) std::min ((double) n / 2, bps * 60.0 / 60.0);
    if (lagMax <= lagMin) return res;

    auto scoreAt = [&] (int lag) -> double
    {
        if (lag < lagMin || lag > lagMax) return 0.0;
        double s = 0.0;
        for (int i = 0; i + lag < n; ++i) s += (double) f[i] * f[i + lag];
        return s / (double) (n - lag);
    };

    int bestLag = -1; double bestScore = 0.0, sum = 0.0;
    for (int lag = lagMin; lag <= lagMax; ++lag)
    {
        const double s = scoreAt (lag);
        sum += s;
        if (s > bestScore) { bestScore = s; bestLag = lag; }
    }
    if (bestLag < 0) return res;

    // refinado parabólico del pico
    const double sPrev = scoreAt (bestLag - 1);
    const double sNext = scoreAt (bestLag + 1);
    const double denom = sPrev - 2.0 * bestScore + sNext;
    double shift = (std::fabs (denom) > 1e-12) ? 0.5 * (sPrev - sNext) / denom : 0.0;
    shift = std::max (-0.5, std::min (0.5, shift));

    double bpm = bps * 60.0 / (std::max (1, bestLag) + shift);

    // corrección de octava hacia la banda 85–175 BPM
    if (bpm < 85.0 && scoreAt (bestLag / 2) > 0.5 * bestScore) bpm *= 2.0;
    if (bpm > 175.0 && scoreAt (bestLag * 2) > 0.5 * bestScore) bpm *= 0.5;

    res.bpm = (float) bpm;
    const double avg = sum / std::max (1, lagMax - lagMin + 1);
    res.confidence = (float) std::max (0.0, std::min (1.0,
        (bestScore / (avg + 1e-9) - 1.0) * 0.25));
    return res;
}

// ---------------------------------------------------------------------------
//  Tonalidad: cromagrama (FFT por frames) + correlación con perfiles de
//  Krumhansl-Schmuckler mayores/menores
// ---------------------------------------------------------------------------
struct KeyResult { int root = -1; bool minor = false; float confidence = 0.0f; bool valid = false; };

inline KeyResult detectKey (const float* mono, int n, double sampleRate)
{
    KeyResult res;
    if (mono == nullptr || n < 8192) return res;

    constexpr double kPi = 3.14159265358979323846;
    const int N = 4096, hop = 2048;
    const int maxFrames = (int) ((90.0 * sampleRate) / hop);

    std::vector<float> win ((size_t) N);
    makeHannWindow (win);

    double chroma[12] = { 0 };
    std::vector<float> re ((size_t) N), im ((size_t) N);

    int frames = 0;
    for (int start = 0; start + N <= n && frames < maxFrames; start += hop, ++frames)
    {
        if (frames % 16 == 0 && frames > 0) {}  // análisis rápido (< 1 s), sin interrupciones
        double energy = 0.0;
        for (int i = 0; i < N; ++i)
        {
            re[i] = mono[start + i] * win[i];
            im[i] = 0.0f;
            energy += re[i] * re[i];
        }
        if (energy / N < 1e-7) continue;      // frame de silencio
        fftInPlace (re, im);
        for (int k = 1; k < N / 2; ++k)
        {
            const double freq = (double) k * sampleRate / N;
            if (freq < 70.0 || freq > 2100.0) continue;
            const double mag = std::sqrt (re[k] * re[k] + im[k] * im[k]);
            // distancia en semitonos desde A4 (440 Hz) → clase de pitch con C = 0
            const long pc = std::lround (12.0 * std::log2 (freq / 440.0)) + 9;
            chroma[(( (int) pc % 12) + 12) % 12] += mag;
        }
    }
    if (frames == 0) return res;

    double sum = 0.0;
    for (double c : chroma) sum += c;
    if (sum < 1e-9) return res;
    double c[12];
    for (int i = 0; i < 12; ++i) c[i] = chroma[i] / sum;

    static const double MAJ[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09,
                                    2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    static const double MIN[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53,
                                    2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

    auto pearson = [] (const double* a, const double* b)
    {
        double sa = 0, sb = 0, saa = 0, sbb = 0, sab = 0;
        for (int i = 0; i < 12; ++i)
            { sa += a[i]; sb += b[i]; saa += a[i] * a[i]; sbb += b[i] * b[i]; sab += a[i] * b[i]; }
        const double cov = 12.0 * sab - sa * sb;
        const double d = std::sqrt (std::max (1e-12,
            (12.0 * saa - sa * sa) * (12.0 * sbb - sb * sb)));
        return cov / d;
    };

    double best = -2.0, second = -2.0;
    int bestRoot = -1; bool bestMinor = false;
    for (int r = 0; r < 12; ++r)
    {
        double rot[12];
        for (int i = 0; i < 12; ++i) rot[i] = c[(i + r) % 12];
        const double cmaj = pearson (rot, MAJ);
        const double cmin = pearson (rot, MIN);
        if (cmaj > best) { second = best; best = cmaj; bestRoot = r; bestMinor = false; }
        else if (cmaj > second) second = cmaj;
        if (cmin > best) { second = best; best = cmin; bestRoot = r; bestMinor = true; }
        else if (cmin > second) second = cmin;
    }

    res.root = bestRoot;
    res.minor = bestMinor;
    res.confidence = (float) std::max (0.0, std::min (1.0,
        (best - second) / (std::fabs (best) + 1e-9)));
    res.valid = best > 0.5;
    return res;
}

// ---------------------------------------------------------------------------
//  Chopping: ANALYZE / SLICER / RANDOM → marcas normalizadas (marks[0] = 0)
//  El pad i cubre [marks[i], marks[i+1]); los pads sobrantes quedan vacíos.
// ---------------------------------------------------------------------------
struct ChopPlan { std::vector<double> marks; };

inline ChopPlan makeChop (ChopMode mode,
                          const std::vector<std::pair<float, float>>& onsets,
                          int divisions, uint64_t seed = 12345)
{
    ChopPlan plan;
    divisions = std::max (1, std::min (16, divisions));
    auto& m = plan.marks;
    m.push_back (0.0);

    if (mode == ChopMode::Slicer)
    {
        for (int i = 1; i < divisions; ++i) m.push_back ((double) i / divisions);
        m.push_back (1.0);
        return plan;
    }

    if (mode == ChopMode::Random)
    {
        uint64_t s = seed * 6364136223846793005ULL + 1442695040888963407ULL;
        auto rnd = [&]() { s = s * 6364136223846793005ULL + 1442695040888963407ULL;
                           return (double) ((s >> 11) & 0x1FFFFFFFULL) / 268435456.0; };
        std::vector<double> r;
        for (int i = 1; i < divisions; ++i)
        {
            double v = 0.0;
            for (int tries = 0; tries < 64; ++tries)
            {
                v = rnd();
                bool ok = v > 0.02 && v < 0.98;   // separación también de 0.0 y 1.0
                for (double x : m)
                    if (std::fabs (x - v) < 0.02) { ok = false; break; }
                if (ok)
                    for (double x : r)
                        if (std::fabs (x - v) < 0.02) { ok = false; break; }
                if (ok) break;
            }
            r.push_back (v);
        }
        std::sort (r.begin(), r.end());
        for (double v : r) m.push_back (v);
        m.push_back (1.0);
        return plan;
    }

    // ANALYZE: el onset más fuerte de cada segmento; si no hay, el borde
    for (int i = 0; i < divisions; ++i)
    {
        const double a = (double) i / divisions, b = (double) (i + 1) / divisions;
        std::pair<float, float> best { -1.0f, 0.0f };
        for (auto& o : onsets)
            if (o.first >= a && o.first < b && o.second > best.second) best = o;
        const double mark = (best.first >= 0.0f) ? (double) best.first : b;
        const double use = std::max (mark, m.back() + 0.004);
        m.push_back (std::min (1.0, use));
    }
    if (m.back() < 0.999) m.back() = 1.0;
    return plan;
}

// ---------------------------------------------------------------------------
//  Downmix a mono
// ---------------------------------------------------------------------------
inline std::vector<float> toMono (const float* l, const float* r, int n)
{
    std::vector<float> m ((size_t) std::max (0, n), 0.0f);
    if (l == nullptr) return m;
    if (r == nullptr) std::copy (l, l + n, m.begin());
    else for (int i = 0; i < n; ++i) m[(size_t) i] = 0.5f * (l[i] + r[i]);
    return m;
}

} // namespace shabani
