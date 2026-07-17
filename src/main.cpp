#include "WinEventHook.h"
#include "WindowManager.h"

#include <windows.h>
#include <filesystem>
#include <string>

namespace {
WindowManager* manager = nullptr;

LRESULT CALLBACK windowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_QUERYENDSESSION) return TRUE;
    if (message == WM_ENDSESSION && wParam) { if (manager) manager->stop(); PostQuitMessage(0); return 0; }
    if (message == WM_CLOSE || message == WM_DESTROY) { if (manager) manager->stop(); PostQuitMessage(0); return 0; }
    return DefWindowProcW(window, message, wParam, lParam);
}

std::filesystem::path executableDirectory() {
    std::wstring path(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    path.resize(length);
    return std::filesystem::path(path).parent_path();
}

bool updateStartup(bool install) {
    HKEY key{};
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                        0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return false;
    LONG result;
    if (install) {
        std::wstring path(32768, L'\0');
        path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
        path = L"\"" + path + L"\"";
        result = RegSetValueExW(key, L"WindowPlacement", 0, REG_SZ,
            reinterpret_cast<const BYTE*>(path.c_str()), static_cast<DWORD>((path.size() + 1) * sizeof(wchar_t)));
    } else {
        result = RegDeleteValueW(key, L"WindowPlacement");
        if (result == ERROR_FILE_NOT_FOUND) result = ERROR_SUCCESS;
    }
    RegCloseKey(key);
    return result == ERROR_SUCCESS;
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR commandLine, int) {
    const std::wstring command = commandLine ? commandLine : L"";
    if (command == L"--install-startup") return updateStartup(true) ? 0 : 1;
    if (command == L"--remove-startup") return updateStartup(false) ? 0 : 1;

    const HANDLE singleInstance = CreateMutexW(nullptr, TRUE, L"Local\\WindowPlacement.SingleInstance");
    if (!singleInstance || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (singleInstance) CloseHandle(singleInstance);
        return 0;
    }

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WindowManager windowManager(executableDirectory());
    manager = &windowManager;
    if (!windowManager.start()) { manager = nullptr; CloseHandle(singleInstance); return 2; }
    WinEventHook hook([&](DWORD event, HWND window) { windowManager.onWinEvent(event, window); });
    if (!hook.install()) { windowManager.stop(); manager = nullptr; CloseHandle(singleInstance); return 3; }

    const wchar_t className[] = L"WindowPlacement.MessageWindow";
    WNDCLASSW wc{};
    wc.lpfnWndProc = windowProcedure;
    wc.hInstance = instance;
    wc.lpszClassName = className;
    RegisterClassW(&wc);
    const HWND messageWindow = CreateWindowExW(0, className, L"WindowPlacement", 0,
        0, 0, 0, 0, HWND_MESSAGE, nullptr, instance, nullptr);
    if (!messageWindow) { windowManager.stop(); manager = nullptr; CloseHandle(singleInstance); return 4; }

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    windowManager.stop();
    manager = nullptr;
    CloseHandle(singleInstance);
    return 0;
}
