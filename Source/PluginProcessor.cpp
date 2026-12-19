#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

const SyncDivision kSyncDivisions[kNumSyncDivisions] = {
    { "1/32T", 0.125 * 2.0 / 3.0, 0 }, { "1/32", 0.125, 0 },       { "1/16T", 0.25 * 2.0 / 3.0, 0 },
    { "1/32.", 0.1875, 0 },            { "1/16", 0.25, 0 },        { "1/8T", 0.5 * 2.0 / 3.0, 0 },
    { "1/16.", 0.375, 0 },             { "1/8", 0.5, 0 },          { "1/4T", 2.0 / 3.0, 0 },
    { "1/8.", 0.75, 0 },               { "1/4", 1.0, 0 },          { "1/2T", 4.0 / 3.0, 0 },
    { "1/4.", 1.5, 0 },                { "1/2", 2.0, 0 },          { "1/1T", 8.0 / 3.0, 0 },
    { "1/2.", 3.0, 0 },                { "1/1", 4.0, 0 },          { "1/1.", 6.0, 0 },
    { "2 Bars", 0.0, 2 },              { "4 Bars", 0.0, 4 }
};

namespace
{
    constexpr int kDefaultSyncIndex = 10;   // "1/4"

    // SMOOTH 0..1 -> Zeitkonstante in ms (immer mindestens 0.4 ms gegen Knackser)
    float smoothToMs (float s) { return 0.4f + s * s * 60.f; }

    juce::String pctText (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; }
    float pctValue (const juce::String& t) { return juce::jlimit (0.f, 1.f, t.getFloatValue() / 100.f); }
}

int CurveDuckAudioProcessor::syncIndexFromNorm (float v) noexcept
{
    return juce::jlimit (0, kNumSyncDivisions - 1, juce::roundToInt (v * (float) (kNumSyncDivisions - 1)));
}

float CurveDuckAudioProcessor::hzFromNorm (float v) noexcept
{
    return 0.05f * std::pow (1000.f, juce::jlimit (0.f, 1.f, v));   // 0.05 .. 50 Hz
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout CurveDuckAudioProcessor::createLayout()
{
    using namespace juce;
    using Attr = AudioParameterFloatAttributes;
    AudioProcessorValueTreeState::ParameterLayout layout;

    // SPEED: ein Regler (0..1), Anzeige/Bedeutung hängt vom Modus ab
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::speed, 1 }, "Speed", NormalisableRange<float> (0.f, 1.f),
        (float) kDefaultSyncIndex / (float) (kNumSyncDivisions - 1),
        Attr().withStringFromValueFunction ([this] (float v, int) -> String
               {
                   if (isSyncMode())
                       return kSyncDivisions[syncIndexFromNorm (v)].name;
                   const float hz = hzFromNorm (v);
                   return String (hz, hz < 1.f ? 3 : (hz < 10.f ? 2 : 1)) + " Hz";
               })
              .withValueFromStringFunction ([this] (const String& text) -> float
               {
                   const auto t = text.trim();
                   if (isSyncMode())
                   {
                       for (int i = 0; i < kNumSyncDivisions; ++i)
                           if (t.equalsIgnoreCase (kSyncDivisions[i].name))
                               return (float) i / (float) (kNumSyncDivisions - 1);
                       return (float) kDefaultSyncIndex / (float) (kNumSyncDivisions - 1);
                   }
                   const float hz = jlimit (0.05f, 50.f, t.getFloatValue());
                   return std::log (hz / 0.05f) / std::log (1000.f);
               })));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::speedMode, 1 }, "Speed Mode",
                                                        StringArray { "SYNC", "HZ" }, 0));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::depth, 1 }, "Depth", NormalisableRange<float> (0.f, 1.f), 1.f,
        Attr().withStringFromValueFunction (pctText).withValueFromStringFunction (pctValue)));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::smooth, 1 }, "Smooth", NormalisableRange<float> (0.f, 1.f), 0.1f,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (smoothToMs (v), 1) + " ms"; })
              .withValueFromStringFunction ([] (const String& t)
               {
                   const float ms = jmax (0.4f, t.getFloatValue());
                   return jlimit (0.f, 1.f, std::sqrt ((ms - 0.4f) / 60.f));
               })));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::phase, 1 }, "Phase", NormalisableRange<float> (0.f, 1.f), 0.f,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 360.f)) + " deg"; })
              .withValueFromStringFunction ([] (const String& t) { return jlimit (0.f, 1.f, t.getFloatValue() / 360.f); })));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::tension, 1 }, "Tension", NormalisableRange<float> (-1.f, 1.f), 0.f,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 2); })));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::mix, 1 }, "Mix", NormalisableRange<float> (0.f, 1.f), 1.f,
        Attr().withStringFromValueFunction (pctText).withValueFromStringFunction (pctValue)));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::gain, 1 }, "Output Gain", NormalisableRange<float> (-24.f, 12.f, 0.01f), 0.f,
        Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::bypass, 1 }, "Bypass", false));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::preset, 1 }, "Curve Preset",
                                                        Presets::choiceNames(), 1));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::retrig, 1 }, "Retrigger",
                                                        StringArray { "Free", "Bar Start", "MIDI Note" }, 0));
    return layout;
}

//==============================================================================
CurveDuckAudioProcessor::CurveDuckAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "CurveDuckState", createLayout())
{
    speedModeRaw = apvts.getRawParameterValue (ParamIDs::speedMode);
    speedRaw     = apvts.getRawParameterValue (ParamIDs::speed);
    depthRaw     = apvts.getRawParameterValue (ParamIDs::depth);
    smoothRaw    = apvts.getRawParameterValue (ParamIDs::smooth);
    phaseRaw     = apvts.getRawParameterValue (ParamIDs::phase);
    tensionRaw   = apvts.getRawParameterValue (ParamIDs::tension);
    mixRaw       = apvts.getRawParameterValue (ParamIDs::mix);
    gainRaw      = apvts.getRawParameterValue (ParamIDs::gain);
    bypassRaw    = apvts.getRawParameterValue (ParamIDs::bypass);
    presetRaw    = apvts.getRawParameterValue (ParamIDs::preset);
    retrigRaw    = apvts.getRawParameterValue (ParamIDs::retrig);

    for (auto& b : inBins)  b.store (0.f);
    for (auto& b : outBins) b.store (0.f);

    sharedLuts  = std::make_unique<LutSet>();
    audioLuts   = std::make_unique<LutSet>();
    scratchLuts = std::make_unique<LutSet>();

    curve.pts = Presets::factory()[0].pts;
    lastAppliedPreset = 1;

    renderAllLuts();
    *audioLuts = *sharedLuts;
    localLutVersion = lutVersion.load();

    apvts.addParameterListener (ParamIDs::tension, this);
    apvts.addParameterListener (ParamIDs::preset, this);
    startTimerHz (30);
}

CurveDuckAudioProcessor::~CurveDuckAudioProcessor()
{
    stopTimer();
    apvts.removeParameterListener (ParamIDs::tension, this);
    apvts.removeParameterListener (ParamIDs::preset, this);
}

//==============================================================================
void CurveDuckAudioProcessor::timerCallback()
{
    if (paramDirty.exchange (false))
        refreshFromParams();
}

void CurveDuckAudioProcessor::refreshFromParams()
{
    const int p = juce::jlimit (0, Presets::kNumFactory, getPresetIndex());

    if (p > 0 && p != lastAppliedPreset)
    {
        curve.pts = Presets::factory()[(size_t) p - 1].pts;
        lastAppliedPreset = p;
    }
    else if (p == 0)
    {
        lastAppliedPreset = 0;
    }

    renderAllLuts();
}

void CurveDuckAudioProcessor::renderAllLuts()
{
    const float gt = getGlobalTension();

    curve.renderLUT (scratchLuts->luts[0].data(), CurveModel::kLutSize, gt);

    CurveModel tmp;
    for (int p = 1; p < kNumLuts; ++p)
    {
        tmp.pts = Presets::factory()[(size_t) p - 1].pts;
        tmp.renderLUT (scratchLuts->luts[(size_t) p].data(), CurveModel::kLutSize, gt);
    }

    {
        const juce::SpinLock::ScopedLockType lock (lutLock);
        *sharedLuts = *scratchLuts;
        lutVersion.fetch_add (1);
    }
}

void CurveDuckAudioProcessor::renderCustomLut()
{
    curve.renderLUT (scratchLuts->luts[0].data(), CurveModel::kLutSize, getGlobalTension());

    const juce::SpinLock::ScopedLockType lock (lutLock);
    sharedLuts->luts[0] = scratchLuts->luts[0];
    lutVersion.fetch_add (1);
}

void CurveDuckAudioProcessor::curveEdited()
{
    lastAppliedPreset = 0;

    if (auto* p = apvts.getParameter (ParamIDs::preset))
        if (getPresetIndex() != 0)
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (0.f));
            p->endChangeGesture();
        }

    renderCustomLut();
}

void CurveDuckAudioProcessor::setPresetIndex (int index)
{
    index = juce::jlimit (0, Presets::kNumFactory, index);

    if (auto* p = apvts.getParameter (ParamIDs::preset))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) index));
        p->endChangeGesture();
    }

    refreshFromParams();
}

const std::vector<CurvePoint>& CurveDuckAudioProcessor::getDisplayedPoints() const
{
    const int p = getPresetIndex();
    if (p > 0 && p <= Presets::kNumFactory)
        return Presets::factory()[(size_t) p - 1].pts;
    return curve.pts;
}

//==============================================================================
void CurveDuckAudioProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    const double ramp = 0.02;

    depthSm.reset (sr, ramp);  depthSm.setCurrentAndTargetValue (depthRaw->load());
    mixSm.reset (sr, ramp);    mixSm.setCurrentAndTargetValue (mixRaw->load());
    gainSm.reset (sr, ramp);   gainSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (gainRaw->load()));
    bypassSm.reset (sr, ramp); bypassSm.setCurrentAndTargetValue (bypassRaw->load() > 0.5f ? 1.f : 0.f);

    gSm = 1.f;
    phase = 0.0;
    prevLastBar = -1.0;
    wasPlaying = false;
    curBin = 0;
    binInMax = binOutMax = 0.f;
}

bool CurveDuckAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void CurveDuckAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    for (int c = getTotalNumInputChannels(); c < numCh; ++c)
        buffer.clear (c, 0, numSamples);

    // aktuelle Lookup-Tabellen übernehmen (nie blockieren)
    {
        const juce::SpinLock::ScopedTryLockType lock (lutLock);
        if (lock.isLocked() && lutVersion.load() != localLutVersion)
        {
            *audioLuts = *sharedLuts;
            localLutVersion = lutVersion.load();
        }
    }

    // ---- Parameter ----------------------------------------------------------------
    const bool  syncMode = speedModeRaw->load() < 0.5f;
    const float speedN   = speedRaw->load();
    const int   preset   = juce::jlimit (0, kNumLuts - 1, juce::roundToInt (presetRaw->load()));
    const int   retrig   = juce::jlimit (0, 2, juce::roundToInt (retrigRaw->load()));
    const double phaseOff = (double) phaseRaw->load();
    const float smoothV  = smoothRaw->load();

    depthSm.setTargetValue (depthRaw->load());
    mixSm.setTargetValue (mixRaw->load());
    gainSm.setTargetValue (juce::Decibels::decibelsToGain (gainRaw->load()));
    bypassSm.setTargetValue (bypassRaw->load() > 0.5f ? 1.f : 0.f);

    const float tauSec = smoothToMs (smoothV) * 0.001f;
    const float slew = 1.f - std::exp (-1.f / (tauSec * (float) sampleRate));

    // ---- Host-Informationen -------------------------------------------------------
    double bpm = 120.0, ppq = 0.0, lastBar = 0.0;
    bool havePpq = false, haveBar = false, playing = false;
    int tsNum = 4, tsDen = 4;

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm())                        bpm = *b;
            if (auto p = pos->getPpqPosition())              { ppq = *p;     havePpq = true; }
            if (auto lb = pos->getPpqPositionOfLastBarStart()) { lastBar = *lb; haveBar = true; }
            if (auto ts = pos->getTimeSignature())           { tsNum = ts->numerator; tsDen = juce::jmax (1, ts->denominator); }
            playing = pos->getIsPlaying();
        }

    bpm = juce::jlimit (20.0, 999.0, bpm);
    const double barBeats = 4.0 * (double) tsNum / (double) tsDen;

    // ---- Zykluslänge / Phasenschritt ---------------------------------------------
    double cycleBeats = 1.0, hz = 1.0, phaseInc;
    if (syncMode)
    {
        const auto& d = kSyncDivisions[syncIndexFromNorm (speedN)];
        cycleBeats = d.bars > 0 ? (double) d.bars * barBeats : d.beats;
        phaseInc = bpm / (60.0 * sampleRate * cycleBeats);
    }
    else
    {
        hz = (double) hzFromNorm (speedN);
        phaseInc = hz / sampleRate;
    }

    // ---- Retrigger / Host-Synchronisation (Blockanfang) ---------------------------
    const bool startedNow = playing && ! wasPlaying;

    if (retrig == 2)   // MIDI: nur bei Transport-Start zurücksetzen, Noten im Sample-Loop
    {
        if (startedNow)
            phase = 0.0;
    }
    else if (syncMode)
    {
        if (playing && havePpq)
        {
            double base = 0.0;
            if (retrig == 1 && haveBar && cycleBeats <= barBeats + 1.0e-6)
                base = lastBar;
            phase = (ppq - base) / cycleBeats;
            phase -= std::floor (phase);
        }
    }
    else   // HZ-Modus: freilaufend, bei "Bar Start" am Taktanfang / Transport-Start neu
    {
        if (retrig == 1 && playing && haveBar && havePpq && (startedNow || lastBar != prevLastBar))
        {
            phase = (ppq - lastBar) * 60.0 / bpm * hz;
            phase -= std::floor (phase);
        }
    }

    prevLastBar = lastBar;
    wasPlaying = playing;

    // ---- Verarbeitung -------------------------------------------------------------
    const float* lut = audioLuts->luts[(size_t) preset].data();
    constexpr int mask = CurveModel::kLutSize - 1;

    auto it = midi.begin();
    const auto end = midi.end();
    float lastPos = 0.f;

    for (int s = 0; s < numSamples; ++s)
    {
        while (it != end && (*it).samplePosition <= s)
        {
            if (retrig == 2 && (*it).getMessage().isNoteOn())
                phase = 0.0;
            ++it;
        }

        double pos = phase + phaseOff;
        pos -= std::floor (pos);

        const float fi = (float) (pos * (double) CurveModel::kLutSize);
        const int i0 = (int) fi;
        const float fr = fi - (float) i0;
        const int a = i0 & mask, b = (i0 + 1) & mask;
        const float target = lut[a] + (lut[b] - lut[a]) * fr;

        gSm += (target - gSm) * slew;

        const float depth = depthSm.getNextValue();
        const float mixV  = mixSm.getNextValue();
        const float outG  = gainSm.getNextValue();
        const float byp   = bypassSm.getNextValue();

        const float att  = 1.f - mixV * depth * (1.f - gSm);
        const float gain = att * outG * (1.f - byp) + byp;

        float inPk = 0.f;
        for (int c = 0; c < numCh; ++c)
        {
            auto* d = buffer.getWritePointer (c);
            inPk = juce::jmax (inPk, std::abs (d[s]));
            d[s] *= gain;
        }

        // Wellenform pro Zyklusposition sammeln
        const int bin = juce::jmin (kNumBins - 1, (int) (pos * (double) kNumBins));
        if (bin != curBin)
        {
            inBins[(size_t) curBin].store (binInMax, std::memory_order_relaxed);
            outBins[(size_t) curBin].store (binOutMax, std::memory_order_relaxed);
            curBin = bin;
            binInMax = binOutMax = 0.f;
        }
        binInMax  = juce::jmax (binInMax, inPk);
        binOutMax = juce::jmax (binOutMax, inPk * gain);

        lastPos = (float) pos;
        phase += phaseInc;
        if (phase >= 1.0)
            phase -= std::floor (phase);
    }

    playheadPos.store (lastPos, std::memory_order_relaxed);
    gainDisplay.store (gSm, std::memory_order_relaxed);
}

//==============================================================================
void CurveDuckAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("curve", curve.toString(), nullptr);
    state.setProperty ("stateVersion", 1, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void CurveDuckAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);

            CurveModel loaded;
            if (loaded.fromString (tree.getProperty ("curve").toString()))
                curve = loaded;

            apvts.replaceState (tree);
            lastAppliedPreset = -1;   // Factory-Preset wird beim nächsten Timer-Tick wieder angewendet
            paramDirty = true;
            refreshFromParams();
        }
    }
}

juce::AudioProcessorEditor* CurveDuckAudioProcessor::createEditor()
{
    return new CurveDuckAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CurveDuckAudioProcessor();
}
