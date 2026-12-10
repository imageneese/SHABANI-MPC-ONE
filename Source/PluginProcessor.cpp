#include "PluginProcessor.h"
#include "PluginEditor.h"

// ============================================================================
//  Construcción / parámetros globales
// ============================================================================
ShabaniAudioProcessor::ShabaniAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withOutput ("Main",  juce::AudioChannelSet::stereo(), 0)
        .withOutput ("Out 2", juce::AudioChannelSet::stereo(), 1)
        .withOutput ("Out 3", juce::AudioChannelSet::stereo(), 2)
        .withOutput ("Out 4", juce::AudioChannelSet::stereo(), 3)
        .withOutput ("Out 5", juce::AudioChannelSet::stereo(), 4)),
      apvts (*this, nullptr, "PARAMS", makeParams())
{
    formatManager.registerBasicFormats();
#if JUCE_USE_FLAC
    formatManager.registerFormat (new juce::FlacAudioFormat(), true);
#endif
#if JUCE_USE_OGGVORBIS
    formatManager.registerFormat (new juce::OggVorbisAudioFormat(), true);
#endif
#if JUCE_USE_MP3AUDIOFORMAT
    formatManager.registerFormat (new juce::MP3AudioFormat(), true);
#endif

    pMasterGain = apvts.getRawParameterValue ("masterGain");
    pKeyLock    = apvts.getRawParameterValue ("keyLock");
    pSync       = apvts.getRawParameterValue ("bpmSync");

    for (int i = 0; i < shabani::kTotalPads; ++i)
    {
        auto& p = pads[(size_t) i];
        p.name = ("PAD " + juce::String (i + 1).paddedLeft ('0', 2)).toStdString();
        p.colorIdx = i % 8;
        if (i < 16)
        {
            // banco A: 16 trozos iguales por defecto (el análisis los reajusta)
            p.cueStart = (double) i / 16.0;
            p.cueEnd   = (double) (i + 1) / 16.0;
        }
        else
        {
            // banco B (slots de stems): el sample propio completo
            p.cueStart = 0.0;
            p.cueEnd   = 1.0;
        }
        padAudible[(size_t) i].store (false);
    }
    const char* stemNames[4] = { "VOX", "DRUMS", "BASS", "MEL" };
    for (int i = 0; i < 4; ++i)
        pads[(size_t) (16 + i)].name = stemNames[i];

    copyParams();
}

ShabaniAudioProcessor::~ShabaniAudioProcessor()
{
    if (analyzer != nullptr)
    {
        analyzer->stopThread (8000);
        analyzer.reset();
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout ShabaniAudioProcessor::makeParams()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "masterGain", 1 }, "Master Gain",
        juce::NormalisableRange<float> (0.0f, 2.0f, 0.001f), 1.0f));

    // Key Lock por defecto ON (como Serato Sample): el tono no cambia la velocidad
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "keyLock", 1 }, "Key Lock", true));

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "bpmSync", 1 }, "BPM Sync", true));

    return layout;
}

void ShabaniAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSr = sampleRate;
    voiceTmp.setSize (2, juce::jmax (256, samplesPerBlock) + 16);
    for (auto& v : voices) v.active = false;
    for (auto& a : padAudible) a.store (false);
    pending.clear();
    copyParams();
}

void ShabaniAudioProcessor::releaseResources() {}

bool ShabaniAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (! layouts.getMainInputChannelSet().isDisabled())
        return false;
    const int n = layouts.outputBuses.size();
    if (n == 1)
        return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    if (n == shabani::kNumOutPairs)
    {
        for (auto& b : layouts.outputBuses)
            if (b != juce::AudioChannelSet::stereo()) return false;
        return true;
    }
    return false;
}

void ShabaniAudioProcessor::copyParams()
{
    const std::lock_guard<std::mutex> lk (paramMutex);
    for (size_t i = 0; i < (size_t) shabani::kTotalPads; ++i)
        rtPads[i] = pads[i];    // copia solo la parte POD (PadRT)
}

// ============================================================================
//  Procesamiento de audio
// ============================================================================
void ShabaniAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = buffer.getNumChannels();
    const int n = buffer.getNumSamples();
    for (int c = 0; c < numCh; ++c)
        buffer.clear (c, 0, n);

    copyParams();

    const float masterGain = (pMasterGain != nullptr) ? pMasterGain->load() : 1.0f;
    const bool  keyLock    = (pKeyLock   != nullptr) && pKeyLock->load() > 0.5f;
    const bool  bpmSync    = (pSync      != nullptr) && pSync->load() > 0.5f;

    // tempo y posición del host
    hostPlaying = false;
    if (auto* ph = getPlayHead())
    {
        juce::AudioPlayHead::CurrentPositionInfo info;
        if (ph->getCurrentPosition (info))
        {
            if (info.bpm > 0.0 && info.bpm < 400.0) hostBpm.store (info.bpm);
            hostPlaying = info.isPlaying;
            hostPpq = info.ppqPosition;
            hostTimeSamples = info.timeInSamples;
        }
    }

    // punteros de samples (bajo spinlock)
    SampleData::Ptr main;
    SampleData::Ptr padPtrs[shabani::kTotalPads];
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        main = mainSample;
        for (int i = 0; i < shabani::kTotalPads; ++i)
            padPtrs[i] = padSamples[i];
    }

    // peticiones de la UI (trigger / release / stop)
    if (uiStopReq.exchange (0) != 0)
        for (auto& v : voices)
            if (v.active) v.killFast();

    const int relPad = uiRelPad.exchange (-1);
    if (relPad >= 0)
        for (auto& v : voices)
            if (v.active && v.padIdx == relPad && rtPads[(size_t) relPad].hold)
                v.noteOff();   // soltar solo corta los pads en modo HOLD

    const int trigPad = uiTrigPad.exchange (-1);
    if (trigPad >= 0 && trigPad < shabani::kTotalPads)
    {
        SampleData::Ptr s = (padPtrs[trigPad] != nullptr ? padPtrs[trigPad] : main);
        if (s != nullptr && s->length >= 64)
            startVoice (trigPad, uiTrigVel.load(), 0.0, s);
    }

    // notas pendientes de cuantización
    if (! pending.empty())
    {
        const int64_t horizon = hostTimeSamples + (int64_t) n;
        for (auto& p : pending)
            if (p.when <= horizon)
                noteOn (p.note, p.vel);
        pending.erase (std::remove_if (pending.begin(), pending.end(),
            [horizon] (const PendingNote& p) { return p.when <= horizon; }),
            pending.end());
    }

    // MIDI
    for (const auto metadata : midi)
    {
        const auto m = metadata.getMessage();

        if (m.isNoteOn() && m.getVelocity() > 0)
        {
            if (quantizeOn.load() && hostPlaying && hostBpm.load() > 1.0)
            {
                const double ppq = hostPpq
                    + (double) metadata.samplePosition / currentSr * hostBpm.load() / 60.0;
                const double nextBeat = std::floor (ppq + 1e-9) + 1.0;
                const double dPpq = nextBeat - ppq;
                const int64_t when = hostTimeSamples + (int64_t) metadata.samplePosition
                    + (int64_t) (dPpq * 60.0 / hostBpm.load() * currentSr);
                pending.push_back ({ when, m.getNoteNumber(), m.getVelocity() / 127.0f });
            }
            else
            {
                noteOn (m.getNoteNumber(), m.getVelocity() / 127.0f);
            }
        }
        else if (m.isNoteOff() || (m.isNoteOn() && m.getVelocity() == 0))
        {
            noteOffNote (m.getNoteNumber());
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            for (auto& v : voices)
                if (v.active) v.killFast();
        }
    }

    // ---- render de las voces ----
    const int rn = juce::jmin (n, voiceTmp.getNumSamples());
    float* tL = voiceTmp.getWritePointer (0);
    float* tR = voiceTmp.getWritePointer (1);
    if (rn > 0)
    {
        voiceTmp.clear (0, rn);
        voiceTmp.clear (1, rn);

        int newestVoice = -1, newestAge = -1;

        for (size_t vi = 0; vi < (size_t) shabani::kMaxVoices; ++vi)
        {
            auto& vc = voices[vi];
            if (! vc.active || vc.padIdx < 0 || vc.padIdx >= shabani::kTotalPads)
                continue;

            SampleData::Ptr s = (padPtrs[vc.padIdx] != nullptr ? padPtrs[vc.padIdx] : main);
            if (s == nullptr || s->length < 64) { vc.active = false; continue; }

            const shabani::PadRT& pad = rtPads[(size_t) vc.padIdx];

            vc.render (s->audio.getReadPointer (0),
                       s->audio.getNumChannels() > 1 ? s->audio.getReadPointer (1) : nullptr,
                       s->length, currentSr, pad, tL, tR, rn);

            // ganancia, pan y filtro lowpass por pad
            const float g  = pad.gain * masterGain;
            const float pl = std::cos ((pad.pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi);
            const float pr = std::sin ((pad.pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi);
            const float fc = juce::jlimit (40.0f, 20000.0f, pad.filterHz);
            const bool  doFilter = fc < 19500.0f;
            const float a = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * fc
                                             / (float) currentSr);

            int dstL = 0, dstR = 1;
            if (numCh >= 2 * shabani::kNumOutPairs && pad.routing > 0)
            {
                dstL = pad.routing * 2;
                dstR = dstL + 1;
            }
            if (dstL >= numCh) dstL = 0;
            if (dstR >= numCh) dstR = (numCh > 1 ? 1 : 0);

            float* chL = buffer.getWritePointer (dstL);
            float* chR = buffer.getWritePointer (dstR);
            const bool stereoPair = (dstR != dstL);

            for (int i = 0; i < rn; ++i)
            {
                float xl = tL[i] * pl * g;
                float xr = tR[i] * pr * g;
                if (doFilter)
                {
                    vc.lpL += a * (xl - vc.lpL); xl = vc.lpL;
                    vc.lpR += a * (xr - vc.lpR); xr = vc.lpR;
                }
                chL[i] += xl;
                if (stereoPair) chR[i] += xr;
            }

            if (voiceAge[vi] > newestAge) { newestAge = voiceAge[vi]; newestVoice = (int) vi; }
        }

        // posición de reproducción (para la pantalla) y actividad por pad
        for (int i = 0; i < shabani::kTotalPads; ++i)
        {
            bool any = false;
            for (auto& v : voices)
                if (v.active && v.padIdx == i) { any = true; break; }
            padAudible[(size_t) i].store (any);
        }

        if (newestVoice >= 0)
        {
            auto& vc = voices[(size_t) newestVoice];
            SampleData::Ptr s = (padPtrs[vc.padIdx] != nullptr ? padPtrs[vc.padIdx] : main);
            if (s != nullptr && s->length > 0)
                uiPlayNorm.store ((float) (vc.pos / (double) s->length));
        }
        else
        {
            uiPlayNorm.store (-1.0f);
        }
    }
    else
    {
        uiPlayNorm.store (-1.0f);
    }
}

void ShabaniAudioProcessor::noteOn (int note, float vel)
{
    const int sel = juce::jlimit (0, shabani::kTotalPads - 1, uiSelectedPad.load());
    int pad = -1;
    double kbSemi = 0.0;

    if (keyboardModeOn.load())
    {
        // Keyboard Mode: todas las notas tocan el pad seleccionado (cromático)
        pad = sel;
        kbSemi = (double) note - (double) (shabani::kBaseNote + sel % 16);
    }
    else if (note >= shabani::kBaseNote && note < shabani::kBaseNote + shabani::kTotalPads)
    {
        pad = note - shabani::kBaseNote;      // 36..51 banco A, 52..67 banco B
    }
    else
    {
        return;
    }

    SampleData::Ptr s;
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        s = (padSamples[pad] != nullptr ? padSamples[pad] : mainSample);
    }
    if (s == nullptr || s->length < 64) return;

    if (monoOn.load())
        for (auto& v : voices)
            if (v.active) v.killFast();

    startVoice (pad, vel, kbSemi, s);
}

void ShabaniAudioProcessor::noteOffNote (int note)
{
    for (auto& v : voices)
        if (v.active && v.note == note
            && v.padIdx >= 0 && v.padIdx < shabani::kTotalPads
            && rtPads[(size_t) v.padIdx].hold)   // solo los pads HOLD responden al note-off
            v.noteOff();
}

void ShabaniAudioProcessor::startVoice (int pad, float vel, double kbSemi, SampleData::Ptr s)
{
    if (pad < 0 || pad >= shabani::kTotalPads || s == nullptr) return;

    const shabani::PadRT& padRT = rtPads[(size_t) pad];

    double pitchTotal = shabani::pitchRatio (padRT.pitchSemi, padRT.detune);
    if (kbSemi != 0.0)
        pitchTotal *= std::pow (2.0, kbSemi / 12.0);

    const bool keyLock = (pKeyLock != nullptr) && pKeyLock->load() > 0.5f;
    const bool bpmSync = (pSync != nullptr) && pSync->load() > 0.5f;

    double speedMul = (double) padRT.speed;
    if (bpmSync && s->analysis.analyzed && s->analysis.bpm > 1.0f)
    {
        const double tb = (hostPlaying && hostBpm.load() > 1.0)
                            ? hostBpm.load() : manualBpm.load();
        speedMul *= tb / (double) s->analysis.bpm;
    }

    // retrigger: un nuevo disparo del mismo pad corta la voz anterior
    for (auto& v : voices)
        if (v.active && v.padIdx == pad)
            v.killFast();

    // voz libre, o robar la más antigua
    int idx = -1, oldest = -1, oldestAge = 1 << 30;
    for (int v = 0; v < shabani::kMaxVoices; ++v)
    {
        if (! voices[(size_t) v].active) { idx = v; break; }
        if (voiceAge[(size_t) v] < oldestAge)
        {
            oldestAge = voiceAge[(size_t) v];
            oldest = v;
        }
    }
    if (idx < 0) idx = oldest;
    if (idx < 0) return;

    auto& vc = voices[(size_t) idx];
    vc.padIdx = pad;
    vc.note = -1;
    vc.trigger (padRT, s->length, currentSr, vel, speedMul, pitchTotal, keyLock);
    voiceAge[(size_t) idx] = ++voiceCounter;
    padAudible[(size_t) pad].store (true);
}

// ============================================================================
//  Carga y análisis de samples
// ============================================================================
SampleData::Ptr ShabaniAudioProcessor::readSampleFile (const juce::File& f)
{
    std::unique_ptr<juce::AudioFormatReader> r (formatManager.createReaderFor (f));
    if (r == nullptr) return {};

    auto s = SampleData::create();
    const juce::int64 len64 = juce::jlimit<juce::int64> (64,
        (juce::int64) 44100 * 60 * 5,   // máx. 5 minutos
        (juce::int64) r->lengthInSamples);
    const int len = (int) len64;

    s->audio.setSize (2, len, false, false, false);
    s->audio.clear();
    r->read (&s->audio, 0, len, 0, true, true);

    s->sampleRate = r->sampleRate;
    s->length = len;
    s->name = f.getFileNameWithoutExtension();
    s->path = f.getFullPathName();
    return s;
}

void ShabaniAudioProcessor::loadMainSample (const juce::File& f)
{
    auto s = readSampleFile (f);
    if (s == nullptr) return;
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        mainSample = s;
    }
    sampleVersion.fetch_add (1);
    startAnalysis (s);
}

void ShabaniAudioProcessor::loadPadSample (int pad, const juce::File& f)
{
    if (pad < 0 || pad >= shabani::kTotalPads) return;
    auto s = readSampleFile (f);
    if (s == nullptr) return;
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        padSamples[pad] = s;
    }
    const juce::String shortName = f.getFileNameWithoutExtension().toUpperCase()
                                     .substring (0, 10);
    {
        const std::lock_guard<std::mutex> lk (paramMutex);
        auto& p = pads[(size_t) pad];
        p.hasOwnSample = true;
        if (! shortName.isEmpty())
            p.name = shortName.toStdString();
        p.cueStart = 0.0;
        p.cueEnd = 1.0;
    }
    sampleVersion.fetch_add (1);
}

void ShabaniAudioProcessor::startAnalysis (SampleData::Ptr s)
{
    if (analyzer != nullptr)
    {
        analyzer->stopThread (8000);
        analyzer.reset();
    }
    analyzer = std::make_unique<AnalyzerThread> (*this, s);
    analyzer->startThread();
}
AnalyzerThread::AnalyzerThread (ShabaniAudioProcessor& p, SampleData::Ptr s)
    : juce::Thread ("SHABANI Analyzer"),
      owner (p),
      sample (std::move (s))
{
}
void AnalyzerThread::run()
{
    if (sample == nullptr || sample->length < 64) return;

    const int len = sample->length;
    auto mono = shabani::toMono (sample->audio.getReadPointer (0),
        sample->audio.getNumChannels() > 1 ? sample->audio.getReadPointer (1) : nullptr,
        len);

    shabani::WaveformPeaks peaks;
    peaks.compute (mono.data(), len, sample->sampleRate);

    auto onsets = shabani::detectOnsets (peaks.peak, peaks.blockSize, len);
    auto bpm = shabani::detectBpm (peaks.peak, peaks.blockSize, sample->sampleRate);
    auto key = shabani::detectKey (mono.data(), len, sample->sampleRate);

    shabani::AnalysisResult ar;
    ar.analyzed = true;
    ar.bpm = bpm.bpm;
    ar.bpmConfidence = bpm.confidence;
    if (key.valid)
    {
        ar.keyRoot = key.root;
        ar.keyMinor = key.minor;
        ar.keyConfidence = key.confidence;
    }
    else
    {
        ar.keyConfidence = 0.0f;
    }

    {
        const juce::SpinLock::ScopedLockType sl (owner.sampleLock);
        sample->peaks = std::move (peaks);
        sample->onsets = std::move (onsets);
        sample->analysis = ar;
    }
    owner.analysisFinished (sample);
}

void ShabaniAudioProcessor::analysisFinished (SampleData::Ptr s)
{
    bool isMain = false;
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        isMain = (mainSample == s);
    }
    if (isMain)
        applyChopInternal (shabani::ChopMode::Analyze, 16, s);  // chop inicial

    sampleVersion.fetch_add (1);
    // Regla del proyecto: preguntar la escala al subir audio (deja marcada la detectada)
    keyAskPending.store (true);
}

// ============================================================================
//  API para el editor
// ============================================================================
SampleData::Ptr ShabaniAudioProcessor::getMainSample()
{
    const juce::SpinLock::ScopedLockType sl (sampleLock);
    return mainSample;
}

shabani::PadUI ShabaniAudioProcessor::getPadUI (int i) const
{
    const std::lock_guard<std::mutex> lk (paramMutex);
    if (i < 0 || i >= shabani::kTotalPads) return shabani::PadUI();
    return pads[(size_t) i];
}

void ShabaniAudioProcessor::editPad (int i, const std::function<void (shabani::PadUI&)>& fn)
{
    if (i < 0 || i >= shabani::kTotalPads) return;
    {
        const std::lock_guard<std::mutex> lk (paramMutex);
        fn (pads[(size_t) i]);
    }
    sampleVersion.fetch_add (1);
}

void ShabaniAudioProcessor::triggerPad (int pad, float velocity)
{
    uiTrigVel.store (juce::jlimit (0.05f, 1.0f, velocity));
    uiTrigPad.store (pad);
}

void ShabaniAudioProcessor::releasePad (int pad) { uiRelPad.store (pad); }
void ShabaniAudioProcessor::stopAll()            { uiStopReq.store (1); }

void ShabaniAudioProcessor::applyChop (shabani::ChopMode mode, int divisions)
{
    SampleData::Ptr s;
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        s = mainSample;
    }
    applyChopInternal (mode, divisions, s);
    sampleVersion.fetch_add (1);
}

void ShabaniAudioProcessor::applyChopInternal (shabani::ChopMode mode, int divisions,
                                               SampleData::Ptr s)
{
    if (s == nullptr) return;
    auto plan = shabani::makeChop (mode, s->onsets, divisions);
    const std::lock_guard<std::mutex> lk (paramMutex);
    const int numMarks = (int) plan.marks.size();
    for (int i = 0; i < 16; ++i)     // el chop solo afecta al banco A
    {
        if (i + 1 < numMarks)
        {
            pads[(size_t) i].cueStart = plan.marks[(size_t) i];
            pads[(size_t) i].cueEnd   = plan.marks[(size_t) i + 1];
        }
        else
        {
            pads[(size_t) i].cueStart = 1.0;
            pads[(size_t) i].cueEnd   = 0.0;
        }
    }
}

void ShabaniAudioProcessor::setKeyManual (int root, bool minor)
{
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        if (mainSample != nullptr)
        {
            mainSample->analysis.keyRoot = juce::jlimit (0, 11, root);
            mainSample->analysis.keyMinor = minor;
            mainSample->analysis.keyConfidence = 1.0f;
        }
    }
    keyAskPending.store (false);
    sampleVersion.fetch_add (1);
}

void ShabaniAudioProcessor::requestKeyAsk() { keyAskPending.store (true); }

std::pair<int, bool> ShabaniAudioProcessor::getKeyInfo()
{
    const juce::SpinLock::ScopedLockType sl (sampleLock);
    if (mainSample == nullptr || mainSample->analysis.keyRoot < 0)
        return { -1, false };
    return { mainSample->analysis.keyRoot, mainSample->analysis.keyMinor };
}

float ShabaniAudioProcessor::getBpmInfo()
{
    const juce::SpinLock::ScopedLockType sl (sampleLock);
    if (mainSample == nullptr) return 0.0f;
    return mainSample->analysis.bpm;
}

void ShabaniAudioProcessor::fillMiniWave (int padIdx, float* dst, int count)
{
    if (dst == nullptr || count <= 0) return;
    for (int i = 0; i < count; ++i) dst[i] = 0.0f;

    const juce::SpinLock::ScopedLockType sl (sampleLock);
    SampleData::Ptr s = (padIdx >= 0 && padIdx < shabani::kTotalPads
                            && padSamples[padIdx] != nullptr)
                            ? padSamples[padIdx] : mainSample;
    if (s == nullptr || s->peaks.peak.empty()) return;

    const int nb = (int) s->peaks.peak.size();
    float mx = 1e-6f;
    for (float v : s->peaks.peak) mx = std::max (mx, v);

    for (int i = 0; i < count; ++i)
    {
        const int b0 = (int) ((int64_t) i * nb / count);
        const int b1 = std::max (b0 + 1, (int) ((int64_t) (i + 1) * nb / count));
        float m = 0.0f;
        for (int b = b0; b < b1 && b < nb; ++b)
            m = std::max (m, s->peaks.peak[(size_t) b]);
        dst[i] = m / mx;
    }
}

// ============================================================================
//  Estado (guardar / cargar proyecto de FL Studio)
// ============================================================================
void ShabaniAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::XmlElement root ("SHABANI_MPC_ONE");
    root.setAttribute ("version", 1);
    root.setAttribute ("selectedPad", uiSelectedPad.load());
    root.setAttribute ("bank", uiBank.load());
    root.setAttribute ("quantize", quantizeOn.load() ? 1 : 0);
    root.setAttribute ("mono", monoOn.load() ? 1 : 0);
    root.setAttribute ("keyboard", keyboardModeOn.load() ? 1 : 0);
    root.setAttribute ("manualBpm", manualBpm.load());

    auto paramsXml = apvts.copyState().createXml();
    if (paramsXml != nullptr)
        root.addChildElement (paramsXml.release());

    auto* padsEl = new juce::XmlElement ("PADS");
    {
        const std::lock_guard<std::mutex> lk (paramMutex);
        for (int i = 0; i < shabani::kTotalPads; ++i)
        {
            auto* e = new juce::XmlElement ("PAD");
            const auto& p = pads[(size_t) i];
            e->setAttribute ("i", i);
            e->setAttribute ("name", juce::String (p.name));
            e->setAttribute ("gain", (double) p.gain);
            e->setAttribute ("pan", (double) p.pan);
            e->setAttribute ("pitch", (double) p.pitchSemi);
            e->setAttribute ("detune", (double) p.detune);
            e->setAttribute ("attack", (double) p.attack);
            e->setAttribute ("release", (double) p.release);
            e->setAttribute ("filter", (double) p.filterHz);
            e->setAttribute ("speed", (double) p.speed);
            e->setAttribute ("cs", p.cueStart);
            e->setAttribute ("ce", p.cueEnd);
            e->setAttribute ("rev", p.reverse ? 1 : 0);
            e->setAttribute ("hold", p.hold ? 1 : 0);
            e->setAttribute ("loop", p.loop ? 1 : 0);
            e->setAttribute ("routing", p.routing);
            e->setAttribute ("color", p.colorIdx);
            padsEl->addChildElement (e);
        }
    }
    root.addChildElement (padsEl);

    juce::String mainPath;
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        if (mainSample != nullptr) mainPath = mainSample->path;

        auto* se = new juce::XmlElement ("PAD_SAMPLES");
        for (int i = 0; i < shabani::kTotalPads; ++i)
            if (padSamples[i] != nullptr)
            {
                auto* e = new juce::XmlElement ("S");
                e->setAttribute ("i", i);
                e->setAttribute ("path", padSamples[i]->path);
                se->addChildElement (e);
            }
        root.addChildElement (se);
    }
    root.setAttribute ("mainPath", mainPath);

    copyXmlToBinary (root, dest);
}

void ShabaniAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName ("SHABANI_MPC_ONE")) return;

    uiSelectedPad.store (xml->getIntAttribute ("selectedPad", 0));
    uiBank.store (xml->getIntAttribute ("bank", 0));
    quantizeOn.store (xml->getBoolAttribute ("quantize", false));
    monoOn.store (xml->getBoolAttribute ("mono", false));
    keyboardModeOn.store (xml->getBoolAttribute ("keyboard", false));
    manualBpm.store (xml->getDoubleAttribute ("manualBpm", 120.0));

    if (auto* px = xml->getChildByName ("PARAMS"))
        apvts.replaceState (juce::ValueTree::fromXml (*px));

    if (auto* pe = xml->getChildByName ("PADS"))
    {
        const std::lock_guard<std::mutex> lk (paramMutex);
        for (int child = 0; child < pe->getNumChildElements(); ++child)
        {
            auto* e = pe->getChildElement (child);
            const int i = e->getIntAttribute ("i", -1);
            if (i < 0 || i >= shabani::kTotalPads) continue;
            auto& p = pads[(size_t) i];
            p.name = e->getStringAttribute ("name").toStdString();
            p.gain     = (float) e->getDoubleAttribute ("gain", 1.0);
            p.pan      = (float) e->getDoubleAttribute ("pan", 0.0);
            p.pitchSemi = (float) e->getDoubleAttribute ("pitch", 0.0);
            p.detune   = (float) e->getDoubleAttribute ("detune", 0.0);
            p.attack   = (float) e->getDoubleAttribute ("attack", 0.005);
            p.release  = (float) e->getDoubleAttribute ("release", 0.25);
            p.filterHz = (float) e->getDoubleAttribute ("filter", 18000.0);
            p.speed    = (float) e->getDoubleAttribute ("speed", 1.0);
            p.cueStart = e->getDoubleAttribute ("cs", p.cueStart);
            p.cueEnd   = e->getDoubleAttribute ("ce", p.cueEnd);
            p.reverse  = e->getIntAttribute ("rev", 0) != 0;
            p.hold     = e->getIntAttribute ("hold", 0) != 0;
            p.loop     = e->getIntAttribute ("loop", 0) != 0;
            p.routing  = juce::jlimit (0, 4, e->getIntAttribute ("routing", 0));
            p.colorIdx = e->getIntAttribute ("color", i % 8);
        }
    }

    const juce::String mp = xml->getStringAttribute ("mainPath");
    if (mp.isNotEmpty())
    {
        const juce::File f (mp);
        if (f.existsAsFile()) loadMainSample (f);
    }
    if (auto* se = xml->getChildByName ("PAD_SAMPLES"))
    {
        for (int child = 0; child < se->getNumChildElements(); ++child)
        {
            auto* e = se->getChildElement (child);
            const int i = e->getIntAttribute ("i", -1);
            const juce::String p = e->getStringAttribute ("path");
            if (i >= 0 && i < shabani::kTotalPads && p.isNotEmpty()
                && juce::File (p).existsAsFile())
                loadPadSample (i, juce::File (p));
        }
    }
}

juce::AudioProcessorEditor* ShabaniAudioProcessor::createEditor()
{
    return new ShabaniEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ShabaniAudioProcessor();
}
