#pragma once

#include <windows.h>
#include <functional>
#include <vector>

class WinEventHook final {
public:
    using Callback = std::function<void(DWORD, HWND)>;
    explicit WinEventHook(Callback callback);
    ~WinEventHook();
    WinEventHook(const WinEventHook&) = delete;
    WinEventHook& operator=(const WinEventHook&) = delete;
    bool install();

private:
    static void CALLBACK dispatch(HWINEVENTHOOK, DWORD event, HWND window,
                                  LONG objectId, LONG childId, DWORD, DWORD);
    static WinEventHook* instance_;
    Callback callback_;
    std::vector<HWINEVENTHOOK> hooks_;
};
