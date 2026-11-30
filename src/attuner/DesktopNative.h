#pragma once
#include <JuceHeader.h>

// The bits of the desktop strip that JUCE has no cross-platform call for.
// Implemented for macOS in DesktopNative.mm; other platforms get no-ops for now.
namespace mage::attuner::native
{
// Let clicks pass straight through `window` to whatever is underneath.
void setIgnoresMouse(juce::Component& window, bool ignore);
// Float above other apps on every Space, including over full-screen apps.
void makeFloatingOnAllSpaces(juce::Component& window);
bool isAppActive();
// Hand focus back to the previously active app (usually the DAW).
void deactivateApp();

// System-wide shortcuts that work while another app has focus:
// Option+Shift+Cmd+T toggles desktop mode, Option+Shift+Cmd+C toggles click-through.
class HotKeys
{
public:
    HotKeys(std::function<void()> toggleMode, std::function<void()> toggleClickThrough);
    ~HotKeys();
    struct Impl;
private:
    std::unique_ptr<Impl> impl;
};

// Calls back whenever the app becomes the active app (Dock click, Cmd-Tab, ...).
class ActivationWatcher
{
public:
    explicit ActivationWatcher(std::function<void()> onActivate);
    ~ActivationWatcher();
    struct Impl;
private:
    std::unique_ptr<Impl> impl;
};
} // namespace mage::attuner::native
