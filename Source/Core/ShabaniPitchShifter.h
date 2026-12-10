#pragma once
// ============================================================================
//  PitchShifter granular de doble tap ("doppler"):
//  desplaza el tono manteniendo la duración (ratio 2 = +1 octava).
//
//  Dos taps leen el historial con ventanas sin² complementarias
//  (sin²(πφ) + cos²(πφ) = 1 → potencia constante, sin clicks al envolver).
//  Estéreo coherente: misma ventana para ambos canales, historial por canal.
//
//  Deriva del tap: d(a0)/dn = 1 - ratio  (ratio > 1 → el lag decrece).
//
//  Con Key Lock, el plugin encadena: lectura resampleada a velocidad `v`
//  (que subiría/bajaría el tono) + este shifter a ratio `tonoDeseado / v`,
//  lo que equivale al "Time Stretch" de Serato Sample sin librerías externas.
// ============================================================================
#include <algorithm>
#include <cmath>
#include <vector>

namespace shabani
{

class PitchShifter
{
public:
    void prepare (double sampleRate)
    {
        grain = std::max (256, (int) std::round (0.055 * sampleRate)); // ~55 ms
        hL.assign ((size_t) grain, 0.0f);
        hR.assign ((size_t) grain, 0.0f);
        wpos = 0; a0 = 0.0; ratio = 1.0f; target = 1.0f; xf = 1.0f;
    }

    void setRatio (float r) noexcept { target = r; }

    void process (float inL, float inR, float& outL, float& outR) noexcept
    {
        // suavizado del ratio (evita zipper en cambios)
        ratio += (target - ratio) * 0.0005f;

        // escribe la muestra actual antes de leer (tap a offset 0 la ve)
        hL[(size_t) wpos] = inL;
        hR[(size_t) wpos] = inR;

        double a1 = a0 + 0.5 * grain;
        if (a1 >= grain) a1 -= grain;

        const float p0 = (float) (a0 / grain);
        const float p1 = (float) (a1 / grain);
        float s0 = std::sin (kPi * p0); s0 *= s0;
        float s1 = std::sin (kPi * p1); s1 *= s1;

        const float gL = s0 * readAt (hL, a0) + s1 * readAt (hL, a1);
        const float gR = s0 * readAt (hR, a0) + s1 * readAt (hR, a1);

        wpos = (wpos + 1) % grain;

        // d(a0)/dn = 1 - ratio
        a0 += 1.0 - ratio;
        while (a0 < 0.0)    a0 += grain;
        while (a0 >= grain) a0 -= grain;

        // bypass suave (micro-crossfade) cuando el ratio objetivo es neutro
        const bool wantBypass = std::fabs (target - 1.0f) < 0.001f;
        xf = wantBypass ? std::min (1.0f, xf + 0.0008f)
                        : std::max (0.0f, xf - 0.0008f);

        outL = inL * xf + gL * (1.0f - xf);
        outR = inR * xf + gR * (1.0f - xf);
    }

private:
    static constexpr float kPi = 3.14159265358979323846f;

    float readAt (const std::vector<float>& h, double off) const noexcept
    {
        double idx = (double) wpos - off;
        while (idx < 0.0) idx += grain;
        const int i0 = ((int) std::floor (idx)) % grain;
        const int i1 = (i0 + 1) % grain;
        const float fr = (float) (idx - std::floor (idx));
        const float s0 = h[(size_t) i0];
        const float s1 = h[(size_t) i1];
        return s0 + (s1 - s0) * fr;
    }

    int grain = 2048;
    int wpos = 0;
    double a0 = 0.0;
    float ratio = 1.0f, target = 1.0f, xf = 1.0f;
    std::vector<float> hL, hR;
};

} // namespace shabani
