#pragma once

#include "Config.h"
#include "Logger.h"
#include "State.h"

#include <windows.h>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <mutex>
#include <optional>
#include <queue>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>

class WindowManager final {
public:
    explicit WindowManager(const std::filesystem::path& directory);
    ~WindowManager();
    WindowManager(const WindowManager&) = delete;
    WindowManager& operator=(const WindowManager&) = delete;
    bool start();
    void stop();
    void onWinEvent(DWORD event, HWND window);

private:
    struct Event { DWORD type; HWND window; };
    using Clock = std::chrono::steady_clock;

    void run();
    void processEvent(const Event& event);
    void scanWindows();
    void consider(HWND window, bool newlyShown);
    std::optional<TargetConfig> identify(HWND window) const;
    void restore(HWND window, const TargetConfig& target);
    void save(HWND window, const TargetConfig& target);
    void saveAll();
    static bool isTopLevelApplicationWindow(HWND window);
    static std::wstring processName(HWND window);
    static std::wstring windowTitle(HWND window);
    static RECT visibleOrPrimaryCentered(const RECT& requested);

    Config config_;
    StateStore state_;
    Logger logger_;
    std::thread worker_;
    std::mutex queueMutex_;
    std::condition_variable wake_;
    std::queue<Event> events_;
    bool stopping_{false};
    std::unordered_map<HWND, Clock::time_point> restoreDue_;
    std::unordered_map<HWND, Clock::time_point> restoreRetryDue_;
    std::unordered_map<HWND, Clock::time_point> saveDue_;
    std::unordered_set<HWND> known_;
};
