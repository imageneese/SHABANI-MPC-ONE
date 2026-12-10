#pragma once
// ============================================================================
//  SHABANI MPC ONE — núcleo DSP común (C++17 puro, sin dependencias externas)
//  Estos headers se compilan igual dentro del plugin (JUCE) y en los tests
//  locales (Tests/test_dsp.cpp), de modo que lo verificado == lo enviado.
// ============================================================================

#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace shabani
{

constexpr int kNumPadsPerBank = 16;
constexpr int kNumBanks       = 2;
constexpr int kTotalPads      = kNumPadsPerBank * kNumBanks;   // 32
constexpr int kMaxVoices      = 24;
constexpr int kNumOutPairs    = 5;    // par 0 = Main (st), pares 1..4 = Out 2..5 (st)
constexpr int kBaseNote       = 36;   // C1 = pad 1 del banco A

// ---------------------------------------------------------------------------
//  Parámetros por pad que usa el hilo de audio (POD, sin std::string)
// ---------------------------------------------------------------------------
struct PadRT
{
    float  gain      = 1.0f;      // 0..2 (lineal)
    float  pan       = 0.0f;      // -1..+1
    float  pitchSemi = 0.0f;      // -24..+24 semitonos (Key Shift)
    float  detune    = 0.0f;      // -50..+50 cents
    float  attack    = 0.005f;    // 0..2 s
    float  release   = 0.25f;     // 0..4 s
    float  filterHz  = 18000.0f;  // lowpass por pad, 40..20000 Hz
    float  speed     = 1.0f;      // 0.25..4 (time-stretch base del pad)
    double cueStart  = 0.0;       // 0..1 normalizado dentro del sample
    double cueEnd    = 1.0;       // 0..1 (cueEnd <= cueStart = pad vacío)
    bool   reverse   = false;
    bool   hold      = false;     // false = Trigger, true = Hold (gate)
    bool   loop      = false;
    bool   kbMode    = false;     // reservado (Keyboard Mode es global)
    int    routing   = 0;         // 0 = Main, 1..4 = Out 2..5
};

// Versión con datos de interfaz (nombre, color, sample propio)
struct PadUI : PadRT
{
    std::string name;
    int  colorIdx     = 0;
    bool hasOwnSample = false;
};

inline float pitchRatio (float semis, float cents = 0.0f) noexcept
{
    return std::pow (2.0f, (semis + cents / 100.0f) / 12.0f);
}

inline const char* pitchClassName (int pc) noexcept
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F",
                                     "F#", "G", "G#", "A", "A#", "B" };
    return names[((pc % 12) + 12) % 12];
}

// ---------------------------------------------------------------------------
//  Resultado del análisis del sample cargado
// ---------------------------------------------------------------------------
struct AnalysisResult
{
    int   keyRoot       = -1;    // 0..11 (C..B), -1 = sin dato
    bool  keyMinor      = false;
    float keyConfidence = 0.0f;  // 0..1
    float bpm           = 0.0f;
    float bpmConfidence = 0.0f;
    bool  analyzed      = false;
};

enum class ChopMode { Analyze, Slicer, Random };

} // namespace shabani
