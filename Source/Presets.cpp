#include "Presets.h"
#include <cmath>

namespace
{
    using V = std::vector<CurvePoint>;

    // n Ducks pro Zyklus: Punkt auf 0, Release bis 1 (Anteil "rel" der Ducklänge), dann halten
    V multiDuck (int n, float rel, float tension)
    {
        V v;
        const float pw = 1.f / (float) n;
        for (int k = 0; k < n; ++k)
        {
            const float x0 = (float) k * pw;
            v.push_back ({ x0, 0.f, tension });
            v.push_back ({ x0 + rel * pw, 1.f, 0.f });
            if (k < n - 1)
                v.push_back ({ x0 + pw - 0.004f, 1.f, 0.f });
            else
                v.push_back ({ 1.f, 1.f, 0.f });
        }
        return v;
    }

    V tranceGate()
    {
        V g;
        for (int k = 0; k < 8; ++k)
        {
            const float x0 = (float) k / 8.f;
            g.push_back ({ x0, 1.f, 0.f });
            g.push_back ({ x0 + 0.058f, 1.f, 0.f });
            g.push_back ({ x0 + 0.063f, 0.f, 0.f });
            g.push_back ({ x0 + 0.120f, 0.f, 0.f });
        }
        g.push_back ({ 1.f, 1.f, 0.f });
        return g;
    }

    V sine()
    {
        V s;
        const int n = 32;
        for (int k = 0; k <= n; ++k)
        {
            const float x = (float) k / (float) n;
            s.push_back ({ x, 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * x), 0.f });
        }
        return s;
    }

    std::vector<FactoryPreset> build()
    {
        std::vector<FactoryPreset> p;
        p.push_back ({ "Classic Sidechain", multiDuck (1, 0.55f, -0.35f) });
        p.push_back ({ "Hard Duck",    { { 0.f, 0.f, 0.f }, { 0.10f, 0.f, 0.f }, { 0.42f, 1.f, -0.45f }, { 1.f, 1.f, 0.f } } });
        p.push_back ({ "Soft Pump",    { { 0.f, 0.35f, -0.3f }, { 0.72f, 1.f, 0.f }, { 1.f, 1.f, 0.f } } });
        p.push_back ({ "Slow Release", { { 0.f, 0.f, -0.15f }, { 0.95f, 1.f, 0.f }, { 1.f, 1.f, 0.f } } });
        p.push_back ({ "Reverse Duck", { { 0.f, 0.f, 0.55f }, { 0.985f, 1.f, 0.f }, { 1.f, 1.f, 0.f } } });
        p.push_back ({ "Triplet Pump", multiDuck (3, 0.6f, -0.35f) });
        p.push_back ({ "Half-Time",    { { 0.f, 0.f, -0.35f }, { 0.35f, 1.f, 0.f }, { 0.496f, 1.f, 0.f },
                                         { 0.5f, 0.45f, -0.3f }, { 0.8f, 1.f, 0.f }, { 1.f, 1.f, 0.f } } });
        p.push_back ({ "Trance Gate",  tranceGate() });
        p.push_back ({ "Sine/Tremolo", sine() });
        p.push_back ({ "Saw Up",       { { 0.f, 0.f, 0.f }, { 1.f, 1.f, 0.f } } });
        p.push_back ({ "Saw Down",     { { 0.f, 1.f, 0.f }, { 1.f, 0.f, 0.f } } });
        p.push_back ({ "Bounce",       { { 0.f, 0.f, -0.35f }, { 0.30f, 1.f, 0.f }, { 0.496f, 1.f, 0.f },
                                         { 0.5f, 0.25f, -0.3f }, { 0.62f, 1.f, 0.f }, { 0.746f, 1.f, 0.f },
                                         { 0.75f, 0.45f, -0.3f }, { 0.82f, 1.f, 0.f }, { 0.871f, 1.f, 0.f },
                                         { 0.875f, 0.65f, -0.3f }, { 0.92f, 1.f, 0.f }, { 1.f, 1.f, 0.f } } });
        p.push_back ({ "Offbeat",      { { 0.f, 0.f, 0.f }, { 0.46f, 0.f, 0.f }, { 0.5f, 1.f, 0.f },
                                         { 0.96f, 1.f, 0.f }, { 1.f, 0.f, 0.f } } });
        p.push_back ({ "Double Kick",  { { 0.f, 0.f, -0.4f }, { 0.11f, 0.95f, 0.f }, { 0.145f, 0.95f, 0.f },
                                         { 0.15f, 0.05f, -0.4f }, { 0.30f, 1.f, 0.f }, { 1.f, 1.f, 0.f } } });
        return p;
    }
}

namespace Presets
{
    const std::vector<FactoryPreset>& factory()
    {
        static const std::vector<FactoryPreset> presets = build();
        return presets;
    }

    juce::StringArray choiceNames()
    {
        juce::StringArray names { "Custom" };
        for (auto& p : factory())
            names.add (p.name);
        return names;
    }

    juce::File userFolder()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile ("CurveDuck").getChildFile ("Curves");
    }

    juce::Array<juce::File> userCurveFiles()
    {
        auto files = userFolder().findChildFiles (juce::File::findFiles, false, "*.cdcurve");
        std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
                   { return a.getFileName().compareIgnoreCase (b.getFileName()) < 0; });
        return files;
    }

    bool saveUserCurve (const juce::String& name, const CurveModel& model)
    {
        auto folder = userFolder();
        if (! folder.createDirectory())
            return false;

        const auto cleanName = name.trim().isEmpty() ? juce::String ("Meine Kurve") : name.trim();
        auto file = folder.getChildFile (juce::File::createLegalFileName (cleanName) + ".cdcurve");

        juce::XmlElement xml ("CurveDuckCurve");
        xml.setAttribute ("name", cleanName);
        xml.setAttribute ("points", model.toString());
        return file.replaceWithText (xml.toString());
    }

    bool loadUserCurve (const juce::File& file, CurveModel& model)
    {
        if (auto xml = juce::XmlDocument::parse (file))
            if (xml->hasTagName ("CurveDuckCurve"))
                return model.fromString (xml->getStringAttribute ("points"));
        return false;
    }
}
