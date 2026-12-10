#include "PluginEditor.h"

#include <cmath>

// ============================================================================
//  LookAndFeel
// ============================================================================
void MpcLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                       float sliderPos, float, float, juce::Slider&)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float d = std::min (bounds.getWidth(), bounds.getHeight());
    const auto centre = bounds.getCentre();

    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (centre.x - d * 0.5f, centre.y - d * 0.5f + 1.5f, d, d);
    g.setColour (mpcui::c (mpcui::padDark));
    g.fillEllipse (centre.x - d * 0.5f, centre.y - d * 0.5f, d, d);
    g.setColour (mpcui::c (mpcui::padGrey));
    g.fillEllipse (centre.x - d * 0.5f + 2.0f, centre.y - d * 0.5f + 2.0f, d - 4.0f, d - 4.0f);

    const float ang = -juce::MathConstants<float>::pi * 1.25f
        + juce::jlimit (0.0f, 1.0f, sliderPos) * juce::MathConstants<float>::pi * 2.5f;
    juce::Path p;
    p.startNewSubPath (centre.getPointOnCircumference (d * 0.14f, ang));
    p.lineTo (centre.getPointOnCircumference (d * 0.44f, ang));
    g.setColour (mpcui::c (mpcui::dark));
    juce::PathStrokeType st (std::max (2.0f, d * 0.07f));
    g.strokePath (p, st);
}

void MpcLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b,
                                       bool /*highlighted*/, bool /*down*/)
{
    auto bounds = b.getLocalBounds().toFloat().reduced (1.5f);
    const bool on = b.getToggleState();

    g.setColour (juce::Colours::black.withAlpha (0.30f));
    g.fillRoundedRectangle (bounds.translated (0.0f, 1.5f), 3.0f);
    g.setColour (on ? mpcui::c (mpcui::blue).brighter (0.18f)
                    : mpcui::c (mpcui::blue).darker (0.35f));
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);
    g.setColour (on ? mpcui::c (mpcui::ledGreen) : juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (bounds.getRight() - 12.0f, bounds.getCentreY() - 3.0f, 6.0f, 6.0f);

    g.setColour (juce::Colours::white.withAlpha (0.92f));
    g.setFont (mpcui::mono (12.0f, true));
    g.drawText (b.getButtonText(),
                bounds.reduced (6.0f, 0.0f).removeFromRight (bounds.getWidth() - 18.0f),
                juce::Justification::centred);
}

void MpcLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool isButtonDown,
                                   int, int, int, int, juce::ComboBox& box)
{
    auto bounds = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (1.5f);
    g.setColour (isButtonDown ? mpcui::c (mpcui::beige).darker (0.20f)
                              : mpcui::c (mpcui::beige));
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    juce::Path arrow;
    arrow.addTriangle (bounds.getRight() - 16.0f, bounds.getCentreY() - 3.0f,
                       bounds.getRight() - 8.0f, bounds.getCentreY() - 3.0f,
                       bounds.getRight() - 12.0f, bounds.getCentreY() + 4.0f);
    g.setColour (juce::Colours::black.withAlpha (0.70f));
    g.fillPath (arrow);

    g.setColour (juce::Colours::black.withAlpha (0.85f));
    g.setFont (mpcui::mono (12.0f, true));
    g.drawText (box.getText(), bounds.reduced (6.0f, 0.0f), juce::Justification::centredLeft);
}

void MpcLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h,
                                       float sliderPos, float minSliderPos, float maxSliderPos,
                                       juce::Slider::SliderStyle style, juce::Slider&)
{
    if (style != juce::Slider::LinearVertical && style != juce::Slider::LinearBarVertical)
        return;

    juce::ignoreUnused (minSliderPos, maxSliderPos);
    auto track = juce::Rectangle<float> ((float) x + w * 0.5f - 3.0f, (float) y, 6.0f, (float) h);
    g.setColour (mpcui::c (mpcui::dark));
    g.fillRoundedRectangle (track, 2.0f);

    const float cy = juce::jlimit ((float) y + 14.0f, (float) y + h - 14.0f, sliderPos);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle ((float) x + w * 0.5f - 16.0f, cy - 9.0f + 1.5f, 32.0f, 18.0f, 3.0f);
    g.setColour (mpcui::c (mpcui::beige));
    g.fillRoundedRectangle ((float) x + w * 0.5f - 16.0f, cy - 9.0f, 32.0f, 18.0f, 3.0f);
    g.setColour (juce::Colours::black.withAlpha (0.50f));
    g.drawRoundedRectangle ((float) x + w * 0.5f - 16.0f, cy - 9.0f, 32.0f, 18.0f, 3.0f, 1.0f);
}

// ============================================================================
//  Pantalla (Serato-style)
// ============================================================================
void MpcScreen::paint (juce::Graphics& g)
{
    g.fillAll (mpcui::c (mpcui::screenBg));
    const auto area = getLocalBounds();

    // --- cabecera ---
    auto s = proc.getMainSample();
    auto h1 = headerRect.removeFromLeft ((int) (headerRect.getWidth() * 0.46f));
    auto h2 = headerRect.removeFromLeft ((int) (headerRect.getWidth() * 0.32f));
    auto h3 = headerRect;
    g.setFont (mpcui::mono (13, true));
    g.setColour (juce::Colours::white.withAlpha (0.92f));
    g.drawText (s != nullptr ? s->name : "NO HAY SAMPLE — ARRASTRA UN AUDIO O PULSA LOAD",
                h1, juce::Justification::centredLeft, true);

    const auto k = proc.getKeyInfo();
    const juce::String keyStr = k.first >= 0
        ? juce::String (shabani::pitchClassName (k.first)) + (k.second ? "m" : "")
        : "--";
    g.setColour (mpcui::c (mpcui::lcdTeal));
    g.drawText ("KEY " + keyStr, h2, juce::Justification::centredLeft, true);

    const float bpm = proc.getBpmInfo();
    g.drawText (bpm > 0.0f ? juce::String::formatted ("BPM %.1f", bpm) : "BPM --",
                h3, juce::Justification::centredRight, true);

    // --- waveform coloreado (rojo=graves, verde=medios, azul=agudos) ---
    bool drewWave = false;
    if (s != nullptr && ! s->peaks.peak.empty())
    {
        const juce::SpinLock::ScopedLockType sl (proc.getSampleLock());
        const auto& low  = s->peaks.low;
        const auto& mid  = s->peaks.mid;
        const auto& high = s->peaks.high;
        const auto& peak = s->peaks.peak;
        const int nb = (int) peak.size();
        if (nb > 0)
        {
            drewWave = true;
            float mx = 1e-6f;
            for (float v : peak) mx = std::max (mx, v);

            const float cy = (float) waveRect.getCentreY();
            const float half = waveRect.getHeight() * 0.5f * 0.92f;

            g.saveState();
            g.reduceClipRegion (waveRect);
            for (int x = 0; x < waveRect.getWidth(); ++x)
            {
                const int b0 = (int) ((int64_t) x * nb / waveRect.getWidth());
                const int b1 = std::max (b0 + 1,
                    (int) ((int64_t) (x + 1) * nb / waveRect.getWidth()));
                float sL = 0.0f, sM = 0.0f, sH = 0.0f;
                for (int b = b0; b < b1 && b < nb; ++b)
                {
                    sL = std::max (sL, low[(size_t) b]);
                    sM = std::max (sM, mid[(size_t) b]);
                    sH = std::max (sH, high[(size_t) b]);
                }
                const float fx = (float) waveRect.getX() + x;
                g.setColour (mpcui::c (mpcui::waveRed).withAlpha (0.85f));
                g.fillRect (fx, cy - std::sqrt (sL / mx) * half, 1.0f, std::sqrt (sL / mx) * half * 2.0f);
                g.setColour (mpcui::c (mpcui::waveGreen).withAlpha (0.85f));
                g.fillRect (fx, cy - std::sqrt (sM / mx) * half, 1.0f, std::sqrt (sM / mx) * half * 2.0f);
                g.setColour (mpcui::c (mpcui::waveBlue).withAlpha (0.85f));
                g.fillRect (fx, cy - std::sqrt (sH / mx) * half, 1.0f, std::sqrt (sH / mx) * half * 2.0f);
            }
            // playhead
            const float pn = proc.uiPlayNorm.load();
            if (pn >= 0.0f && pn <= 1.0f)
            {
                g.setColour (juce::Colours::white);
                g.fillRect (waveRect.getX() + (int) (pn * waveRect.getWidth()) - 1,
                            waveRect.getY(), 2, waveRect.getHeight());
            }
            g.restoreState();
        }
    }
    if (! drewWave)
    {
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.setFont (mpcui::mono (13));
        g.drawText ("Arrastra un audio aquí (o pulsa LOAD)", waveRect, juce::Justification::centred);
    }

    g.setColour (juce::Colours::black.withAlpha (0.60f));
    g.fillRect (area.getX(), headerRect.getBottom(), area.getWidth(), 1);

    // --- cue chips (pads 1..16 del banco A) ---
    const int sel = proc.uiSelectedPad.load();
    for (int i = 0; i < 16; ++i)
    {
        const auto p = proc.getPadUI (i);
        if (p.cueStart >= 0.999) continue;
        const int x = waveRect.getX()
            + (int) (juce::jlimit (0.0, 0.999, p.cueStart) * waveRect.getWidth());
        g.setColour ((i == sel) ? juce::Colours::white : mpcui::chipColour (i));
        g.fillRect (x - 1, waveRect.getY(), 2, waveRect.getHeight());
        auto chip = juce::Rectangle<int> (x + (i == 0 ? 0 : 1), waveRect.getY(), 17, 12);
        g.fillRect (chip);
        g.setColour (juce::Colours::black);
        g.setFont (mpcui::mono (9, true));
        g.drawText (juce::String (i + 1), chip, juce::Justification::centred);
    }

    // --- franja de parámetros ---
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRect (paramsRect);
    auto kb = knobs[focusParam].getBounds().expanded (3);
    g.setColour (mpcui::c (mpcui::orange));
    g.drawRoundedRectangle (kb.toFloat(), 4.0f, 1.5f);
}

void MpcScreen::resized()
{
    auto b = getLocalBounds();
    headerRect = b.removeFromTop (26);
    paramsRect = b.removeFromBottom (86);
    waveRect = b;

    keyAskPanel.setBounds (getLocalBounds().removeFromTop (headerRect.getHeight()
                                                           + waveRect.getHeight()));
    auto ka = keyAskPanel.getLocalBounds();
    keyAskTitle.setBounds (ka.removeFromTop (28).reduced (8, 2));
    keyAskInfo.setBounds (ka.removeFromTop (22).reduced (8, 1));
    auto row = ka.removeFromBottom (36).reduced (12, 6);
    keyOkBtn.setBounds (row.removeFromRight (110));
    keyScaleCombo.setBounds (row.removeFromRight (100));
    keyRootCombo.setBounds (row.removeFromRight (80));

    auto kl = paramsRect.removeFromTop (14);
    const int n = kNumParams;
    const int wcol = paramsRect.getWidth() / n;
    for (int i = 0; i < n; ++i)
    {
        knobLabels[i].setBounds (kl.removeFromLeft (wcol));
        knobs[i].setBounds (paramsRect.removeFromLeft (wcol).reduced (4, 4));
    }
}

void MpcScreen::mouseDown (const juce::MouseEvent& e)
{
    const auto pos = e.getPosition();
    if (! waveRect.contains (pos)) return;

    dragMarker = -1;
    for (int i = 1; i < 16; ++i)
    {
        const auto p = proc.getPadUI (i);
        if (p.cueStart >= 0.999) continue;
        const int x = waveRect.getX() + (int) (p.cueStart * waveRect.getWidth());
        if (std::abs (pos.x - x) <= 6) { dragMarker = i; break; }
    }
    if (dragMarker < 0)
        proc.triggerPad (proc.uiSelectedPad.load(), 1.0f);
}

void MpcScreen::mouseDrag (const juce::MouseEvent& e)
{
    if (dragMarker <= 0) return;
    const double norm = (e.getPosition().x - waveRect.getX()) / (double) waveRect.getWidth();
    const auto prev = proc.getPadUI (dragMarker - 1);
    const int nextIdx = (dragMarker + 1 < 16) ? dragMarker + 1 : 15;
    const auto next = proc.getPadUI (nextIdx);
    const double lo = std::max (prev.cueStart + 0.002, 0.001);
    const double hi = std::min (dragMarker + 1 < 16 ? next.cueStart - 0.002 : 0.998, 0.998);
    const double v = juce::jlimit (lo, hi, norm);
    proc.editPad (dragMarker - 1, [v] (shabani::PadUI& p) { p.cueEnd = v; });
    proc.editPad (dragMarker,     [v] (shabani::PadUI& p) { p.cueStart = v; });
    repaint();
}

// ============================================================================
//  Pad
// ============================================================================
void MpcPad::renamePad()
{
    juce::Component::SafePointer<MpcPad> safeThis (this);
    auto* aw = new juce::AlertWindow ("Renombrar pad",
                                      "Nombre del pad " + juce::String (padIndex + 1) + ":",
                                      juce::MessageBoxIconType::NoIcon);
    aw->addTextEditor ("name", padName);
    aw->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    aw->addButton ("Cancelar", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<juce::AlertWindow> safeAw (aw);
    aw->enterModalState (true, juce::ModalCallbackFunction::create (
        [safeThis, safeAw] (int r)
        {
            if (r == 1 && safeThis != nullptr && safeAw != nullptr)
            {
                const juce::String t = safeAw->getTextEditorContents ("name")
                                         .toUpperCase().substring (0, 12);
                if (t.isNotEmpty())
                    safeThis->proc.editPad (safeThis->padIndex,
                        [t] (shabani::PadUI& p) { p.name = t.toStdString(); });
            }
        }), true);
}

// ============================================================================
//  Editor principal
// ============================================================================
ShabaniEditor::ShabaniEditor (ShabaniAudioProcessor& p)
    : AudioProcessorEditor (p), proc (p), screen (p)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (screen);
    for (int i = 0; i < 16; ++i)
    {
        padGrid[(size_t) i] = std::make_unique<MpcPad> (proc, i);
        addAndMakeVisible (*padGrid[(size_t) i]);
    }

    auto mk = [this] (std::unique_ptr<MpcButton>& btn, const juce::String& txt, MpcButton::Style st)
    {
        btn = std::make_unique<MpcButton> (txt, st);
        addAndMakeVisible (*btn);
    };
    mk (loadBtn,    "LOAD",    MpcButton::Blue);
    mk (bankABtn,   "BANK A",  MpcButton::Beige);
    mk (bankBBtn,   "BANK B",  MpcButton::Beige);
    mk (analyzeBtn, "ANALYZE", MpcButton::Blue);
    mk (slicerBtn,  "SLICER",  MpcButton::Blue);
    mk (randomBtn,  "RANDOM",  MpcButton::Blue);
    mk (kbdBtn,     "KBD",     MpcButton::Blue);
    mk (quantBtn,   "QUANT",   MpcButton::Blue);
    mk (monoBtn,    "MONO",    MpcButton::Blue);
    mk (revBtn,     "REV",     MpcButton::Blue);
    mk (loopBtn,    "LOOP",    MpcButton::Blue);
    mk (holdBtn,    "HOLD",    MpcButton::Blue);
    mk (recBtn,     "REC",     MpcButton::Red);
    mk (stopBtn,    "STOP",    MpcButton::Red);
    mk (playBtn,    "PLAY",    MpcButton::Beige);
    mk (cursorDownBtn, "FOCUS <", MpcButton::Beige);
    mk (cursorUpBtn,   "FOCUS >", MpcButton::Beige);
    mk (shiftBtn,   "SHIFT",   MpcButton::Orange);

    divCombo.addItem ("DIV 4", 1);
    divCombo.addItem ("DIV 8", 2);
    divCombo.addItem ("DIV 16", 3);
    divCombo.setSelectedItemIndex (2, juce::dontSendNotification);
    addAndMakeVisible (divCombo);

    loadBtn->onClick    = [this] { openLoadDialog(); };
    bankABtn->onClick   = [this] { proc.uiBank.store (0); refreshPads(); };
    bankBBtn->onClick   = [this] { proc.uiBank.store (1); refreshPads(); };
    analyzeBtn->onClick = [this] { doChop (shabani::ChopMode::Analyze); };
    slicerBtn->onClick  = [this] { doChop (shabani::ChopMode::Slicer); };
    randomBtn->onClick  = [this] { doChop (shabani::ChopMode::Random); };
    kbdBtn->onClick     = [this] { proc.keyboardModeOn.store (! proc.keyboardModeOn.load()); };
    quantBtn->onClick   = [this] { proc.quantizeOn.store (! proc.quantizeOn.load()); };
    monoBtn->onClick    = [this] { proc.monoOn.store (! proc.monoOn.load()); };
    revBtn->onClick     = [this]
    {
        const int s = proc.uiSelectedPad.load();
        proc.editPad (s, [] (shabani::PadUI& q) { q.reverse = ! q.reverse; });
    };
    loopBtn->onClick    = [this]
    {
        const int s = proc.uiSelectedPad.load();
        proc.editPad (s, [] (shabani::PadUI& q) { q.loop = ! q.loop; });
    };
    holdBtn->onClick    = [this]
    {
        const int s = proc.uiSelectedPad.load();
        proc.editPad (s, [] (shabani::PadUI& q) { q.hold = ! q.hold; });
    };
    stopBtn->onClick    = [this] { proc.stopAll(); };
    playBtn->onClick    = [this] { proc.triggerPad (proc.uiSelectedPad.load(), 1.0f); };
    cursorUpBtn->onClick   = [this] { screen.setKnobFocus (screen.getKnobFocus() + 1); };
    cursorDownBtn->onClick = [this] { screen.setKnobFocus (screen.getKnobFocus() - 1); };
    shiftBtn->onClick      = [this] { shiftBtn->setToggled (! shiftBtn->isToggled()); };

    keyDisplay.setFontSize (11);
    bpmDisplay.setFontSize (11);
    keyDisplay.onClick = [this]
    {
        const auto k = proc.getKeyInfo();
        const int root = k.first >= 0 ? k.first : 0;
        proc.setKeyManual ((root + 1) % 12, k.second);
    };
    bpmDisplay.onClick = [this] { proc.requestKeyAsk(); };
    addAndMakeVisible (keyDisplay);
    addAndMakeVisible (bpmDisplay);

    masterVol.setSliderStyle (juce::Slider::LinearVertical);
    masterVol.setRange (0.0, 2.0, 0.001);
    masterVol.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    addAndMakeVisible (masterVol);
    masterAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        proc.apvts, "masterGain", masterVol);

    keyLockBtn.setButtonText ("KEY LOCK");
    syncBtn.setButtonText ("SYNC");
    addAndMakeVisible (keyLockBtn);
    addAndMakeVisible (syncBtn);
    keyLockAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        proc.apvts, "keyLock", keyLockBtn);
    syncAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        proc.apvts, "bpmSync", syncBtn);

    dataDial.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    dataDial.setRange (0.0, 1.0, 0.001);
    dataDial.setValue (0.5);
    dataDial.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    dataDial.onValueChange = [this]
    {
        const float v = (float) dataDial.getValue();
        const float delta = v - lastDataVal;
        lastDataVal = 0.5f;
        dataDial.setValue (0.5, juce::dontSendNotification);
        if (std::fabs (delta) > 0.0005f)
            applyDataDial (delta);
    };
    addAndMakeVisible (dataDial);
    dataLabel.setText ("DATA", juce::dontSendNotification);
    dataLabel.setFont (mpcui::mono (10, true));
    dataLabel.setColour (juce::Label::textColourId, juce::Colours::black.withAlpha (0.70f));
    dataLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (dataLabel);

    tempoDial.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    tempoDial.setRange (60.0, 190.0, 0.1);
    tempoDial.setValue (proc.manualBpm.load());
    tempoDial.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    tempoDial.onValueChange = [this] { proc.manualBpm.store (tempoDial.getValue()); };
    addAndMakeVisible (tempoDial);
    tempoLabel.setText ("TEMPO", juce::dontSendNotification);
    tempoLabel.setFont (mpcui::mono (10, true));
    tempoLabel.setColour (juce::Label::textColourId, juce::Colours::black.withAlpha (0.70f));
    tempoLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (tempoLabel);

    brandLabel.setText ("SHABANI", juce::dontSendNotification);
    brandLabel.setFont (juce::Font (juce::FontOptions (30.0f).withStyle ("Bold")));
    brandLabel.setColour (juce::Label::textColourId, mpcui::c (mpcui::red));
    brandLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (brandLabel);

    mpcLabel.setText ("MPC ONE", juce::dontSendNotification);
    mpcLabel.setFont (juce::Font (juce::FontOptions (18.0f).withStyle ("Bold")));
    mpcLabel.setColour (juce::Label::textColourId, juce::Colours::black.withAlpha (0.80f));
    mpcLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (mpcLabel);

    tagLabel.setText ("MIDI PRODUCTION CENTER · VST3", juce::dontSendNotification);
    tagLabel.setFont (juce::Font (juce::FontOptions (10.0f)));
    tagLabel.setColour (juce::Label::textColourId, juce::Colours::black.withAlpha (0.55f));
    tagLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (tagLabel);

    setSize (1280, 800);
    setResizable (true, false);
    setResizeLimits (1000, 640, 2560, 1600);

    lastVersion = proc.sampleVersion.load();
    refreshPads();
    screen.refreshFromPad();
    updateDisplays();
    startTimerHz (30);
}

ShabaniEditor::~ShabaniEditor()
{
    setLookAndFeel (nullptr);
}

void ShabaniEditor::paint (juce::Graphics& g)
{
    g.fillAll (mpcui::c (mpcui::body));

    // tornillos decorativos
    const auto b = getLocalBounds().toFloat();
    const juce::Point<float> pts[4] = {
        { b.getX() + 11.0f, b.getY() + 11.0f },
        { b.getRight() - 11.0f, b.getY() + 11.0f },
        { b.getX() + 11.0f, b.getBottom() - 11.0f },
        { b.getRight() - 11.0f, b.getBottom() - 11.0f }
    };
    for (const auto& pt : pts)
    {
        g.setColour (mpcui::c (mpcui::bodyShade));
        g.fillEllipse (pt.x - 5.0f, pt.y - 5.0f, 10.0f, 10.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawEllipse (pt.x - 5.0f, pt.y - 5.0f, 10.0f, 10.0f, 1.0f);
    }
}

void ShabaniEditor::resized()
{
    auto b = getLocalBounds().reduced (8);
    const int totalH = b.getHeight();

    masterVol.setBounds (b.removeFromLeft (40).reduced (2, 6));

    // zona derecha: marca + 16 pads
    auto right = b.removeFromRight ((int) (b.getWidth() * 0.36f));
    auto brandRow = right.removeFromTop (54);
    brandLabel.setBounds (brandRow.removeFromLeft ((int) (brandRow.getWidth() * 0.55f)));
    mpcLabel.setBounds (brandRow.removeFromTop (26));
    tagLabel.setBounds (brandRow);

    auto gridArea = right;
    const int gap = 6;
    const int pw = (gridArea.getWidth() - 3 * gap) / 4;
    const int ph = (gridArea.getHeight() - 3 * gap) / 4;
    gridArea = gridArea.withSizeKeepingCentre (pw * 4 + 3 * gap, ph * 4 + 3 * gap);
    for (int i = 0; i < 16; ++i)
    {
        const int col = i % 4, row = i / 4;
        padGrid[(size_t) i]->setBounds (gridArea.getX() + col * (pw + gap),
                                        gridArea.getY() + row * (ph + gap), pw, ph);
    }

    // zona izquierda: pantalla + filas de botones
    auto left = b;
    screen.setBounds (left.removeFromTop (juce::jlimit (220, 420, (int) (totalH * 0.46f))));

    auto row1 = left.removeFromTop (34).reduced (0, 3);
    {
        const int w = row1.getWidth() / 5;
        loadBtn->setBounds    (row1.removeFromLeft (w));
        analyzeBtn->setBounds (row1.removeFromLeft (w));
        slicerBtn->setBounds  (row1.removeFromLeft (w));
        randomBtn->setBounds  (row1.removeFromLeft (w));
        divCombo.setBounds    (row1.removeFromLeft (w).reduced (6, 2));
    }

    auto row2 = left.removeFromTop (34).reduced (0, 3);
    {
        const int w = row2.getWidth() / 8;
        keyLockBtn.setBounds (row2.removeFromLeft (w));
        syncBtn.setBounds    (row2.removeFromLeft (w));
        kbdBtn->setBounds    (row2.removeFromLeft (w));
        quantBtn->setBounds  (row2.removeFromLeft (w));
        monoBtn->setBounds   (row2.removeFromLeft (w));
        revBtn->setBounds    (row2.removeFromLeft (w));
        loopBtn->setBounds   (row2.removeFromLeft (w));
        holdBtn->setBounds   (row2.removeFromLeft (w));
    }

    auto row3 = left.removeFromTop (78).reduced (0, 3);
    {
        const int nw = row3.getWidth() / 6;
        bankABtn->setBounds (row3.removeFromLeft (nw).removeFromTop (30));
        bankBBtn->setBounds (row3.removeFromLeft (nw).removeFromTop (30));
        {
            auto cell = row3.removeFromLeft (nw);
            dataDial.setBounds (cell.removeFromTop (cell.getHeight() - 14).reduced (8, 0));
            dataLabel.setBounds (cell);
        }
        recBtn->setBounds  (row3.removeFromLeft (nw).removeFromTop (30));
        stopBtn->setBounds (row3.removeFromLeft (nw).removeFromTop (30));
        playBtn->setBounds (row3.removeFromLeft (nw).removeFromTop (30));
        {
            auto cell = row3.removeFromLeft (row3.getWidth());
            tempoDial.setBounds (cell.removeFromTop (cell.getHeight() - 14).reduced (8, 0));
            tempoLabel.setBounds (cell);
        }
    }

    auto row4 = left.removeFromTop (34).reduced (0, 3);
    {
        const int w = row4.getWidth() / 5;
        cursorDownBtn->setBounds (row4.removeFromLeft (w));
        cursorUpBtn->setBounds   (row4.removeFromLeft (w));
        shiftBtn->setBounds      (row4.removeFromLeft (w));
        keyDisplay.setBounds     (row4.removeFromLeft (w).reduced (4, 0));
        bpmDisplay.setBounds     (row4.removeFromLeft (row4.getWidth()).reduced (4, 0));
    }
}

void ShabaniEditor::timerCallback()
{
    const uint32_t v = proc.sampleVersion.load();
    if (v != lastVersion)
    {
        lastVersion = v;
        refreshPads();
        screen.refreshFromPad();
    }
    else
    {
        const int base = proc.uiBank.load() * 16;
        const int sel = proc.uiSelectedPad.load();
        for (int i = 0; i < 16; ++i)
            padGrid[(size_t) i]->setStates (proc.isPadAudible (base + i), (base + i) == sel);
    }
    syncModeButtons();
    updateDisplays();
    screen.setKeyAskVisible (proc.keyAskPending.load());
    screen.repaint();
}

void ShabaniEditor::refreshPads()
{
    const int base = proc.uiBank.load() * 16;
    const int sel = proc.uiSelectedPad.load();
    for (int i = 0; i < 16; ++i)
    {
        padGrid[(size_t) i]->setPadIndex (base + i);
        padGrid[(size_t) i]->refresh (proc.isPadAudible (base + i), (base + i) == sel);
    }
}

void ShabaniEditor::syncModeButtons()
{
    const auto p = proc.getPadUI (proc.uiSelectedPad.load());
    revBtn->setToggled   (p.reverse);
    loopBtn->setToggled  (p.loop);
    holdBtn->setToggled  (p.hold);
    kbdBtn->setToggled   (proc.keyboardModeOn.load());
    quantBtn->setToggled (proc.quantizeOn.load());
    monoBtn->setToggled  (proc.monoOn.load());
    bankABtn->setToggled (proc.uiBank.load() == 0);
    bankBBtn->setToggled (proc.uiBank.load() == 1);
}

void ShabaniEditor::updateDisplays()
{
    const auto k = proc.getKeyInfo();
    keyDisplay.setLabel (k.first >= 0
        ? juce::String ("KEY: ") + shabani::pitchClassName (k.first) + (k.second ? " min" : " maj")
        : "KEY: --");
    const float bpm = proc.getBpmInfo();
    bpmDisplay.setLabel (bpm > 0.0f ? juce::String::formatted ("BPM %.1f", bpm) : "BPM --");
}

void ShabaniEditor::openLoadDialog()
{
    juce::Component::SafePointer<ShabaniEditor> safeThis (this);
    if (chooser == nullptr)
        chooser = std::make_unique<juce::FileChooser> ("Elige un audio para el sampler",
            juce::File::getSpecialLocation (juce::File::userMusicDirectory),
            "*.wav;*.aif;*.aiff;*.mp3;*.flac;*.ogg");
    chooser->launchAsync (juce::FileBrowserComponent::openMode
        | juce::FileBrowserComponent::canSelectFiles,
        [safeThis] (const juce::FileChooser& fc)
        {
            if (safeThis == nullptr) return;
            const juce::File f = fc.getResult();
            if (f.existsAsFile())
            {
                safeThis->proc.uiSelectedPad.store (0);
                safeThis->proc.loadMainSample (f);
            }
        });
}

void ShabaniEditor::doChop (shabani::ChopMode mode)
{
    static const int divs[3] = { 4, 8, 16 };
    const int idx = juce::jlimit (0, 2, divCombo.getSelectedItemIndex());
    proc.applyChop (mode, divs[idx]);
    refreshPads();
}

void ShabaniEditor::applyDataDial (float delta)
{
    const int idx = screen.getKnobFocus();
    double mn = 0.0, mx = 1.0;
    screen.paramRange (idx, mn, mx);

    const auto p = proc.getPadUI (proc.uiSelectedPad.load());
    double current = 0.0;
    switch (idx)
    {
        case MpcScreen::kPitch: current = p.pitchSemi; break;
        case MpcScreen::kTune:  current = p.detune;    break;
        case MpcScreen::kLevel: current = p.gain;      break;
        case MpcScreen::kPan:   current = p.pan;       break;
        case MpcScreen::kAtk:   current = p.attack;    break;
        case MpcScreen::kRel:   current = p.release;   break;
        case MpcScreen::kFilt:  current = p.filterHz;  break;
        case MpcScreen::kSpeed: current = p.speed;     break;
        case MpcScreen::kOut:   current = p.routing;   break;
    }

    const double nv = juce::jlimit (mn, mx, current + (double) delta * (mx - mn));
    screen.applyParam (idx, nv);
    screen.refreshFromPad();
}
