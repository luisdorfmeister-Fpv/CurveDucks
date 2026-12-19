#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "NeonUI.h"

//==============================================================================
// Das große Kurvenfeld: zeichnen, bearbeiten, Playhead, Live-Wellenform.
class CurveEditor : public juce::Component
{
public:
    explicit CurveEditor (CurveDuckAudioProcessor&);

    void setDrawMode (bool on) { drawMode = on; setMouseCursor (on ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor); }
    void setSnap (bool on) { snapOn = on; }

    // Bearbeitungsfunktionen (mit Undo)
    void pushUndo();
    void undo();
    void redo();
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }
    void mirrorCurve();
    void invertCurve();
    void loadPoints (const std::vector<CurvePoint>& newPts);   // z. B. geladene Kurve

    void tick();   // vom Editor-Timer (Animation + Repaint)

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (14.f, 12.f); }
    juce::Point<float> toPx (float x, float y) const;
    juce::Point<float> fromPx (juce::Point<float> p) const;   // normiert, y=1 oben
    juce::Point<float> snapped (juce::Point<float> n) const;
    int hitPoint (juce::Point<float> px) const;
    int hitSegment (juce::Point<float> px) const;
    void updateHover (juce::Point<float> px);
    void movePoint (int idx, juce::Point<float> n);
    void edited();

    CurveDuckAudioProcessor& proc;

    bool drawMode = false, snapOn = true;
    std::vector<std::vector<CurvePoint>> undoStack, redoStack;

    // Hover / Animation
    int hoverPoint = -1, hoverSeg = -1;
    std::vector<float> glow;

    // Drag-Zustand
    int dragPoint = -1;
    bool dragUndoPushed = false;
    int bendSeg = -1;
    float bendStartT = 0.f;
    bool bendMoved = false, bendUndoPushed = false;
    juce::Point<float> downPos;

    bool drawing = false;
    std::vector<juce::Point<float>> stroke;   // normiert

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CurveEditor)
};
