// ============================================================================
//  Tests del núcleo DSP de SHABANI MPC ONE (C++ puro, sin JUCE)
//  Compilar:  g++ -std=c++17 -O2 -I Source/Core Tests/test_dsp.cpp -o tests
//  Verifica que lo que llega a FL Studio se comporta como Serato Sample:
//  Key Shift (tono sin cambiar tempo), Key Lock (tempo sin cambiar tono),
//  modo MPC enlazado, tonalidad, BPM, chopping y la voz de reproducción.
// ============================================================================
#include "ShabaniDefs.h"
#include "ShabaniFFT.h"
#include "ShabaniPitchShifter.h"
#include "ShabaniAnalysis.h"
#include "ShabaniVoice.h"

#include <cstdio>
#include <cmath>

static int failures = 0;

#define CHECK(cond, msg) do { if (cond) { std::printf ("  [PASS] %s\n", msg); } \
                              else { std::printf ("  [FAIL] %s\n", msg); ++failures; } } while (false)

static constexpr double kPi = 3.14159265358979323846;

// frecuencia dominante estimada por cruces por cero ascendentes
static double countFreq (const std::vector<float>& x, double sr)
{
    int crossings = 0;
    for (size_t i = 1; i < x.size(); ++i)
        if (x[i - 1] < 0.0f && x[i] >= 0.0f) ++crossings;
    return crossings * sr / (double) x.size();
}

static std::vector<float> sine (double freq, double seconds, double sr, float amp = 0.5f)
{
    std::vector<float> v ((size_t) (seconds * sr), 0.0f);
    for (size_t i = 0; i < v.size(); ++i)
        v[i] = amp * (float) std::sin (2.0 * kPi * freq * (double) i / sr);
    return v;
}

// -- Key Shift puro: ratio 2 → 440 Hz → 880 Hz, misma duración ---------------
static void testPitchOnly (double sr)
{
    std::printf ("* PitchShifter: Key Shift +12 (440 Hz → 880 Hz)\n");
    shabani::PitchShifter ps; ps.prepare (sr);
    ps.setRatio (2.0f);
    auto in = sine (440.0, 2.0, sr);
    std::vector<float> out (in.size(), 0.0f);
    for (size_t i = 0; i < in.size(); ++i)
        ps.process (in[i], in[i], out[i], out[i]);

    const size_t skip = (size_t) (0.15 * sr);
    std::vector<float> seg (out.begin() + skip, out.end() - skip);
    const double f = countFreq (seg, sr);
    std::printf ("    freq medida: %.1f Hz (esperado ~880)\n", f);
    CHECK (f > 810.0 && f < 950.0, "tono desplazado a ~880 Hz");
    CHECK (out.size() == in.size(), "duración conservada");
    double rms = 0.0;
    for (float v : seg) rms += v * v;
    rms = std::sqrt (rms / (double) seg.size());
    CHECK (rms > 0.25 && rms < 0.60, "nivel de salida razonable");
}

// -- Key Lock: leer a velocidad x2 con shifter ratio 0.5 → tempo x2, tono igual
static void testKeyLockSpeed (double sr)
{
    std::printf ("* Key Lock: velocidad x2 sin cambiar el tono (time stretch)\n");
    shabani::PitchShifter ps; ps.prepare (sr);
    ps.setRatio (0.5f);
    auto src = sine (440.0, 3.0, sr);
    const double v = 2.0;
    const int outLen = (int) ((double) src.size() / v);
    std::vector<float> out ((size_t) outLen, 0.0f);
    double pos = 0.0;
    for (int i = 0; i < outLen; ++i)
    {
        const int i0 = (int) pos;
        const float fr = (float) (pos - i0);
        const float s = src[(size_t) i0] + (src[(size_t) i0 + 1] - src[(size_t) i0]) * fr;
        ps.process (s, s, out[i], out[i]);
        pos += v;
    }
    const size_t skip = (size_t) (0.15 * sr);
    std::vector<float> seg (out.begin() + skip, out.end() - skip);
    const double f = countFreq (seg, sr);
    std::printf ("    freq medida: %.1f Hz (esperado ~440), duración %.2f s\n", f, out.size() / sr);
    CHECK (f > 405.0 && f < 480.0, "tono preservado con velocidad x2");
    CHECK (std::fabs ((double) out.size() / sr - 1.5) < 0.01, "duración = origen / 2");
}

// -- Modo MPC clásico (key lock off): tono y velocidad enlazados -------------
static void testLinkedMode (double sr)
{
    std::printf ("* Modo MPC (tono+velocidad enlazados): v=2 → 880 Hz\n");
    auto src = sine (440.0, 2.0, sr);
    const double v = 2.0;
    const int outLen = (int) ((double) src.size() / v);
    std::vector<float> out ((size_t) outLen, 0.0f);
    double pos = 0.0;
    for (int i = 0; i < outLen; ++i)
    {
        const int i0 = (int) pos;
        const float fr = (float) (pos - i0);
        out[(size_t) i] = src[(size_t) i0] + (src[(size_t) i0 + 1] - src[(size_t) i0]) * fr;
        pos += v;
    }
    std::vector<float> seg (out.begin() + (size_t) (0.05 * sr), out.end());
    const double f = countFreq (seg, sr);
    std::printf ("    freq medida: %.1f Hz (esperado ~880)\n", f);
    CHECK (f > 810.0 && f < 950.0, "resample clásico sube el tono");
}

// -- Tonalidad ---------------------------------------------------------------
static void testKeys (double sr)
{
    std::printf ("* Detección de tonalidad\n");
    {
        auto c = sine (261.63, 2.5, sr, 0.40f);
        auto e = sine (329.63, 2.5, sr, 0.30f);
        auto g = sine (392.00, 2.5, sr, 0.30f);
        for (size_t i = 0; i < c.size(); ++i) c[i] += e[i] + g[i];
        auto r = shabani::detectKey (c.data(), (int) c.size(), sr);
        std::printf ("    Do mayor → %s%s conf=%.2f\n", shabani::pitchClassName (r.root),
                     r.minor ? "m" : "", r.confidence);
        CHECK (r.valid && r.root == 0 && !r.minor, "Do mayor detectado");
    }
    {
        auto a = sine (220.00, 2.5, sr, 0.40f);
        auto c = sine (261.63, 2.5, sr, 0.30f);
        auto e = sine (329.63, 2.5, sr, 0.30f);
        for (size_t i = 0; i < a.size(); ++i) a[i] += c[i] + e[i];
        auto r = shabani::detectKey (a.data(), (int) a.size(), sr);
        std::printf ("    La menor → %s%s conf=%.2f\n", shabani::pitchClassName (r.root),
                     r.minor ? "m" : "", r.confidence);
        CHECK (r.valid && r.root == 9 && r.minor, "La menor detectado");
    }
}

// -- BPM (click track a 120) --------------------------------------------------
static void testBpm (double sr, int blockSize)
{
    std::printf ("* Detección de BPM (click a 120)\n");
    const int n = (int) (8.0 * sr);
    std::vector<float> x ((size_t) n, 0.0f);
    for (double t = 0.1; t < 7.5; t += 0.5)
    {
        const int start = (int) (t * sr);
        for (int k = 0; k < 400 && start + k < n; ++k)
            x[(size_t) (start + k)] = 0.9f * (float) std::exp (-k / 80.0)
                * (float) std::sin (2.0 * kPi * 1000.0 * k / sr);
    }
    shabani::WaveformPeaks peaks;
    peaks.blockSize = blockSize;
    peaks.compute (x.data(), n, sr);
    auto res = shabani::detectBpm (peaks.peak, blockSize, sr);
    std::printf ("    BPM medido: %.1f (esperado ~120) conf=%.2f\n", res.bpm, res.confidence);
    CHECK (res.bpm > 116.0f && res.bpm < 124.0f, "BPM 120 detectado");
}

// -- Onsets y chopping --------------------------------------------------------
static void testChop (double sr)
{
    std::printf ("* Onsets y chopping\n");
    const int n = (int) (4.0 * sr);
    std::vector<float> x ((size_t) n, 0.0f);
    const double posSec[4] = { 0.5, 1.2, 2.3, 3.4 };
    for (double t : posSec)
    {
        const int start = (int) (t * sr);
        for (int k = 0; k < 800 && start + k < n; ++k)
            x[(size_t) (start + k)] = 0.9f * (float) std::exp (-k / 150.0)
                * (float) std::sin (2.0 * kPi * 220.0 * k / sr);
    }
    shabani::WaveformPeaks peaks;
    peaks.compute (x.data(), n, sr);
    auto onsets = shabani::detectOnsets (peaks.peak, peaks.blockSize, n);
    std::printf ("    onsets: %zu (esperado 4)\n", onsets.size());
    CHECK (onsets.size() == 4, "4 onsets detectados");

    auto plan = shabani::makeChop (shabani::ChopMode::Analyze, onsets, 8);
    CHECK (plan.marks.size() == 9, "ANALYZE genera 9 marcas para 8 divisiones");
    CHECK (plan.marks.front() == 0.0 && plan.marks.back() == 1.0, "marcas de 0 a 1");
    bool inc = true;
    for (size_t i = 1; i < plan.marks.size(); ++i)
        if (plan.marks[i] <= plan.marks[i - 1]) inc = false;
    CHECK (inc, "marcas crecientes");

    auto rnd = shabani::makeChop (shabani::ChopMode::Random, {}, 16, 777);
    CHECK (rnd.marks.size() == 17, "RANDOM genera 17 marcas (16 divisiones)");
    bool gapOk = true;
    for (size_t i = 1; i < rnd.marks.size(); ++i)
        if (rnd.marks[i] - rnd.marks[i - 1] < 0.019) gapOk = false;
    CHECK (gapOk, "RANDOM respeta separación mínima");

    auto sl = shabani::makeChop (shabani::ChopMode::Slicer, {}, 4);
    CHECK (sl.marks.size() == 5 && std::fabs (sl.marks[2] - 0.5) < 1e-9, "SLICER divisiones exactas");
}

// -- VoiceCore ----------------------------------------------------------------
static void testVoice (double sr)
{
    std::printf ("* VoiceCore (trigger, región, loop/hold, reverse)\n");
    auto src = sine (440.0, 1.0, sr);
    shabani::PadRT pad;
    pad.attack = 0.0f; pad.release = 0.05f;

    {
        shabani::VoiceCore vc;
        vc.trigger (pad, (int) src.size(), sr, 1.0f, 1.0, 1.0, false);
        const int n = (int) (0.4 * sr);
        std::vector<float> l ((size_t) n, 0.0f), r ((size_t) n, 0.0f);
        vc.render (src.data(), nullptr, (int) src.size(), sr, pad, l.data(), r.data(), n);
        double rms = 0.0;
        for (float v : l) rms += v * v;
        rms = std::sqrt (rms / (double) n);
        CHECK (rms > 0.2 && rms < 0.6, "trigger reproduce con nivel");
    }
    {
        shabani::VoiceCore vc;
        shabani::PadRT p2 = pad; p2.cueEnd = 0.5;
        vc.trigger (p2, (int) src.size(), sr, 1.0f, 1.0, 1.0, false);
        const int n = (int) (1.0 * sr);
        std::vector<float> l ((size_t) n, 0.0f), r ((size_t) n, 0.0f);
        vc.render (src.data(), nullptr, (int) src.size(), sr, p2, l.data(), r.data(), n);
        CHECK (!vc.active, "región agotada → voz inactiva (Trigger)");
    }
    {
        shabani::VoiceCore vc;
        shabani::PadRT p2 = pad; p2.cueEnd = 0.5; p2.loop = true; p2.hold = true;
        vc.trigger (p2, (int) src.size(), sr, 1.0f, 1.0, 1.0, false);
        const int n = (int) (1.0 * sr);
        std::vector<float> l ((size_t) n, 0.0f), r ((size_t) n, 0.0f);
        vc.render (src.data(), nullptr, (int) src.size(), sr, p2, l.data(), r.data(), n);
        CHECK (vc.active, "loop + Hold sigue activo tras 1 s");
        vc.noteOff();
        const int m = (int) (0.3 * sr);
        std::vector<float> l2 ((size_t) m, 0.0f), r2 ((size_t) m, 0.0f);
        vc.render (src.data(), nullptr, (int) src.size(), sr, p2, l2.data(), r2.data(), m);
        CHECK (!vc.active, "noteOff con Hold → release y parada");
    }
    {
        shabani::VoiceCore vc;
        shabani::PadRT p2 = pad; p2.reverse = true; p2.cueEnd = 0.5;
        vc.trigger (p2, (int) src.size(), sr, 1.0f, 1.0, 1.0, false);
        const int n = (int) (0.3 * sr);
        std::vector<float> l ((size_t) n, 0.0f), r ((size_t) n, 0.0f);
        vc.render (src.data(), nullptr, (int) src.size(), sr, p2, l.data(), r.data(), n);
        std::vector<float> seg (l.begin() + (size_t) (0.05 * sr), l.end());
        const double f = countFreq (seg, sr);
        CHECK (f > 405.0 && f < 480.0, "reverse mantiene la frecuencia");
    }
}

int main()
{
    const double sr = 44100.0;
    std::printf ("== SHABANI MPC ONE — tests DSP ==\n");
    testPitchOnly (sr);
    testKeyLockSpeed (sr);
    testLinkedMode (sr);
    testKeys (sr);
    testBpm (sr, 512);
    testChop (sr);
    testVoice (sr);
    std::printf ("== Resultado: %s (%d fallo/s) ==\n",
                 failures == 0 ? "TODO OK" : "HAY FALLOS", failures);
    return failures == 0 ? 0 : 1;
}
