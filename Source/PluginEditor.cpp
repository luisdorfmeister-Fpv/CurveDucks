#include "PluginEditor.h"

using namespace juce;

namespace
{
    void setupKnob (NeonKnob& k, AudioProcessorValueTreeState& apvts, const char* id)
    {
        if (auto* p = apvts.getParameter (id))
            k.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    }
}

CurveDuckAudioProcessorEditor::CurveDuckAudioProcessorEditor (CurveDuckAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), curveEditor (p)
{
    setLookAndFeel (&laf);

    addAndMakeVisible (curveEditor);
    addAndMakeVisible (presetBox);

    for (auto* b : { &prevBtn, &nextBtn, &undoBtn, &redoBtn, &flipBtn, &invertBtn, &drawBtn, &snapBtn, &bypassBtn, &modeBtn })
        addAndMakeVisible (*b);

    for (auto* k : { &speedK, &depthK, &smoothK, &phaseK, &tensionK, &mixK, &gainK })
        addAndMakeVisible (*k);

    addAndMakeVisible (retrigBox);

    // ---- Preset-Leiste ----
    presetBox.getName   = [this] { return currentPresetName(); };
    presetBox.getPoints = [this] { return proc.getDisplayedPoints(); };
    presetBox.onClick   = [this] { showPresetMenu(); };

    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (+1); };

    // ---- Werkzeuge ----
    undoBtn.onClick   = [this] { curveEditor.undo(); };
    redoBtn.onClick   = [this] { curveEditor.redo(); };
    flipBtn.onClick   = [this] { curveEditor.mirrorCurve(); };
    invertBtn.onClick = [this] { curveEditor.invertCurve(); };

    drawBtn.setClickingTogglesState (true);
    drawBtn.onClick = [this] { curveEditor.setDrawMode (drawBtn.getToggleState()); };

    snapBtn.setClickingTogglesState (true);
    snapBtn.setToggleState (true, dontSendNotification);
    snapBtn.onClick = [this] { curveEditor.setSnap (snapBtn.getToggleState()); };

    bypassBtn.setClickingTogglesState (true);
    modeBtn.setSegments ("SYNC", "HZ");
    modeBtn.setClickingTogglesState (true);

    // ---- Parameter-Anbindung (alles automatisierbar) ----
    auto& apvts = proc.apvts;
    speedAtt   = std::make_unique<SliderAtt> (apvts, ParamIDs::speed, speedK);
    depthAtt   = std::make_unique<SliderAtt> (apvts, ParamIDs::depth, depthK);
    smoothAtt  = std::make_unique<SliderAtt> (apvts, ParamIDs::smooth, smoothK);
    phaseAtt   = std::make_unique<SliderAtt> (apvts, ParamIDs::phase, phaseK);
    tensionAtt = std::make_unique<SliderAtt> (apvts, ParamIDs::tension, tensionK);
    mixAtt     = std::make_unique<SliderAtt> (apvts, ParamIDs::mix, mixK);
    gainAtt    = std::make_unique<SliderAtt> (apvts, ParamIDs::gain, gainK);
    modeAtt    = std::make_unique<ButtonAtt> (apvts, ParamIDs::speedMode, modeBtn);
    bypassAtt  = std::make_unique<ButtonAtt> (apvts, ParamIDs::bypass, bypassBtn);

    if (auto* rp = dynamic_cast<AudioParameterChoice*> (apvts.getParameter (ParamIDs::retrig)))
    {
        int id = 1;
        for (auto& c : rp->choices)
            retrigBox.addItem (c, id++);
    }
    retrigAtt = std::make_unique<ComboAtt> (apvts, ParamIDs::retrig, retrigBox);

    tensionK.getProperties().set ("bipolar", true);

    setupKnob (speedK, apvts, ParamIDs::speed);
    setupKnob (depthK, apvts, ParamIDs::depth);
    setupKnob (smoothK, apvts, ParamIDs::smooth);
    setupKnob (phaseK, apvts, ParamIDs::phase);
    setupKnob (tensionK, apvts, ParamIDs::tension);
    setupKnob (mixK, apvts, ParamIDs::mix);
    setupKnob (gainK, apvts, ParamIDs::gain);

    registerHostMenu (speedK,   ParamIDs::speed);
    registerHostMenu (modeBtn,  ParamIDs::speedMode);
    registerHostMenu (depthK,   ParamIDs::depth);
    registerHostMenu (smoothK,  ParamIDs::smooth);
    registerHostMenu (phaseK,   ParamIDs::phase);
    registerHostMenu (tensionK, ParamIDs::tension);
    registerHostMenu (mixK,     ParamIDs::mix);
    registerHostMenu (gainK,    ParamIDs::gain);
    registerHostMenu (bypassBtn, ParamIDs::bypass);
    registerHostMenu (retrigBox, ParamIDs::retrig);
    registerHostMenu (presetBox, ParamIDs::preset);

    lastSync = proc.isSyncMode();
    speedK.refreshText();

    setResizable (true, true);
    setResizeLimits (600, 380, 1600, 1000);
    setSize (800, 480);

    startTimerHz (60);
}

CurveDuckAudioProcessorEditor::~CurveDuckAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void CurveDuckAudioProcessorEditor::registerHostMenu (Component& c, const char* paramID)
{
    hostMenuTargets.emplace_back (&c, String (paramID));
    c.addMouseListener (this, true);   // auch Klicks auf Kind-Komponenten (z. B. Textfeld des Reglers)
}

void CurveDuckAudioProcessorEditor::mouseDown (const MouseEvent& e)
{
    if (! e.mods.isPopupMenu() || e.eventComponent == this)
        return;

    for (auto& [comp, id] : hostMenuTargets)
    {
        if (comp != e.eventComponent && ! comp->isParentOf (e.eventComponent))
            continue;

        if (auto* ctx = getHostContext())
            if (auto* param = proc.apvts.getParameter (id))
                if (auto menu = ctx->getContextMenuForParameter (param))
                    menu->showNativeMenu (e.getEventRelativeTo (this).getPosition());
        return;
    }
}

//==============================================================================
void CurveDuckAudioProcessorEditor::timerCallback()
{
    curveEditor.tick();

    // Speed-Anzeige wechselt zwischen Taktwerten und Hz (auch bei Automation des Modus)
    const bool sync = proc.isSyncMode();
    if (sync != lastSync)
    {
        lastSync = sync;
        speedK.refreshText();
    }

    undoBtn.setEnabled (curveEditor.canUndo());
    redoBtn.setEnabled (curveEditor.canRedo());

    if (proc.getPresetIndex() != 0)
        customName = {};

    presetBox.repaint();
}

String CurveDuckAudioProcessorEditor::currentPresetName() const
{
    const int idx = proc.getPresetIndex();
    if (idx > 0 && idx <= Presets::kNumFactory)
        return Presets::factory()[(size_t) idx - 1].name;
    return customName.isEmpty() ? String ("Custom") : customName;
}

void CurveDuckAudioProcessorEditor::stepPreset (int delta)
{
    int idx = proc.getPresetIndex();
    if (idx <= 0)
        idx = delta > 0 ? 1 : Presets::kNumFactory;
    else
        idx = ((idx - 1 + delta + Presets::kNumFactory) % Presets::kNumFactory) + 1;

    curveEditor.pushUndo();
    proc.setPresetIndex (idx);
}

void CurveDuckAudioProcessorEditor::showPresetMenu()
{
    PopupMenu menu;
    const int current = proc.getPresetIndex();

    int id = 1;
    for (auto& fp : Presets::factory())
    {
        menu.addItem (id, fp.name, true, current == id);
        ++id;
    }

    auto files = Presets::userCurveFiles();
    menu.addSeparator();
    PopupMenu user;
    if (files.isEmpty())
        user.addItem (-1, "(noch keine gespeichert)", false, false);
    for (int i = 0; i < files.size(); ++i)
        user.addItem (100 + i, files[i].getFileNameWithoutExtension());
    menu.addSubMenu ("Eigene Kurven", user);

    menu.addSeparator();
    menu.addItem (50, "Aktuelle Kurve speichern ...");
    menu.addItem (51, "Kurve aus Datei laden ...");

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (presetBox).withMinimumWidth (presetBox.getWidth()),
                        [safe = SafePointer<CurveDuckAudioProcessorEditor> (this), files] (int result)
                        {
                            if (safe == nullptr || result <= 0)
                                return;

                            if (result >= 1 && result <= Presets::kNumFactory)
                            {
                                safe->curveEditor.pushUndo();
                                safe->proc.setPresetIndex (result);
                            }
                            else if (result == 50)  safe->promptSaveCurve();
                            else if (result == 51)  safe->loadCurveFromChooser();
                            else if (result >= 100 && result - 100 < files.size())
                                safe->loadCurveFromFile (files[result - 100]);
                        });
}

void CurveDuckAudioProcessorEditor::promptSaveCurve()
{
    auto* aw = new AlertWindow ("Kurve speichern", "Name der Kurve:", MessageBoxIconType::NoIcon, this);
    aw->addTextEditor ("name", customName.isEmpty() ? String ("Meine Kurve") : customName);
    aw->addButton ("Speichern", 1, KeyPress (KeyPress::returnKey));
    aw->addButton ("Abbrechen", 0, KeyPress (KeyPress::escapeKey));

    aw->enterModalState (true,
                         ModalCallbackFunction::create ([safe = SafePointer<CurveDuckAudioProcessorEditor> (this), aw] (int r)
                         {
                             if (r == 1 && safe != nullptr)
                             {
                                 const auto name = aw->getTextEditorContents ("name");
                                 if (Presets::saveUserCurve (name, safe->proc.curve))
                                     safe->customName = name.trim();
                             }
                         }),
                         true);
}

void CurveDuckAudioProcessorEditor::loadCurveFromFile (const File& f)
{
    CurveModel m;
    if (Presets::loadUserCurve (f, m))
    {
        curveEditor.loadPoints (m.pts);
        customName = f.getFileNameWithoutExtension();
    }
}

void CurveDuckAudioProcessorEditor::loadCurveFromChooser()
{
    Presets::userFolder().createDirectory();
    chooser = std::make_unique<FileChooser> ("Kurve laden", Presets::userFolder(), "*.cdcurve");

    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [safe = SafePointer<CurveDuckAudioProcessorEditor> (this)] (const FileChooser& fc)
                          {
                              if (safe == nullptr)
                                  return;
                              const auto f = fc.getResult();
                              if (f.existsAsFile())
                                  safe->loadCurveFromFile (f);
                          });
}

//==============================================================================
void CurveDuckAudioProcessorEditor::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (Neon::bg.brighter (0.03f), 0.f, 0.f, Neon::bg, 0.f, (float) getHeight(), false));
    g.fillAll();

    // sanfter Farbschimmer oben
    g.setGradientFill (ColourGradient (Neon::violet.withAlpha (0.10f), (float) getWidth(), 0.f,
                                       Colours::transparentBlack, (float) getWidth() * 0.4f, (float) getHeight() * 0.4f, true));
    g.fillRect (getLocalBounds());

    // Logo
    g.setGradientFill (ColourGradient (Neon::cyan, (float) logoRect.getX(), 0.f,
                                       Neon::violet, (float) logoRect.getRight(), 0.f, false));
    g.setFont (Neon::font (21.f, true));
    g.drawText ("CurveDuck", logoRect, Justification::centredLeft);

    // untere Leiste
    auto panel = bottomPanel.toFloat();
    g.setGradientFill (ColourGradient (Neon::panel.brighter (0.04f), 0.f, panel.getY(), Neon::bg, 0.f, panel.getBottom(), false));
    g.fillRoundedRectangle (panel, 12.f);
    g.setColour (Neon::line);
    g.drawRoundedRectangle (panel.reduced (0.5f), 12.f, 1.2f);

    g.setFont (Neon::font (11.f, true));
    for (size_t i = 0; i < labelRects.size(); ++i)
    {
        g.setColour (i == 0 ? Neon::cyan : Neon::dim);
        g.drawText (kLabels[i], labelRects[i], i == 0 ? Justification::centredLeft : Justification::centred);
    }
}

void CurveDuckAudioProcessorEditor::resized()
{
    auto b = getLocalBounds().reduced (10, 8);

    auto top = b.removeFromTop (34);
    b.removeFromTop (6);

    const int bottomH = jlimit (104, 150, (int) ((float) getHeight() * 0.27f));
    bottomPanel = b.removeFromBottom (bottomH);
    b.removeFromBottom (6);
    curveEditor.setBounds (b);

    // Obere Leiste: von rechts nach links
    auto place = [&top] (Component& c, int w)
    {
        c.setBounds (top.removeFromRight (w));
        top.removeFromRight (4);
    };
    place (bypassBtn, 56);
    place (snapBtn, 44);
    place (drawBtn, 48);
    place (invertBtn, 52);
    place (flipBtn, 42);
    place (redoBtn, 44);
    place (undoBtn, 44);

    logoRect = top.removeFromLeft (110);
    top.removeFromLeft (6);

    top = top.withTrimmedRight (4);
    prevBtn.setBounds (top.removeFromLeft (24));
    top.removeFromLeft (3);
    nextBtn.setBounds (top.removeFromRight (24));
    top.removeFromRight (3);
    presetBox.setBounds (top.withWidth (jmin (top.getWidth(), 260)));

    // Untere Leiste: 8 Spalten
    auto area = bottomPanel.reduced (10, 6);
    const float weights[8] = { 1.5f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.f, 1.25f };
    float total = 0.f;
    for (float w : weights) total += w;

    NeonKnob* knobs[7] = { &speedK, &depthK, &smoothK, &phaseK, &tensionK, &mixK, &gainK };

    float x = (float) area.getX();
    for (int i = 0; i < 8; ++i)
    {
        const int w = roundToInt ((float) area.getWidth() * weights[i] / total);
        auto slot = Rectangle<int> (roundToInt (x), area.getY(), w, area.getHeight());
        x += (float) area.getWidth() * weights[i] / total;

        auto labelRow = slot.removeFromTop (20);
        labelRects[(size_t) i] = labelRow;

        if (i == 0)
        {
            modeBtn.setBounds (labelRow.removeFromRight (64).reduced (0, 1));
            labelRects[0] = labelRow;
        }

        if (i < 7)
            knobs[i]->setBounds (slot.reduced (2, 0));
        else
            retrigBox.setBounds (slot.withSizeKeepingCentre (jmin (slot.getWidth() - 6, 110), 28));
    }
}
