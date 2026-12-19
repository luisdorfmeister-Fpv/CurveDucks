#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <memory>
#include "CurveModel.h"
#include "Presets.h"

//==============================================================================
// Taktwerte für den SYNC-Modus (aufsteigend nach Zykluslänge)
struct SyncDivision
{
    const char* name;
    double beats;   // Länge in Viertelnoten (wenn bars == 0)
    int bars;       // Länge in Takten (wenn > 0, überschreibt beats)
};

constexpr int kNumSyncDivisions = 20;
extern const SyncDivision kSyncDivisions[kNumSyncDivisions];

// Feste Parameter-IDs (nicht ändern, sonst brechen Automation Clips in alten Projekten!)
namespace ParamIDs
{
    inline constexpr const char* speed     = "speed";
    inline constexpr const char* speedMode = "speedMode";
    inline constexpr const char* depth     = "depth";
    inline constexpr const char* smooth    = "smooth";
    inline constexpr const char* phase     = "phase";
    inline constexpr const char* tension   = "tension";
    inline constexpr const char* mix       = "mix";
    inline constexpr const char* gain      = "gain";
    inline constexpr const char* bypass    = "bypass";
    inline constexpr const char* preset    = "preset";
    inline constexpr const char* retrig    = "retrig";
}

//==============================================================================
class CurveDuckAudioProcessor : public juce::AudioProcessor,
                                private juce::AudioProcessorValueTreeState::Listener,
                                private juce::Timer
{
public:
    static constexpr int kNumBins = 256;                          // Live-Wellenform (pro Zyklusposition)
    static constexpr int kNumLuts = 1 + Presets::kNumFactory;     // 0 = Custom, 1..14 = Factory

    CurveDuckAudioProcessor();
    ~CurveDuckAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "CurveDuck"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter (ParamIDs::bypass); }

    //==========================================================================
    // Zugriff für den Editor (Message-Thread)
    bool isSyncMode() const noexcept { return ! speedModeRaw || speedModeRaw->load() < 0.5f; }
    float getGlobalTension() const noexcept { return tensionRaw ? tensionRaw->load() : 0.f; }
    int  getPresetIndex() const noexcept { return presetRaw ? juce::roundToInt (presetRaw->load()) : 0; }
    void setPresetIndex (int index);       // setzt den (automatisierbaren) Preset-Parameter
    void curveEdited();                    // nach jeder Änderung an "curve" aufrufen
    const std::vector<CurvePoint>& getDisplayedPoints() const;

    juce::AudioProcessorValueTreeState apvts;
    CurveModel curve;                      // editierbare Kurve (nur Message-Thread)

    // Live-Anzeige (Audio-Thread schreibt, Editor liest)
    std::atomic<float> playheadPos { 0.f };
    std::atomic<float> gainDisplay { 1.f };
    std::array<std::atomic<float>, kNumBins> inBins, outBins;

    // Text-/Wert-Umrechnung für Speed (auch vom Editor genutzt)
    static int   syncIndexFromNorm (float v) noexcept;
    static float hzFromNorm (float v) noexcept;

private:
    struct LutSet { std::array<std::array<float, CurveModel::kLutSize>, kNumLuts> luts; };

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void parameterChanged (const juce::String&, float) override { paramDirty = true; }
    void timerCallback() override;
    void refreshFromParams();
    void renderAllLuts();
    void renderCustomLut();

    std::atomic<float>* speedModeRaw = nullptr;
    std::atomic<float>* speedRaw = nullptr;
    std::atomic<float>* depthRaw = nullptr;
    std::atomic<float>* smoothRaw = nullptr;
    std::atomic<float>* phaseRaw = nullptr;
    std::atomic<float>* tensionRaw = nullptr;
    std::atomic<float>* mixRaw = nullptr;
    std::atomic<float>* gainRaw = nullptr;
    std::atomic<float>* bypassRaw = nullptr;
    std::atomic<float>* presetRaw = nullptr;
    std::atomic<float>* retrigRaw = nullptr;

    // LUTs: der Message-Thread schreibt "shared", der Audio-Thread kopiert per TryLock nach "audio"
    std::unique_ptr<LutSet> sharedLuts, audioLuts, scratchLuts;
    juce::SpinLock lutLock;
    std::atomic<int> lutVersion { 0 };
    int localLutVersion = -1;

    std::atomic<bool> paramDirty { true };
    int lastAppliedPreset = -1;

    // DSP-Zustand
    double sampleRate = 44100.0;
    double phase = 0.0;
    double prevLastBar = -1.0;
    bool wasPlaying = false;
    float gSm = 1.f;
    juce::SmoothedValue<float> depthSm, mixSm, gainSm, bypassSm;
    int curBin = 0;
    float binInMax = 0.f, binOutMax = 0.f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CurveDuckAudioProcessor)
};
