#pragma once
// ============================================================================
//  FFT radix-2 iterativa en sitio (C++ puro). El tamaño debe ser potencia de 2.
//  Se usa para el cromagrama de la detección de tonalidad.
// ============================================================================

#include <cmath>
#include <utility>
#include <vector>

namespace shabani
{

inline void fftInPlace (std::vector<float>& re, std::vector<float>& im)
{
    const size_t n = re.size();
    if (n < 2 || (n & (n - 1)) != 0 || im.size() != n)
        return;

    // reordenación bit-reversal
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); }
    }

    constexpr double kPi = 3.14159265358979323846;
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2.0 * kPi / (double) len;
        const double wr = std::cos (ang), wi = std::sin (ang);
        for (size_t i = 0; i < n; i += len)
        {
            double cwr = 1.0, cwi = 0.0;
            for (size_t k = 0; k < len / 2; ++k)
            {
                const size_t a = i + k, b = i + k + len / 2;
                const float vr = (float) (re[b] * cwr - im[b] * cwi);
                const float vi = (float) (re[b] * cwi + im[b] * cwr);
                re[b] = re[a] - vr; im[b] = im[a] - vi;
                re[a] += vr;        im[a] += vi;
                const double nwr = cwr * wr - cwi * wi;
                cwi = cwr * wi + cwi * wr;
                cwr = nwr;
            }
        }
    }
}

inline void makeHannWindow (std::vector<float>& w)
{
    const size_t n = w.size();
    constexpr float kPi = 3.14159265358979323846f;
    for (size_t i = 0; i < n; ++i)
        w[i] = 0.5f - 0.5f * std::cos (2.0f * kPi * (float) i / (float) n);
}

} // namespace shabani
