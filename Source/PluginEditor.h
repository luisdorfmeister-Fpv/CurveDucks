#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include "PluginProcessor.h"
#include "CurveEditor.h"
#include "NeonUI.h"

//==============================================================================
// Preset-Anzeige mit Mini-Vorschau der Kurve; Klick öffnet das Preset-Menü
class PresetBox : public juce::Component, private juce::Timer
{
public:
    std::function<juce::String()> getName;
    std::function<std::vector<CurvePoint>()> getPoints;
    std::function<void()> onClick;

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat().reduced (1.f);

        g.setGradientFill (ColourGradient (Neon::panel2.brighter (0.12f * hover), 0.f, r.getY(),
                                           Neon::panel2.darker (0.25f), 0.f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 7.f);
        g.setColour (Neon::line.interpolatedWith (Neon::cyan, hover));
        g.drawRoundedRectangle (r, 7.f, 1.2f);

        // Mini-Vorschau
        auto prev = r.removeFromLeft (46.f).reduced (6.f, 5.f);
        if (getPoints)
        {
            CurveModel m;
            m.pts = getPoints();
            if (m.pts.size() >= 2)
            {
                auto path = m.toPath (prev, 0.f, 1.5f);
                g.setGradientFill (ColourGradient (Neon::cyan, prev.getX(), 0.f, Neon::violet, prev.getRight(), 0.f, false));
                g.strokePath (path, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
            }
        }

        g.setFont (Neon::font (12.5f, true));
        g.setColour (Neon::text);
        g.drawText (getName ? getName() : String(), r.reduced (4.f, 0.f), Justification::centredLeft, true);
    }

    void mouseEnter (const juce::MouseEvent&) override { startTimerHz (60); }
    void mouseExit  (const juce::MouseEvent&) override { startTimerHz (60); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && onClick)
            onClick();
    }

private:
    void timerCallback() override
    {
        const float target = isMouseOver() ? 1.f : 0.f;
        hover += (target - hover) * 0.28f;
        if (std::abs (target - hover) < 0.01f)
        {
            hover = target;
            stopTimer();
        }
        repaint();
    }

    float hover = 0.f;
};

//==============================================================================
class CurveDuckAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    explicit CurveDuckAudioProcessorEditor (CurveDuckAudioProcessor&);
    ~CurveDuckAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // Rechtsklick auf Regler/Schalter: Host-Menü (FL Studio: "Create automation clip" usw.)
    void mouseDown (const juce::MouseEvent&) override;

private:
    void registerHostMenu (juce::Component& c, const char* paramID);
    std::vector<std::pair<juce::Component*, juce::String>> hostMenuTargets;

    void timerCallback() override;
    void showPresetMenu();
    void stepPreset (int delta);
    void promptSaveCurve();
    void loadCurveFromFile (const juce::File&);
    void loadCurveFromChooser();
    juce::String currentPresetName() const;

    CurveDuckAudioProcessor& proc;
    NeonLookAndFeel laf;

    CurveEditor curveEditor;
    PresetBox presetBox;

    NeonButton prevBtn { "<" }, nextBtn { ">" };
    NeonButton undoBtn { "UNDO" }, redoBtn { "REDO" }, flipBtn { "FLIP" }, invertBtn { "INVERT" };
    NeonButton drawBtn { "DRAW", Neon::violet }, snapBtn { "SNAP" };
    NeonButton bypassBtn { "BYPASS", Neon::danger };
    NeonButton modeBtn { "SYNC" };

    NeonKnob speedK, depthK, smoothK, phaseK, tensionK, mixK, gainK;
    juce::ComboBox retrigBox;

    juce::Rectangle<int> bottomPanel, logoRect;
    std::array<juce::Rectangle<int>, 8> labelRects;
    static constexpr const char* kLabels[8] = { "SPEED", "DEPTH", "SMOOTH", "PHASE", "TENSION", "MIX", "OUTPUT", "RETRIGGER" };

    juce::String customName;
    bool lastSync = true;
    std::unique_ptr<juce::FileChooser> chooser;

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SliderAtt> speedAtt, depthAtt, smoothAtt, phaseAtt, tensionAtt, mixAtt, gainAtt;
    std::unique_ptr<ButtonAtt> modeAtt, bypassAtt;
    std::unique_ptr<ComboAtt> retrigAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CurveDuckAudioProcessorEditor)
};
