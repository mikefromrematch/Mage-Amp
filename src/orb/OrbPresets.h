#pragma once
#include <JuceHeader.h>
#include "orb/OrbDSP.h"
#include "PresetManager.h"

// Orb curves (seven band gains and the level), shared by MAGE Orb and the amp's Orb.
// User curves are .magepreset files in ~/Documents/MAGE/Orb Presets, the same folder
// and format MAGE Orb's own preset menu uses, so a curve saved in one shows in the other.
namespace mage::orb
{
struct Curve
{
    juce::String name;
    std::array<float, numBands> bandDb {};
    float levelDb = 0.0f;
    bool factory = false;
};

inline std::vector<Curve> factoryCurves()
{
    // 100, 200, 400, 800, 1.6k, 3.2k, 6.4k, then level.
    const auto c = [](const char* name, std::array<float, numBands> db, float level = 0.0f) { return Curve { name, db, level, true }; };
    return {
        c("Flat", { 0, 0, 0, 0, 0, 0, 0 }),
        c("Mid Focus", { -3, -1, 2, 5, 3, 0, -2 }, 1.0f),
        c("Solo Lift", { -2, 0, 3, 6, 4, 1, -1 }, 4.0f),
        c("Scooped", { 3, 1, -2, -6, -3, 2, 3 }, 1.5f),
        c("Tight Low End", { -8, -3, 0, 1, 0, 0, 0 }),
        c("Tame the Fizz", { 0, 0, 0, 0, 0, -4, -9 }),
        c("Glass Clean", { -2, -2, -1, 0, 1, 3, 4 }),
        c("Doom Weight", { 4, 3, 0, -2, -1, -3, -6 }, -1.0f),
    };
}

// For MAGE Orb's PresetManager.
inline std::vector<PresetManager::Factory> factoryPresets()
{
    std::vector<PresetManager::Factory> out;
    for (const auto& c : factoryCurves())
    {
        PresetManager::Factory f { c.name, {} };
        for (int b = 0; b < numBands; ++b)
            f.values.push_back({ bandID(b), c.bandDb[(size_t)b] });
        f.values.push_back({ levelID(), c.levelDb });
        out.push_back(std::move(f));
    }
    return out;
}

inline const char* presetFolderName() { return "Orb Presets"; }

// The amp's Orb preset menu: factory curves plus the user's Orb presets.
class CurveLibrary
{
public:
    static juce::File folder()
    {
        return PresetManager::getUserPresetFolder().getParentDirectory().getChildFile(presetFolderName());
    }

    void reload()
    {
        curves = factoryCurves();
        auto files = folder().findChildFiles(juce::File::findFiles, false, "*.magepreset");
        std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b)
                  { return a.getFileName().compareNatural(b.getFileName()) < 0; });
        for (const auto& f : files)
        {
            const auto xml = juce::XmlDocument::parse(f);
            if (xml == nullptr || !xml->hasTagName("MAGEPreset"))
                continue;
            Curve c { f.getFileNameWithoutExtension(), {}, 0.0f, false };
            for (int b = 0; b < numBands; ++b)
                if (auto* e = xml->getChildByAttribute("id", bandID(b)))
                    c.bandDb[(size_t)b] = (float)e->getDoubleAttribute("value");
            if (auto* e = xml->getChildByAttribute("id", levelID()))
                c.levelDb = (float)e->getDoubleAttribute("value");
            if (!isFactory(c.name))
                curves.push_back(c);
        }
    }

    const std::vector<Curve>& all() const { return curves; }
    int numFactory() const { return (int)factoryCurves().size(); }
    bool isFactory(const juce::String& name) const
    {
        for (const auto& c : factoryCurves())
            if (c.name.equalsIgnoreCase(name))
                return true;
        return false;
    }

    static Curve current(juce::AudioProcessorValueTreeState& state)
    {
        Curve c;
        for (int b = 0; b < numBands; ++b)
            c.bandDb[(size_t)b] = state.getRawParameterValue(bandID(b))->load();
        c.levelDb = state.getRawParameterValue(levelID())->load();
        return c;
    }

    // The curve the Orb is set to right now, if it matches one in the list.
    int indexOfCurrent(juce::AudioProcessorValueTreeState& state) const
    {
        const auto now = current(state);
        for (size_t i = 0; i < curves.size(); ++i)
        {
            bool same = std::abs(curves[i].levelDb - now.levelDb) < 0.05f;
            for (int b = 0; b < numBands && same; ++b)
                same = std::abs(curves[i].bandDb[(size_t)b] - now.bandDb[(size_t)b]) < 0.05f;
            if (same)
                return (int)i;
        }
        return -1;
    }

    // Sets the bands and level only (not on/off or Pre/Post), as one undo step.
    static void apply(juce::AudioProcessorValueTreeState& state, juce::UndoManager* undo, const Curve& c)
    {
        if (undo != nullptr)
            undo->beginNewTransaction("Load Orb curve");
        const auto set = [&](const juce::String& id, float v)
        {
            if (auto* p = state.getParameter(id))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost(p->convertTo0to1(v));
                p->endChangeGesture();
            }
        };
        for (int b = 0; b < numBands; ++b)
            set(bandID(b), c.bandDb[(size_t)b]);
        set(levelID(), c.levelDb);
        if (undo != nullptr)
            undo->beginNewTransaction();
    }

    // Saves the current curve as a user preset (in MAGE Orb's preset format).
    bool save(juce::AudioProcessorValueTreeState& state, const juce::String& rawName)
    {
        const auto name = juce::File::createLegalFileName(rawName.trim());
        if (name.isEmpty() || isFactory(name))
            return false;
        const auto c = current(state);
        juce::XmlElement xml("MAGEPreset");
        xml.setAttribute("version", 1);
        const auto add = [&](const juce::String& id, double v)
        {
            auto* e = xml.createNewChildElement("Param");
            e->setAttribute("id", id);
            e->setAttribute("value", v);
        };
        add(onID(), 1.0);
        for (int b = 0; b < numBands; ++b)
            add(bandID(b), c.bandDb[(size_t)b]);
        add(levelID(), c.levelDb);
        if (!folder().createDirectory() || !xml.writeTo(folder().getChildFile(name + ".magepreset")))
            return false;
        reload();
        return true;
    }

    bool remove(const juce::String& name)
    {
        if (isFactory(name))
            return false;
        const auto f = folder().getChildFile(name + ".magepreset");
        const bool ok = f.existsAsFile() && f.deleteFile();
        reload();
        return ok;
    }

private:
    std::vector<Curve> curves = factoryCurves();
};
} // namespace mage::orb
