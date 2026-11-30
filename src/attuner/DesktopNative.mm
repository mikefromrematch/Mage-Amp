// Apple's headers go first: JuceHeader.h pulls in `using namespace juce`, and
// juce::Point would then clash with Carbon's own Point type.
#import <Cocoa/Cocoa.h>
#import <Carbon/Carbon.h>
#include "DesktopNative.h"

namespace mage::attuner::native
{
namespace
{
    NSWindow* windowOf(juce::Component& c)
    {
        if (auto* peer = c.getPeer())
            if (auto* view = (NSView*)peer->getNativeHandle())
                return [view window];
        return nil;
    }
}

void setIgnoresMouse(juce::Component& window, bool ignore)
{
    if (auto* w = windowOf(window))
        [w setIgnoresMouseEvents:ignore ? YES : NO];
}

void makeFloatingOnAllSpaces(juce::Component& window)
{
    if (auto* w = windowOf(window))
    {
        [w setLevel:NSFloatingWindowLevel];
        [w setCollectionBehavior:NSWindowCollectionBehaviorCanJoinAllSpaces
                                 | NSWindowCollectionBehaviorFullScreenAuxiliary
                                 | NSWindowCollectionBehaviorStationary];
        [w setHidesOnDeactivate:NO];
    }
}

bool isAppActive() { return [NSApp isActive] == YES; }
void deactivateApp() { [NSApp deactivate]; }

// ---------------------------------------------------------------------------
struct HotKeys::Impl
{
    std::function<void()> toggleMode, toggleClickThrough;
    EventHandlerRef handler = nullptr;
    EventHotKeyRef modeKey = nullptr, throughKey = nullptr;

    static OSStatus onHotKey(EventHandlerCallRef, EventRef event, void* user)
    {
        EventHotKeyID id {};
        if (GetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID, nullptr, sizeof(id), nullptr, &id) != noErr)
            return eventNotHandledErr;
        auto* self = static_cast<Impl*>(user);
        if (id.signature != 'MAGE')
            return eventNotHandledErr;
        if (id.id == 1 && self->toggleMode)
            self->toggleMode();
        else if (id.id == 2 && self->toggleClickThrough)
            self->toggleClickThrough();
        return noErr;
    }
};

HotKeys::HotKeys(std::function<void()> mode, std::function<void()> through) : impl(std::make_unique<Impl>())
{
    impl->toggleMode = std::move(mode);
    impl->toggleClickThrough = std::move(through);
    const EventTypeSpec spec { kEventClassKeyboard, kEventHotKeyPressed };
    InstallApplicationEventHandler(&Impl::onHotKey, 1, &spec, impl.get(), &impl->handler);
    const UInt32 mods = cmdKey | optionKey | shiftKey;
    RegisterEventHotKey(kVK_ANSI_T, mods, EventHotKeyID { 'MAGE', 1 }, GetApplicationEventTarget(), 0, &impl->modeKey);
    RegisterEventHotKey(kVK_ANSI_C, mods, EventHotKeyID { 'MAGE', 2 }, GetApplicationEventTarget(), 0, &impl->throughKey);
}

HotKeys::~HotKeys()
{
    if (impl->modeKey != nullptr)    UnregisterEventHotKey(impl->modeKey);
    if (impl->throughKey != nullptr) UnregisterEventHotKey(impl->throughKey);
    if (impl->handler != nullptr)    RemoveEventHandler(impl->handler);
}

// ---------------------------------------------------------------------------
struct ActivationWatcher::Impl
{
    std::function<void()> callback;
    id token = nil;
};

ActivationWatcher::ActivationWatcher(std::function<void()> onActivate) : impl(std::make_unique<Impl>())
{
    impl->callback = std::move(onActivate);
    auto* raw = impl.get();
    impl->token = [[[NSNotificationCenter defaultCenter] addObserverForName:NSApplicationDidBecomeActiveNotification
                                                                     object:nil
                                                                      queue:[NSOperationQueue mainQueue]
                                                                 usingBlock:^(NSNotification*) { if (raw->callback) raw->callback(); }] retain];
}

ActivationWatcher::~ActivationWatcher()
{
    if (impl->token != nil)
    {
        [[NSNotificationCenter defaultCenter] removeObserver:impl->token];
        [impl->token release];
    }
}
} // namespace mage::attuner::native
