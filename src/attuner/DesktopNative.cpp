// Non-Mac fallback for DesktopNative.h: the strip still floats on top (JUCE does that),
// but click-through and the global shortcuts aren't implemented on these platforms yet.
#include "DesktopNative.h"

#if !JUCE_MAC
namespace mage::attuner::native
{
void setIgnoresMouse(juce::Component&, bool) {}
void makeFloatingOnAllSpaces(juce::Component&) {}
bool isAppActive() { return true; }
void deactivateApp() {}

struct HotKeys::Impl {};
HotKeys::HotKeys(std::function<void()>, std::function<void()>) {}
HotKeys::~HotKeys() = default;

struct ActivationWatcher::Impl {};
ActivationWatcher::ActivationWatcher(std::function<void()>) {}
ActivationWatcher::~ActivationWatcher() = default;
} // namespace mage::attuner::native
#endif
