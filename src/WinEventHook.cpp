#include "WinEventHook.h"

#include <iterator>

WinEventHook* WinEventHook::instance_ = nullptr;

WinEventHook::WinEventHook(Callback callback) : callback_(std::move(callback)) {}

WinEventHook::~WinEventHook() {
    for (const auto hook : hooks_) UnhookWinEvent(hook);
    if (instance_ == this) instance_ = nullptr;
}

bool WinEventHook::install() {
    if (instance_) return false;
    instance_ = this;
    constexpr DWORD flags = WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS;
    const DWORD events[] = {EVENT_OBJECT_SHOW, EVENT_OBJECT_LOCATIONCHANGE,
                            EVENT_SYSTEM_MINIMIZEEND, EVENT_SYSTEM_FOREGROUND};
    for (const auto event : events) {
        const auto hook = SetWinEventHook(event, event, nullptr, dispatch, 0, 0, flags);
        if (hook) hooks_.push_back(hook);
    }
    if (hooks_.size() != std::size(events)) {
        for (const auto hook : hooks_) UnhookWinEvent(hook);
        hooks_.clear();
        instance_ = nullptr;
        return false;
    }
    return true;
}

void CALLBACK WinEventHook::dispatch(HWINEVENTHOOK, DWORD event, HWND window,
                                     LONG objectId, LONG childId, DWORD, DWORD) {
    if (!instance_ || !window || objectId != OBJID_WINDOW || childId != CHILDID_SELF) return;
    instance_->callback_(event, window);
}
