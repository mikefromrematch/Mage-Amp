#include "PresetManager.h"

namespace mage
{
namespace
{
    const juce::Identifier presetNameId { "presetName" };
    const juce::String presetExtension { ".magepreset" };
}

namespace
{
    // Voiced for the circuit-model amps (dsp/TubeAmp.h): each keeps the gain, tone balance
    // and loudness it had on the original amps, measured on guitar DIs. Thistle Breakup
    // breaks up properly now, as its name promised.
    std::vector<PresetManager::Factory> ampFactoryPresets()
    {
        return {
        { "Arcane Rhythm", { { "gain", 3.9f }, { "bass", 5.5f }, { "mid", 4.2f }, { "treble", 5.6f },
                             { "presence", 5.2f }, { "depth", 6.0f }, { "master", 5.5f }, { "gate", -50.0f },
                             { "driveEnabled", 1.0f }, { "drive", 1.0f }, { "driveTone", 6.0f },
                             { "driveLevel", 7.0f }, { "lowCut", 85.0f }, { "highCut", 9000.0f }, { "output", 7.8f } } },
        { "Glass Spell", { { "gain", 1.9f }, { "bass", 5.8f }, { "treble", 6.2f }, { "presence", 5.5f },
                           { "depth", 4.5f }, { "master", 4.0f }, { "gateEnabled", 0.0f },
                           { "delayEnabled", 1.0f }, { "delayTime", 420.0f }, { "delayFeedback", 0.35f },
                           { "delayMix", 0.25f }, { "reverbEnabled", 1.0f }, { "reverbMix", 0.3f },
                           { "reverbSize", 0.7f }, { "reverbDecay", 0.7f }, { "output", 5.8f }, { "mid", 4.7f } } },
        { "Crunch Sigil", { { "gain", 3.2f }, { "mid", 6.7f }, { "treble", 5.6f }, { "presence", 5.5f },
                            { "depth", 4.5f }, { "master", 5.0f }, { "gate", -65.0f },
                            { "reverbEnabled", 1.0f }, { "reverbMix", 0.15f }, { "output", 7.5f } } },
        { "Leviathan Lead", { { "gain", 5.7f }, { "mid", 6.8f }, { "treble", 5.1f }, { "presence", 5.5f },
                              { "driveEnabled", 1.0f }, { "drive", 2.0f }, { "driveLevel", 5.0f },
                              { "delayEnabled", 1.0f }, { "delaySync", 1.0f }, { "delayDivision", 3.0f },
                              { "delayFeedback", 0.3f }, { "delayMix", 0.2f }, { "reverbEnabled", 1.0f },
                              { "reverbMix", 0.2f }, { "gate", -60.0f }, { "output", 8.4f } } },
        { "Abyss Drop", { { "gain", 4.7f }, { "bass", 5.6f }, { "mid", 3.8f }, { "treble", 6.2f },
                          { "depth", 6.5f }, { "gate", -45.0f },
                          { "gateDecay", 40.0f }, { "lowCut", 60.0f }, { "output", 7.4f } } },

        // ---- Fae clean channel ----
        { "Moonlit Glass", { { "ampChannel", 1.0f }, { "gain", 2.5f }, { "bass", 5.0f }, { "mid", 5.1f },
                             { "treble", 5.9f }, { "presence", 6.0f }, { "master", 5.0f }, { "gateEnabled", 0.0f },
                             { "shimmerEnabled", 1.0f }, { "shimmerMix", 0.25f }, { "shimmerDecay", 0.55f },
                             { "shimmerAmount", 0.4f }, { "reverbEnabled", 1.0f }, { "reverbMix", 0.25f },
                             { "reverbSize", 0.65f }, { "output", 8.7f } } },
        { "Faerie Choir", { { "ampChannel", 1.0f }, { "gain", 2.4f }, { "treble", 6.2f }, { "presence", 6.0f },
                            { "gateEnabled", 0.0f }, { "shimmerEnabled", 1.0f }, { "shimmerMix", 0.55f },
                            { "shimmerDecay", 0.85f }, { "shimmerAmount", 0.75f }, { "shimmerTone", 0.7f },
                            { "delayEnabled", 1.0f }, { "delaySync", 1.0f }, { "delayDivision", 3.0f },
                            { "delayFeedback", 0.35f }, { "delayMix", 0.2f }, { "output", 8.8f }, { "bass", 5.2f } } },
        { "Will-o'-Wisp", { { "ampChannel", 1.0f }, { "gain", 2.9f }, { "bass", 4.4f }, { "mid", 5.7f },
                            { "treble", 5.6f }, { "gateEnabled", 0.0f }, { "delayEnabled", 1.0f },
                            { "delayTime", 520.0f }, { "delayFeedback", 0.45f }, { "delayMix", 0.3f },
                            { "reverbEnabled", 1.0f }, { "reverbMix", 0.35f }, { "reverbSize", 0.8f },
                            { "reverbDecay", 0.8f },
                            { "output", 8.8f } } },
        { "Thistle Breakup", { { "ampChannel", 1.0f }, { "gain", 6.5f }, { "bass", 4.8f }, { "mid", 6.5f },
                               { "treble", 5.1f }, { "presence", 5.5f }, { "master", 7.5f }, { "gate", -70.0f },
                               { "reverbEnabled", 1.0f }, { "reverbMix", 0.15f }, { "output", 7.5f } } },
        { "Frozen Grove", { { "ampChannel", 1.0f }, { "gain", 2.8f }, { "treble", 5.4f }, { "gateEnabled", 0.0f },
                            { "shimmerEnabled", 1.0f }, { "shimmerFifth", 1.0f }, { "shimmerMix", 0.4f },
                            { "shimmerDecay", 0.75f }, { "shimmerAmount", 0.6f }, { "chorusEnabled", 1.0f },
                            { "chorusRate", 0.4f }, { "chorusDepth", 0.6f }, { "chorusMix", 0.4f }, { "output", 9.1f } } },
    };
    }
}

PresetManager::PresetManager(juce::AudioProcessorValueTreeState& s, juce::UndoManager& undo)
    : PresetManager(s, undo, ampFactoryPresets(), "Presets")
{
}

PresetManager::PresetManager(juce::AudioProcessorValueTreeState& s, juce::UndoManager& undo,
                             std::vector<Factory> factoryPresets, const juce::String& folder)
    : state(s), undoManager(undo), factory(std::move(factoryPresets)), folderName(folder)
{
    // A fresh instance starts on the first factory preset (the host restores its
    // own saved state afterwards, if it has one).
    if (!state.state.hasProperty(presetNameId))
        loadPreset(0);
    loadedSnapshot = snapshot();
}

juce::File PresetManager::getUserPresetFolder()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("MAGE").getChildFile("Presets");
}

juce::File PresetManager::getFolder() const
{
    return getUserPresetFolder().getParentDirectory().getChildFile(folderName);
}

juce::Array<juce::File> PresetManager::getUserPresetFiles() const
{
    auto files = getFolder().findChildFiles(juce::File::findFiles, false, "*" + presetExtension);
    files.sort();
    return files;
}

juce::StringArray PresetManager::getPresetNames() const
{
    juce::StringArray names;
    for (const auto& f : factory)
        names.add(f.name);
    for (const auto& file : getUserPresetFiles())
        names.addIfNotAlreadyThere(file.getFileNameWithoutExtension());
    return names;
}

int PresetManager::getNumFactoryPresets() const { return static_cast<int>(factory.size()); }

bool PresetManager::isFactory(const juce::String& name) const
{
    for (const auto& f : factory)
        if (f.name == name)
            return true;
    return false;
}

juce::String PresetManager::getCurrentName() const { return state.state.getProperty(presetNameId).toString(); }

int PresetManager::getCurrentIndex() const { return getPresetNames().indexOf(getCurrentName()); }

void PresetManager::setCurrentName(const juce::String& name)
{
    state.state.setProperty(presetNameId, name, nullptr);
}

juce::String PresetManager::snapshot() const
{
    juce::String s;
    for (auto* param : state.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(param))
            if (!excluded.contains(ranged->paramID))
                s << ranged->paramID << '=' << juce::String(ranged->getValue(), 4) << ';';
    if (extra.snapshot)
        s << extra.snapshot();
    return s;
}

bool PresetManager::isModified() const { return snapshot() != loadedSnapshot; }

void PresetManager::applyValues(const std::function<float(juce::RangedAudioParameter&)>& valueFor, bool includeExtra)
{
    undoManager.beginNewTransaction("Load preset");
    for (auto* param : state.processor.getParameters())
    {
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(param))
        {
            if (excluded.contains(ranged->paramID) || (!includeExtra && isExtra(ranged->paramID)))
                continue;
            const float normalised = ranged->convertTo0to1(valueFor(*ranged));
            ranged->beginChangeGesture();
            ranged->setValueNotifyingHost(normalised);
            ranged->endChangeGesture();
        }
    }
    undoManager.beginNewTransaction();
}

void PresetManager::loadPreset(int index)
{
    const auto names = getPresetNames();
    if (!juce::isPositiveAndBelow(index, names.size()))
        return;

    if (index < getNumFactoryPresets())
    {
        const auto& preset = factory[static_cast<size_t>(index)];
        applyValues([&preset](juce::RangedAudioParameter& param)
        {
            for (const auto& [id, value] : preset.values)
                if (id == param.paramID)
                    return value;
            return param.convertFrom0to1(param.getDefaultValue());
        }, false);
    }
    else
    {
        const auto file = getFolder().getChildFile(names[index] + presetExtension);
        const auto xml = juce::XmlDocument::parse(file);
        if (xml == nullptr || !xml->hasTagName("MAGEPreset"))
            return;
        auto* extraXml = extra.tag.isNotEmpty() ? xml->getChildByName(extra.tag) : nullptr;
        applyValues([&xml](juce::RangedAudioParameter& param)
        {
            if (auto* e = xml->getChildByAttribute("id", param.paramID))
                return static_cast<float>(e->getDoubleAttribute("value"));
            return param.convertFrom0to1(param.getDefaultValue());
        }, extraXml != nullptr);
        if (extraXml != nullptr && extra.load)
            extra.load(*extraXml);
    }

    setCurrentName(names[index]);
    loadedSnapshot = snapshot();
}

void PresetManager::step(int delta)
{
    const auto count = getPresetNames().size();
    if (count == 0)
        return;
    const int current = juce::jmax(0, getCurrentIndex());
    loadPreset((current + delta + count) % count);
}

bool PresetManager::saveUserPreset(const juce::String& rawName)
{
    const auto name = juce::File::createLegalFileName(rawName.trim());
    if (name.isEmpty() || isFactory(name))
        return false;

    juce::XmlElement xml("MAGEPreset");
    xml.setAttribute("version", 1);
    for (auto* param : state.processor.getParameters())
    {
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(param))
        {
            if (excluded.contains(ranged->paramID))
                continue;
            auto* e = xml.createNewChildElement("Param");
            e->setAttribute("id", ranged->paramID);
            e->setAttribute("value", ranged->convertFrom0to1(ranged->getValue()));
        }
    }

    if (extra.save && extra.tag.isNotEmpty())
        if (auto e = extra.save())
        {
            e->setTagName(extra.tag);
            xml.addChildElement(e.release());
        }

    const auto folder = getFolder();
    if (!folder.createDirectory())
        return false;
    if (!xml.writeTo(folder.getChildFile(name + presetExtension)))
        return false;

    setCurrentName(name);
    loadedSnapshot = snapshot();
    return true;
}

bool PresetManager::deleteUserPreset(const juce::String& name)
{
    if (isFactory(name))
        return false;
    const auto file = getFolder().getChildFile(name + presetExtension);
    const bool ok = file.existsAsFile() && file.deleteFile();
    if (ok && getCurrentName() == name)
        loadPreset(0);
    return ok;
}
} // namespace mage
