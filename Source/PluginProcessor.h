#pragma once
// ============================================================================
//  SHABANI MPC ONE — procesador de audio (VST3, sintetizador sampler)
//  32 pads (2 bancos × 16) · Key Lock (por defecto ON) · Key Shift
//  Keyboard Mode · BPM Sync · Chop ANALYZE/SLICER/RANDOM
//  Detección de tonalidad con confirmación en pantalla (regla del proyecto)
//  Salidas: Main + Out2..Out5 (routing por pad, como Serato Sample)
// ============================================================================

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include "Core/ShabaniDefs.h"
#include "Core/ShabaniAnalysis.h"
#include "Core/ShabaniVoice.h"

#include <array>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

class ShabaniAudioProcessor;
class ShabaniEditor;

// ---------------------------------------------------------------------------
//  Sample cargado (referencia contada: se comparte UI / audio / análisis)
// ---------------------------------------------------------------------------
struct SampleData : public juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<SampleData>;

    juce::AudioBuffer<float> audio;              // estéreo (mono duplicado)
    double sampleRate = 44100.0;
    int length = 0;
    juce::String name, path;

    shabani::WaveformPeaks peaks;                // picos por bloque (pantalla)
    std::vector<std::pair<float, float>> onsets; // (pos 0..1, fuerza 0..1)
    shabani::AnalysisResult analysis;

    static Ptr create() { return *new SampleData(); }
private:
    SampleData() = default;
};

// ---------------------------------------------------------------------------
//  Hilo de análisis (picos + onsets + BPM + tonalidad), fuera del hilo de UI
// ---------------------------------------------------------------------------
class AnalyzerThread : public juce::Thread
{
public:
    AnalyzerThread (ShabaniAudioProcessor& p, SampleData::Ptr s);
    void run() override;
private:
    ShabaniAudioProcessor& owner;
    SampleData::Ptr sample;
};

// ---------------------------------------------------------------------------
//  Procesador
// ---------------------------------------------------------------------------
class ShabaniAudioProcessor : public juce::AudioProcessor
{
public:
    ShabaniAudioProcessor();
    ~ShabaniAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "SHABANI MPC ONE"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---------------- API para el editor (hilo de UI) ----------------
    SampleData::Ptr getMainSample();
    juce::SpinLock& getSampleLock() { return sampleLock; }
    void loadMainSample (const juce::File& f);
    void loadPadSample (int pad, const juce::File& f);

    shabani::PadUI getPadUI (int i) const;
    void editPad (int i, const std::function<void (shabani::PadUI&)>& fn);
    void triggerPad (int pad, float velocity);
    void releasePad (int pad);
    void stopAll();
    void applyChop (shabani::ChopMode mode, int divisions);
    void setKeyManual (int root, bool minor);
    void requestKeyAsk();
    std::pair<int, bool> getKeyInfo();          // root (-1 = sin dato), minor
    float getBpmInfo();

    void fillMiniWave (int padIdx, float* dst, int count);
    bool isPadAudible (int pad) const
    {
        return pad >= 0 && pad < shabani::kTotalPads && padAudible[(size_t) pad].load();
    }

    // ---------------- estado compartido con la UI (lock-free) ----------------
    std::atomic<int>      uiSelectedPad { 0 };
    std::atomic<int>      uiBank { 0 };
    std::atomic<bool>     keyAskPending { false };
    std::atomic<bool>     quantizeOn { false };
    std::atomic<bool>     monoOn { false };
    std::atomic<bool>     keyboardModeOn { false };
    std::atomic<uint32_t> sampleVersion { 0 };
    std::atomic<float>    uiPlayNorm { -1.0f };
    std::atomic<double>   manualBpm { 120.0 };
    std::atomic<double>   hostBpm { 120.0 };

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout makeParams();

    void copyParams();
    void noteOn (int note, float vel);
    void noteOffNote (int note);
    void startVoice (int pad, float vel, double kbSemi, SampleData::Ptr s);
    SampleData::Ptr readSampleFile (const juce::File& f);
    void startAnalysis (SampleData::Ptr s);
    void analysisFinished (SampleData::Ptr s);
    void applyChopInternal (shabani::ChopMode mode, int divisions, SampleData::Ptr s);

    juce::AudioFormatManager formatManager;
    juce::SpinLock sampleLock;
    SampleData::Ptr mainSample;
    SampleData::Ptr padSamples[shabani::kTotalPads] {};

    mutable std::mutex paramMutex;
    std::array<shabani::PadUI, shabani::kTotalPads> pads;
    std::array<shabani::PadRT,  shabani::kTotalPads> rtPads;

    std::array<shabani::VoiceCore, shabani::kMaxVoices> voices;
    std::array<int, shabani::kMaxVoices> voiceAge {};
    int voiceCounter = 0;

    std::array<std::atomic<bool>, shabani::kTotalPads> padAudible {};

    // peticiones de la UI (lock-free)
    std::atomic<int>   uiTrigPad { -1 };
    std::atomic<float> uiTrigVel { 1.0f };
    std::atomic<int>   uiRelPad { -1 };
    std::atomic<int>   uiStopReq { 0 };

    struct PendingNote { int64_t when; int note; float vel; };
    std::vector<PendingNote> pending;           // solo hilo de audio

    std::atomic<float>* pMasterGain = nullptr;
    std::atomic<float>* pKeyLock = nullptr;
    std::atomic<float>* pSync = nullptr;

    double currentSr = 44100.0;
    double hostPpq = 0.0;
    bool   hostPlaying = false;
    int64_t hostTimeSamples = 0;
    juce::AudioBuffer<float> voiceTmp;

    std::unique_ptr<AnalyzerThread> analyzer;

    friend class AnalyzerThread;
    friend class ShabaniEditor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShabaniAudioProcessor)
};
