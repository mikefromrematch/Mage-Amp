#pragma once
#include <JuceHeader.h>

namespace mage
{
// Factory presets live in code; user presets are XML files in
// ~/Documents/MAGE/Presets (*.magepreset) so they're easy to back up or share.
class PresetManager
{
public:
    struct Factory { juce::String name; std::vector<std::pair<juce::String, float>> values; };

    // The amp's presets (folder ~/Documents/MAGE/Presets).
    PresetManager(juce::AudioProcessorValueTreeState& state, juce::UndoManager& undo);
    // Another plugin in the suite: its own factory list and preset folder under ~/Documents/MAGE.
    PresetManager(juce::AudioProcessorValueTreeState& state, juce::UndoManager& undo,
                  std::vector<Factory> factoryPresets, const juce::String& folderName);

    juce::StringArray getPresetNames() const;      // factory first, then user
    int getNumFactoryPresets() const;
    int getCurrentIndex() const;                   // -1 if the current name is unknown
    juce::String getCurrentName() const;
    bool isModified() const;                       // edited since the preset was loaded

    void loadPreset(int index);
    void loadNext()     { step(1); }
    void loadPrevious() { step(-1); }
    bool saveUserPreset(const juce::String& name);
    bool deleteUserPreset(const juce::String& name);
    bool isFactory(const juce::String& name) const;

    // Parameters that presets neither save nor change (e.g. the amp's transpose, which
    // works like the guitar's tuning and shouldn't jump when you switch presets).
    // Call right after construction, before anything is edited.
    void excludeFromPresets(const juce::String& paramID)
    {
        excluded.addIfNotAlreadyThere(paramID);
        loadedSnapshot = snapshot();
    }

    // A section of the plugin that user presets save but factory presets leave alone:
    // the parameters whose IDs start with `paramPrefix`, plus anything else it keeps
    // (saved as an XML child called `tag`). User presets saved before the section
    // existed don't change it either.
    struct ExtraState
    {
        juce::String paramPrefix, tag;
        std::function<std::unique_ptr<juce::XmlElement>()> save;
        std::function<void(const juce::XmlElement&)> load;
        std::function<juce::String()> snapshot;   // for the modified marker
    };
    void setExtraState(ExtraState e)
    {
        extra = std::move(e);
        loadedSnapshot = snapshot();
    }

    static juce::File getUserPresetFolder();       // the amp's folder; ~/Documents/MAGE is its parent
    juce::File getFolder() const;                  // this instance's preset folder

private:
    void step(int delta);
    void applyValues(const std::function<float(juce::RangedAudioParameter&)>& valueFor, bool includeExtra);
    bool isExtra(const juce::String& paramID) const
    {
        return extra.paramPrefix.isNotEmpty() && paramID.startsWith(extra.paramPrefix);
    }
    void setCurrentName(const juce::String& name);
    juce::Array<juce::File> getUserPresetFiles() const;
    juce::String snapshot() const;

    juce::AudioProcessorValueTreeState& state;
    juce::UndoManager& undoManager;
    std::vector<Factory> factory;
    juce::String folderName { "Presets" };
    juce::String loadedSnapshot;
    juce::StringArray excluded;
    ExtraState extra;
};
} // namespace mage
