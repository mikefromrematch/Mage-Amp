#pragma once
#include <JuceHeader.h>
#include "AttunerProcessor.h"
#include "ui/Widgets.h"
#include "attuner/AttunerPanel.h"

class DesktopController;



class AttunerEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AttunerEditor(AttunerAudioProcessor&);
    ~AttunerEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    AttunerAudioProcessor& processor;
    mage::ui::MageLookAndFeel lookAndFeel;
    attunerui::Panel panel;
    std::unique_ptr<DesktopController> desktop;   // standalone only
};
