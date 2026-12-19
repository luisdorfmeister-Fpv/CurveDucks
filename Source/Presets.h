#pragma once
#include <juce_core/juce_core.h>
#include "CurveModel.h"

struct FactoryPreset
{
    juce::String name;
    std::vector<CurvePoint> pts;
};

namespace Presets
{
    constexpr int kNumFactory = 14;   // Preset-Parameter: 0 = Custom, 1..14 = Factory

    const std::vector<FactoryPreset>& factory();
    juce::StringArray choiceNames();  // "Custom" + Factory-Namen

    // Eigene Kurven (Dokumente/CurveDuck/Curves/*.cdcurve)
    juce::File userFolder();
    juce::Array<juce::File> userCurveFiles();
    bool saveUserCurve (const juce::String& name, const CurveModel& model);
    bool loadUserCurve (const juce::File& file, CurveModel& model);
}
