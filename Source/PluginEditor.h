#pragma once
// ============================================================================
//  SHABANI MPC ONE — interfaz gráfica
//  Cuerpo estilo MPC 2000XL (gris, pads, botones azul/beige, DATA dial)
//  Pantalla estilo Serato (waveform coloreado por bandas, cue chips,
//  playhead, knobs por pad) + overlay de confirmación de tonalidad
// ============================================================================

#include "PluginProcessor.h"

// ============================================================================
//  Paleta y helpers
// ============================================================================
namespace mpcui
{
    constexpr uint32_t body      = 0xffd8d6cf;
    constexpr uint32_t bodyShade = 0xffc2c0b9;
    constexpr uint32_t dark      = 0xff1c1c1e;
    constexpr uint32_t beige     = 0xffe9e2cc;
    constexpr uint32_t blue      = 0xff2f5f9e;
    constexpr uint32_t red       = 0xffa32b25;
    constexpr uint32_t orange    = 0xffe07820;
    constexpr uint32_t padGrey   = 0xff8f8d88;
    constexpr uint32_t padDark   = 0xff5d5c58;
    constexpr uint32_t screenBg  = 0xff0d1117;
    constexpr uint32_t ledGreen  = 0xff5fd35f;
    constexpr uint32_t lcdTeal   = 0xff35d0c8;
    constexpr uint32_t waveRed   = 0xffe0453a;
    constexpr uint32_t waveGreen = 0xff3fd35f;
    constexpr uint32_t waveBlue  = 0xff3f9fe0;

    inline juce::Colour c (uint32_t v) { return juce::Colour (v); }

    inline juce::Font mono (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(),
                                              size, bold ? juce::Font::bold : juce::Font::plain));
    }

    // colores de los cue chips (8 rotando)
    inline juce::Colour chipColour (int idx)
    {
        static const uint32_t cols[8] = {
            0xffe0453a, 0xffe0a63a, 0xffd3d33a, 0xff3fd35f,
            0xff3fc9d0, 0xff3f7fe0, 0xff9f5fe0, 0xffe05fbf
        };
        return c (cols[((idx % 8) + 8) % 8]);
    }
}

// ============================================================================
//  LookAndFeel (knobs, toggles, combos, fader)
// ============================================================================
class MpcLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
};

// ============================================================================
//  Botón estilo MPC (beige / azul / rojo / LCD)
// ============================================================================
class MpcButton : public juce::Component
{
public:
    enum Style { Beige, Blue, Red, Black, Orange };

    MpcButton (const juce::String& label, Style s = Beige)
        : label (label), style (s) {}

    std::function<void()> onClick;

    void setToggled (bool t) { if (toggled != t) { toggled = t; repaint(); } }
    bool isToggled() const { return toggled; }
    void setLabel (const juce::String& s) { if (label != s) { label = s; repaint(); } }
    juce::String getLabel() const { return label; }
    void setFontSize (float f) { fontSize = f; repaint(); }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (1.5f);
        juce::Colour base;
        switch (style)
        {
            case Beige:  base = mpcui::c (mpcui::beige);  break;
            case Blue:   base = mpcui::c (mpcui::blue);   break;
            case Red:    base = mpcui::c (mpcui::red);    break;
            case Black:  base = mpcui::c (mpcui::dark);   break;
            case Orange: base = mpcui::c (mpcui::orange); break;
        }
        if (pressed) base = base.darker (0.30f);
        else if (toggled) base = base.brighter (0.18f);

        g.setColour (juce::Colours::black.withAlpha (0.30f));
        g.fillRoundedRectangle (b.translated (0.0f, 1.5f), 3.0f);
        g.setColour (base);
        g.fillRoundedRectangle (b, 3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawRoundedRectangle (b, 3.0f, 1.0f);

        if (toggled)
        {
            g.setColour (mpcui::c (mpcui::ledGreen));
            g.fillEllipse (b.getRight() - 9.0f, b.getY() + 4.0f, 5.0f, 5.0f);
        }

        const bool darkText = (style == Beige);
        g.setColour (darkText ? juce::Colours::black.withAlpha (0.80f)
                              : juce::Colours::white.withAlpha (0.92f));
        if (style == Black) g.setColour (mpcui::c (mpcui::lcdTeal));
        g.setFont (mpcui::mono (fontSize, true));
        g.drawText (label, getLocalBounds(), juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent&) override { pressed = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        pressed = false;
        if (onClick != nullptr && contains (e.position))
            onClick();
        repaint();
    }

private:
    juce::String label;
    Style style;
    bool toggled = false, pressed = false;
    float fontSize = 12.0f;
};

// ============================================================================
//  Overlay de confirmación de tonalidad (regla del proyecto: preguntar al subir)
// ============================================================================
class KeyAskPanel : public juce::Component
{
public:
    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colours::black.withAlpha (0.82f));
        auto box = getLocalBounds().toFloat().reduced (14.0f);
        g.setColour (mpcui::c (mpcui::screenBg));
        g.fillRoundedRectangle (box, 6.0f);
        g.setColour (mpcui::c (mpcui::lcdTeal));
        g.drawRoundedRectangle (box, 6.0f, 1.5f);
    }
};

// ============================================================================
//  Pantalla estilo Serato
// ============================================================================
class MpcScreen : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit MpcScreen (ShabaniAudioProcessor& p)
        : proc (p)
    {
        setOpaque (true);

        addAndMakeVisible (keyAskPanel);
        keyAskPanel.setVisible (false);
        keyAskPanel.toFront (false);

        keyAskTitle.setFont (mpcui::mono (14, true));
        keyAskTitle.setColour (juce::Label::textColourId, mpcui::c (mpcui::lcdTeal));
        keyAskTitle.setJustificationType (juce::Justification::centred);
        keyAskTitle.setText ("TONALIDAD (KEY / ESCALA)", juce::dontSendNotification);
        keyAskPanel.addAndMakeVisible (keyAskTitle);

        keyAskInfo.setFont (mpcui::mono (11));
        keyAskInfo.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.85f));
        keyAskInfo.setJustificationType (juce::Justification::centred);
        keyAskPanel.addAndMakeVisible (keyAskInfo);

        for (int i = 0; i < 12; ++i)
            keyRootCombo.addItem (juce::String (shabani::pitchClassName (i)), i + 1);
        keyScaleCombo.addItem ("MAYOR", 1);
        keyScaleCombo.addItem ("MENOR", 2);
        keyAskPanel.addAndMakeVisible (keyRootCombo);
        keyAskPanel.addAndMakeVisible (keyScaleCombo);

        keyOkBtn.onClick = [this]
        {
            proc.setKeyManual (keyRootCombo.getSelectedItemIndex(),
                               keyScaleCombo.getSelectedItemIndex() == 1);
            keyAskPanel.setVisible (false);
        };
        keyAskPanel.addAndMakeVisible (keyOkBtn);

        // knobs de parámetros del pad seleccionado
        auto setupKnob = [this] (int i, double mn, double mx, double step, double skew)
        {
            knobs[i].setRange (mn, mx, step);
            knobs[i].setSkewFactor (skew);
            knobs[i].setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            knobs[i].onValueChange = [this, i] { if (! updatingKnobs) applyParam (i, knobs[i].getValue()); };
            addAndMakeVisible (knobs[i]);
        };
        setupKnob (kPitch, -24.0, 24.0, 0.1, 1.0);
        setupKnob (kTune,  -50.0, 50.0, 1.0, 1.0);
        setupKnob (kLevel,  0.0,  2.0, 0.01, 1.0);
        setupKnob (kPan,   -1.0,  1.0, 0.01, 1.0);
        setupKnob (kAtk,    0.0,  2.0, 0.001, 0.4);
        setupKnob (kRel,    0.0,  4.0, 0.001, 0.4);
        setupKnob (kFilt,  40.0, 20000.0, 1.0, 0.3);
        setupKnob (kSpeed,  0.25, 4.0, 0.01, 1.0);
        setupKnob (kOut,    0.0,  4.0, 1.0, 1.0);

        const char* names[kNumParams] = { "PITCH", "TUNE", "LEVEL", "PAN", "ATK",
                                          "REL", "FILT", "SPEED", "OUT" };
        for (int i = 0; i < kNumParams; ++i)
        {
            knobLabels[i].setText (names[i], juce::dontSendNotification);
            knobLabels[i].setFont (mpcui::mono (10, true));
            knobLabels[i].setColour (juce::Label::textColourId, mpcui::c (mpcui::lcdTeal));
            knobLabels[i].setJustificationType (juce::Justification::centred);
            addAndMakeVisible (knobLabels[i]);
        }
    }

    // rangos por knob (para el DATA dial del editor)
    void paramRange (int idx, double& mn, double& mx) const
    {
        switch (idx)
        {
            case kPitch: mn = -24; mx = 24; break;
            case kTune:  mn = -50; mx = 50; break;
            case kLevel: mn = 0;   mx = 2;  break;
            case kPan:   mn = -1;  mx = 1;  break;
            case kAtk:   mn = 0;   mx = 2;  break;
            case kRel:   mn = 0;   mx = 4;  break;
            case kFilt:  mn = 40;  mx = 20000; break;
            case kSpeed: mn = 0.25; mx = 4; break;
            case kOut:   mn = 0;   mx = 4;  break;
            default:     mn = 0;   mx = 1;  break;
        }
    }

    void applyParam (int idx, double value)
    {
        const int sel = proc.uiSelectedPad.load();
        proc.editPad (sel, [idx, value] (shabani::PadUI& p)
        {
            switch (idx)
            {
                case kPitch: p.pitchSemi = (float) juce::jlimit (-24.0, 24.0, value); break;
                case kTune:  p.detune    = (float) juce::jlimit (-50.0, 50.0, value); break;
                case kLevel: p.gain      = (float) juce::jlimit (0.0, 2.0, value);    break;
                case kPan:   p.pan       = (float) juce::jlimit (-1.0, 1.0, value);   break;
                case kAtk:   p.attack    = (float) juce::jlimit (0.0, 2.0, value);    break;
                case kRel:   p.release   = (float) juce::jlimit (0.005, 4.0, value);  break;
                case kFilt:  p.filterHz  = (float) juce::jlimit (40.0, 20000.0, value); break;
                case kSpeed: p.speed     = (float) juce::jlimit (0.25, 4.0, value);   break;
                case kOut:   p.routing   = (int) juce::jlimit (0.0, 4.0, std::round (value)); break;
            }
        });
    }

    void refreshFromPad()
    {
        const auto p = proc.getPadUI (proc.uiSelectedPad.load());
        updatingKnobs = true;
        knobs[kPitch].setValue (p.pitchSemi, juce::dontSendNotification);
        knobs[kTune].setValue  (p.detune,    juce::dontSendNotification);
        knobs[kLevel].setValue (p.gain,      juce::dontSendNotification);
        knobs[kPan].setValue   (p.pan,       juce::dontSendNotification);
        knobs[kAtk].setValue   (p.attack,    juce::dontSendNotification);
        knobs[kRel].setValue   (p.release,   juce::dontSendNotification);
        knobs[kFilt].setValue  (p.filterHz,  juce::dontSendNotification);
        knobs[kSpeed].setValue (p.speed,     juce::dontSendNotification);
        knobs[kOut].setValue   ((double) p.routing, juce::dontSendNotification);
        updatingKnobs = false;
        repaint();
    }

    void setKnobFocus (int i)
    {
        focusParam = ((i % kNumParams) + kNumParams) % kNumParams;
        repaint();
    }
    int getKnobFocus() const { return focusParam; }
    double knobValue (int i) const { return knobs[i].getValue(); }

    void setKeyAskVisible (bool v)
    {
        if (v == keyAskPanel.isVisible()) return;
        if (v)
        {
            const auto k = proc.getKeyInfo();
            const int root = k.first >= 0 ? k.first : 0;
            keyRootCombo.setSelectedItemIndex (root, juce::dontSendNotification);
            keyScaleCombo.setSelectedItemIndex (k.second ? 1 : 0, juce::dontSendNotification);
            keyAskInfo.setText (k.first >= 0
                ? juce::String ("He detectado: ") + shabani::pitchClassName (k.first)
                  + (k.second ? " menor" : " mayor") + ".  Confirma o elige otra:"
                : "No pude detectar la tonalidad con seguridad. Elige la escala:",
                juce::dontSendNotification);
        }
        keyAskPanel.setVisible (v);
    }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        if (! files.isEmpty())
            proc.loadMainSample (juce::File (files[0]));
    }

    enum { kPitch = 0, kTune, kLevel, kPan, kAtk, kRel, kFilt, kSpeed, kOut, kNumParams };

private:
    juce::Rectangle<int> headerRect, waveRect, paramsRect;

    ShabaniAudioProcessor& proc;
    juce::Slider knobs[kNumParams];
    juce::Label knobLabels[kNumParams];
    int focusParam = 0;
    bool updatingKnobs = false;
    int dragMarker = -1;

    KeyAskPanel keyAskPanel;
    juce::Label keyAskTitle, keyAskInfo;
    juce::ComboBox keyRootCombo, keyScaleCombo;
    MpcButton keyOkBtn { "APLICAR", MpcButton::Orange };
};

// ============================================================================
//  Pad (mini waveform estilo Serato por pad)
// ============================================================================
class MpcPad : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    MpcPad (ShabaniAudioProcessor& p, int idx)
        : proc (p), padIndex (idx) {}

    void setPadIndex (int i) { padIndex = i; }

    void refresh (bool isActive, bool isSelected)
    {
        const auto p = proc.getPadUI (padIndex);
        padName = juce::String (p.name);
        hasOwn = p.hasOwnSample;
        active = isActive;
        selected = isSelected;
        proc.fillMiniWave (padIndex, mini, 24);
        repaint();
    }

    // actualización ligera (solo actividad / selección)
    void setStates (bool isActive, bool isSelected)
    {
        if (active != isActive || selected != isSelected)
        {
            active = isActive;
            selected = isSelected;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (1.5f);
        juce::Colour base = mpcui::c (mpcui::padGrey);
        if (active) base = base.brighter (0.25f);

        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (b.translated (0.0f, 2.0f), 4.0f);
        g.setColour (base);
        g.fillRoundedRectangle (b, 4.0f);

        // mini waveform
        const float midY = b.getCentreY();
        const float bw = b.getWidth() / 24.0f;
        juce::Path wave;
        for (int i = 0; i < 24; ++i)
        {
            const float h = juce::jlimit (1.0f, b.getHeight() * 0.45f, mini[i] * b.getHeight() * 0.42f);
            wave.addRectangle (b.getX() + i * bw + 1.0f, midY - h, std::max (1.5f, bw - 2.0f), h * 2.0f);
        }
        g.setColour (mpcui::c (mpcui::lcdTeal).withAlpha (hasOwn ? 0.95f : 0.55f));
        g.fillPath (wave);

        // número y nombre
        g.setFont (mpcui::mono (10, true));
        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.drawText (juce::String (padIndex + 1).paddedLeft ('0', 2),
                    b.removeFromTop (14.0f), juce::Justification::topLeft);
        g.setFont (mpcui::mono (10, true));
        g.drawText (padName, b.removeFromBottom (14.0f),
                    juce::Justification::centred);

        if (hasOwn)
        {
            g.setColour (mpcui::c (mpcui::orange));
            g.fillEllipse (b.getRight() - 8.0f, b.getY() + 4.0f, 5.0f, 5.0f);
        }

        if (selected)
        {
            g.setColour (juce::Colours::white);
            g.drawRoundedRectangle (b, 4.0f, 2.0f);
        }
        else if (active)
        {
            g.setColour (mpcui::c (mpcui::ledGreen));
            g.drawRoundedRectangle (b, 4.0f, 2.0f);
        }
        else
        {
            g.setColour (mpcui::c (mpcui::padDark));
            g.drawRoundedRectangle (b, 4.0f, 1.0f);
        }
    }

    void mouseDown (const juce::MouseEvent&) override
    {
        proc.uiSelectedPad.store (padIndex);
        proc.triggerPad (padIndex, 1.0f);
    }
    void mouseUp (const juce::MouseEvent&) override { proc.releasePad (padIndex); }
    void mouseDoubleClick (const juce::MouseEvent&) override { renamePad(); }

    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        if (! files.isEmpty())
            proc.loadPadSample (padIndex, juce::File (files[0]));
    }

private:
    void renamePad();

    ShabaniAudioProcessor& proc;
    int padIndex;
    juce::String padName;
    bool hasOwn = false, active = false, selected = false;
    float mini[24] {};
};

// ============================================================================
//  Editor principal
// ============================================================================
class ShabaniEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ShabaniEditor (ShabaniAudioProcessor&);
    ~ShabaniEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPads();
    void updateDisplays();
    void syncModeButtons();
    void openLoadDialog();
    void doChop (shabani::ChopMode mode);
    void applyDataDial (float delta);

    ShabaniAudioProcessor& proc;
    MpcLookAndFeel lnf;
    MpcScreen screen;

    std::array<std::unique_ptr<MpcPad>, 16> padGrid;

    std::unique_ptr<MpcButton> loadBtn, bankABtn, bankBBtn;
    std::unique_ptr<MpcButton> analyzeBtn, slicerBtn, randomBtn;
    std::unique_ptr<MpcButton> kbdBtn, quantBtn, monoBtn, revBtn, loopBtn, holdBtn;
    std::unique_ptr<MpcButton> recBtn, stopBtn, playBtn;
    std::unique_ptr<MpcButton> cursorUpBtn, cursorDownBtn, shiftBtn;

    juce::ComboBox divCombo;
    juce::Slider masterVol;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterAtt;
    juce::ToggleButton keyLockBtn, syncBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> keyLockAtt, syncAtt;
    juce::Slider dataDial, tempoDial;
    juce::Label dataLabel, tempoLabel;
    juce::Label brandLabel, mpcLabel, tagLabel;

    MpcButton keyDisplay { "KEY: --", MpcButton::Black };
    MpcButton bpmDisplay { "BPM --", MpcButton::Black };

    float lastDataVal = 0.5f;
    uint32_t lastVersion = 0;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShabaniEditor)
};
