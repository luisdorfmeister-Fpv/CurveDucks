#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

//==============================================================================
// Ein Kurvenpunkt. "tension" gehört zum Segment, das an diesem Punkt BEGINNT
// (Punkt i -> Punkt i+1). -1 = schneller Start / flaches Ende,
// 0 = linear, +1 = langsamer Start / steiles Ende.
struct CurvePoint
{
    float x = 0.f, y = 0.f, tension = 0.f;
};

//==============================================================================
// Frei formbare Lautstärkekurve: x = Position im Zyklus (0..1), y = Gain (0..1).
// Die Kurve ist periodisch (x=1 geht nahtlos in x=0 über).
class CurveModel
{
public:
    static constexpr int kLutSize   = 2048;
    static constexpr int kMaxPoints = 128;

    CurveModel() { setDefault(); }

    void setDefault();

    // Formfunktion eines Segments (u 0..1 -> 0..1), t = Tension -1..1
    static float shape (float u, float t) noexcept;

    // Kurvenwert an Position x (0..1); globalTension wird auf alle Segmente addiert
    float evaluate (float x, float globalTension = 0.f) const noexcept;

    // Rendert n Werte (x = i/n) in eine Lookup-Tabelle
    void renderLUT (float* dst, int n, float globalTension) const noexcept;

    // Bearbeitung
    int  insertPoint (float x, float y);          // liefert Index oder -1
    void removePoint (int index);
    void mirror();                                 // horizontal spiegeln
    void invert();                                 // vertikal invertieren
    void applyFreehand (const std::vector<juce::Point<float>>& stroke);
    void sanitise();                               // sortieren, begrenzen, Endpunkte x=0 / x=1

    // Speichern / Laden (Text)
    juce::String toString() const;
    bool fromString (const juce::String&);

    // Pfad fürs Zeichnen (y=1 oben)
    juce::Path toPath (juce::Rectangle<float> area, float globalTension, float stepPx = 2.f) const;

    std::vector<CurvePoint> pts;

private:
    float segmentValue (size_t seg, float x, float globalTension) const noexcept;
};
