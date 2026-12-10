#pragma once
// ============================================================================
//  VoiceCore: una nota activa de un pad. Encapsula posición de lectura,
//  envolvente, loop/reverse y la cadena de pitch/tempo:
//
//    · Key Lock OFF (modo MPC clásico): tono y velocidad enlazados.
//      La lectura avanza a rate = velocidad × tono (resample).
//
//    · Key Lock ON (estilo Serato "Key Shift" / "Time Stretch"):
//      la lectura avanza a rate = velocidad y el shifter granular aplica
//      ratio = tonoDeseado / velocidad → el tono cambia sin afectar al
//      tempo (o el tempo cambia sin afectar al tono). Un solo motor.
// ============================================================================
#include "ShabaniDefs.h"
#include "ShabaniPitchShifter.h"

namespace shabani
{

class VoiceCore
{
public:
    bool   active = false;
    int    padIdx = -1;
    int    note   = -1;
    double pos    = 0.0;      // posición de lectura en muestras del sample
    int    dir    = 1;
    float  env    = 0.0f;     // 0..1
    int    stage  = 0;        // 0 = off, 1 = attack, 2 = play, 3 = release
    PitchShifter shifter;
    float  lpL = 0.0f, lpR = 0.0f;   // estado del filtro lowpass por voz

    void trigger (const PadRT& pad, int srcLen, double hostSr, float velocity,
                  double speedMul, double pitchTotal, bool keyLock)
    {
        s0 = pad.cueStart * srcLen;
        s1 = pad.cueEnd   * srcLen;
        if (s1 - s0 < 64.0 || srcLen < 64) { active = false; return; }

        dir = pad.reverse ? -1 : 1;
        pos = pad.reverse ? s1 - 1.0 : s0;
        vel = velocity;
        padHold = pad.hold;
        looping = pad.loop;
        gateHeld = true;

        rate = keyLock ? speedMul : speedMul * pitchTotal;
        shifter.prepare (hostSr);
        shifter.setRatio (keyLock
            ? (float) std::min (16.0, std::max (0.0625, pitchTotal / std::max (1e-6, speedMul)))
            : 1.0f);

        if (pad.attack < 0.002f) { env = 1.0f; stage = 2; }
        else                     { env = 0.0f; stage = 1; }
        invAtk = 1.0 / std::max (0.002, (double) pad.attack);
        invRel = 1.0 / std::max (0.005, (double) pad.release);
        fade = 1.0f; fadeCnt = -1;
        lpL = lpR = 0.0f;
        active = true;
    }

    void noteOff()
    {
        gateHeld = false;
        if (stage == 2) stage = 3;
        if (!padHold) looping = false;
    }

    void killFast()
    {
        gateHeld = false;
        if (stage != 0) stage = 3;
        invRel = 1.0 / 0.015;
        looping = false;
    }

    // Renderiza n muestras estéreo. srcR puede ser nullptr (mono duplicado).
    void render (const float* srcL, const float* srcR, int len,
                 double hostSr, const PadRT& pad,
                 float* outL, float* outR, int n)
    {
        if (!active)
        {
            for (int i = 0; i < n; ++i) { outL[i] = 0.0f; outR[i] = 0.0f; }
            return;
        }

        for (int i = 0; i < n; ++i)
        {
            // gestión de región y wrap
            if (dir > 0 ? (pos >= s1) : (pos < s0))
            {
                if (looping && gateHeld)
                    pos = (dir > 0) ? s0 + (pos - s1) : s1 - (s0 - pos);
                else if (fadeCnt < 0)
                    fadeCnt = fadeLen;                       // fade de salida
            }
            if (!active) { outL[i] = 0.0f; outR[i] = 0.0f; continue; }

            const int i0 = (int) std::min ((double) len - 2.0, std::max (0.0, pos));
            const float fr = (float) (pos - i0);
            const float l = srcL[i0] + (srcL[i0 + 1] - srcL[i0]) * fr;

            float xL = 0.0f, xR = 0.0f;
            if (srcR != nullptr)
            {
                const float r = srcR[i0] + (srcR[i0 + 1] - srcR[i0]) * fr;
                shifter.process (l, r, xL, xR);
            }
            else
            {
                shifter.process (l, l, xL, xR);
            }

            // envolvente
            if (stage == 1)
            {
                env += (float) (invAtk / hostSr);
                if (env >= 1.0f) { env = 1.0f; stage = 2; }
            }
            else if (stage == 3)
            {
                env -= (float) (invRel / hostSr);
                if (env <= 0.0f) { env = 0.0f; active = false; }
            }
            if (padHold && !gateHeld && stage == 2) stage = 3;

            // fade de salida al terminar la región (evita clicks)
            if (fadeCnt > 0)
            {
                fade = std::max (0.0f, fade - 1.0f / (float) fadeLen);
                if (--fadeCnt == 0) active = false;
            }

            outL[i] = xL * env * vel * fade;
            outR[i] = xR * env * vel * fade;

            pos += dir * rate;
        }
    }

private:
    double s0 = 0.0, s1 = 0.0, rate = 1.0, invAtk = 200.0, invRel = 4.0;
    float vel = 1.0f, fade = 1.0f;
    int fadeCnt = -1;
    static constexpr int fadeLen = 128;   // ~3 ms a 44.1 kHz
    bool gateHeld = false, padHold = false, looping = false;
};

} // namespace shabani
