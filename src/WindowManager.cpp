#include "WindowManager.h"

#include <algorithm>
#include <sstream>
#include <vector>

WindowManager::WindowManager(const std::filesystem::path& directory)
    : config_(directory / L"config.ini"), state_(directory / L"state.ini"),
      logger_(directory / L"log.txt") {}

WindowManager::~WindowManager() { stop(); }

bool WindowManager::start() {
    if (!config_.load()) return false;
    logger_.setEnabled(config_.general().enableLogging);
    worker_ = std::thread(&WindowManager::run, this);
    return true;
}

void WindowManager::stop() {
    {
        std::lock_guard lock(queueMutex_);
        if (stopping_) return;
        stopping_ = true;
    }
    wake_.notify_one();
    if (worker_.joinable()) worker_.join();
}

void WindowManager::onWinEvent(DWORD event, HWND window) {
    std::lock_guard lock(queueMutex_);
    if (stopping_) return;
    events_.push({event, window});
    wake_.notify_one();
}

void WindowManager::run() {
    auto nextScan = Clock::now();
    for (;;) {
        auto nextWake = nextScan;
        for (const auto& [window, due] : restoreDue_) nextWake = std::min(nextWake, due);
        for (const auto& [window, due] : restoreRetryDue_) nextWake = std::min(nextWake, due);
        for (const auto& [window, due] : saveDue_) nextWake = std::min(nextWake, due);
        std::vector<Event> pending;
        {
            std::unique_lock lock(queueMutex_);
            wake_.wait_until(lock, nextWake, [&] { return stopping_ || !events_.empty(); });
            if (stopping_) break;
            while (!events_.empty()) { pending.push_back(events_.front()); events_.pop(); }
        }
        for (const auto& event : pending) processEvent(event);

        auto now = Clock::now();
        if (now >= nextScan) {
            if (config_.reloadIfChanged()) {
                logger_.setEnabled(config_.general().enableLogging);
                logger_.write(L"General", L"ConfigReload");
                known_.clear();
            }
            scanWindows();
            nextScan = now + std::chrono::milliseconds(config_.general().pollingIntervalMs);
        }

        for (auto it = restoreDue_.begin(); it != restoreDue_.end();) {
            if (it->second > now) { ++it; continue; }
            if (const auto target = identify(it->first)) {
                restore(it->first, *target);
                if (config_.general().restoreRetryDelayMs > 0) {
                    restoreRetryDue_[it->first] = now +
                        std::chrono::milliseconds(config_.general().restoreRetryDelayMs);
                }
            }
            it = restoreDue_.erase(it);
        }
        for (auto it = restoreRetryDue_.begin(); it != restoreRetryDue_.end();) {
            if (it->second > now) { ++it; continue; }
            if (const auto target = identify(it->first)) restore(it->first, *target);
            it = restoreRetryDue_.erase(it);
        }
        for (auto it = saveDue_.begin(); it != saveDue_.end();) {
            if (it->second > now) { ++it; continue; }
            if (const auto target = identify(it->first)) save(it->first, *target);
            it = saveDue_.erase(it);
        }
        for (auto it = known_.begin(); it != known_.end();) {
            if (!IsWindow(*it)) it = known_.erase(it); else ++it;
        }
    }
    saveAll();
}

void WindowManager::processEvent(const Event& event) {
    if (event.type == EVENT_OBJECT_SHOW) {
        consider(event.window, true);
    } else if (known_.count(event.window) && !restoreDue_.count(event.window) &&
               !restoreRetryDue_.count(event.window) &&
               event.type == EVENT_OBJECT_LOCATIONCHANGE) {
        saveDue_[event.window] = Clock::now() + std::chrono::milliseconds(config_.general().saveDelayMs);
    } else if (event.type == EVENT_SYSTEM_MINIMIZEEND || event.type == EVENT_SYSTEM_FOREGROUND) {
        consider(event.window, false);
        if (known_.count(event.window) && !restoreDue_.count(event.window) &&
            !restoreRetryDue_.count(event.window))
            saveDue_[event.window] = Clock::now() + std::chrono::milliseconds(config_.general().saveDelayMs);
    }
}

void WindowManager::scanWindows() {
    EnumWindows([](HWND window, LPARAM context) -> BOOL {
        static_cast<WindowManager*>(reinterpret_cast<void*>(context))->consider(window, false);
        return TRUE;
    }, reinterpret_cast<LPARAM>(this));
}

void WindowManager::consider(HWND window, bool newlyShown) {
    if (!isTopLevelApplicationWindow(window) || !identify(window)) return;
    const bool firstSeen = known_.insert(window).second;
    if (firstSeen || newlyShown)
        restoreDue_[window] = Clock::now() + std::chrono::milliseconds(config_.general().restoreDelayMs);
}

std::optional<TargetConfig> WindowManager::identify(HWND window) const {
    if (!IsWindow(window)) return std::nullopt;
    return config_.match(processName(window), windowTitle(window));
}

void WindowManager::restore(HWND window, const TargetConfig& target) {
    const auto stored = state_.load(target.id);
    if (!stored || !IsWindow(window)) return;
    WINDOWPLACEMENT placement{};
    placement.length = sizeof(placement);
    if (!GetWindowPlacement(window, &placement)) return;
    placement.flags = 0;
    placement.rcNormalPosition = visibleOrPrimaryCentered(stored->normalPosition);
    placement.showCmd = stored->maximized ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
    if (!SetWindowPlacement(window, &placement)) return;

    const auto& requested = placement.rcNormalPosition;
    const LONG requestedWidth = requested.right - requested.left;
    const LONG requestedHeight = requested.bottom - requested.top;
    RECT actual{};
    if (!stored->maximized && GetWindowRect(window, &actual)) {
        const LONG actualWidth = actual.right - actual.left;
        const LONG actualHeight = actual.bottom - actual.top;
        if (actualWidth != requestedWidth || actualHeight != requestedHeight) {
            // Some custom-framed applications accept the placement position but ignore its size.
            SetWindowPos(window, nullptr, actual.left, actual.top, requestedWidth, requestedHeight,
                         SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOZORDER);
        }
    }
    if (!GetWindowRect(window, &actual)) actual = requested;
    logger_.write(target.id, L"Restore",
                  L"requested=" + std::to_wstring(requestedWidth) + L"x" +
                  std::to_wstring(requestedHeight) + L" actual=" +
                  std::to_wstring(actual.right - actual.left) + L"x" +
                  std::to_wstring(actual.bottom - actual.top));
}

void WindowManager::save(HWND window, const TargetConfig& target) {
    if (!IsWindow(window) || IsIconic(window)) return;
    RECT windowRect{};
    if (!GetWindowRect(window, &windowRect) || IsRectEmpty(&windowRect)) return;
    WINDOWPLACEMENT placement{};
    placement.length = sizeof(placement);
    if (!GetWindowPlacement(window, &placement)) return;
    if (placement.showCmd == SW_SHOWMINIMIZED || placement.showCmd == SW_MINIMIZE ||
        placement.showCmd == SW_SHOWMINNOACTIVE) return;
    SavedPlacement saved{placement.rcNormalPosition,
                         placement.showCmd == SW_SHOWMAXIMIZED || IsZoomed(window)};
    if (state_.save(target.id, saved)) {
        logger_.write(target.id, L"Save", L"(" + std::to_wstring(saved.normalPosition.left) + L"," +
                      std::to_wstring(saved.normalPosition.top) + L") " +
                      std::to_wstring(saved.normalPosition.right - saved.normalPosition.left) + L"x" +
                      std::to_wstring(saved.normalPosition.bottom - saved.normalPosition.top));
    }
}

void WindowManager::saveAll() {
    EnumWindows([](HWND window, LPARAM context) -> BOOL {
        auto* self = static_cast<WindowManager*>(reinterpret_cast<void*>(context));
        if (const auto target = self->identify(window)) self->save(window, *target);
        return TRUE;
    }, reinterpret_cast<LPARAM>(this));
}

bool WindowManager::isTopLevelApplicationWindow(HWND window) {
    if (!IsWindowVisible(window) || GetWindow(window, GW_OWNER) != nullptr) return false;
    const auto style = GetWindowLongPtrW(window, GWL_STYLE);
    const auto exStyle = GetWindowLongPtrW(window, GWL_EXSTYLE);
    return (style & WS_CHILD) == 0 && (exStyle & WS_EX_TOOLWINDOW) == 0;
}

std::wstring WindowManager::processName(HWND window) {
    DWORD processId = 0;
    GetWindowThreadProcessId(window, &processId);
    if (!processId) return {};
    const auto process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (!process) return {};
    std::vector<wchar_t> path(32768);
    DWORD size = static_cast<DWORD>(path.size());
    const bool ok = QueryFullProcessImageNameW(process, 0, path.data(), &size) != FALSE;
    CloseHandle(process);
    if (!ok) return {};
    const std::filesystem::path executable(std::wstring(path.data(), size));
    return executable.stem().wstring();
}

std::wstring WindowManager::windowTitle(HWND window) {
    const int length = GetWindowTextLengthW(window);
    if (length <= 0) return {};
    std::wstring title(static_cast<size_t>(length) + 1, L'\0');
    const int copied = GetWindowTextW(window, title.data(), static_cast<int>(title.size()));
    title.resize(std::max(0, copied));
    return title;
}

RECT WindowManager::visibleOrPrimaryCentered(const RECT& requested) {
    if (MonitorFromRect(&requested, MONITOR_DEFAULTTONULL)) return requested;
    POINT origin{0, 0};
    const auto monitor = MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!monitor || !GetMonitorInfoW(monitor, &info)) return requested;
    const LONG workWidth = info.rcWork.right - info.rcWork.left;
    const LONG workHeight = info.rcWork.bottom - info.rcWork.top;
    const LONG width = std::min(requested.right - requested.left, workWidth);
    const LONG height = std::min(requested.bottom - requested.top, workHeight);
    const LONG left = info.rcWork.left + (workWidth - width) / 2;
    const LONG top = info.rcWork.top + (workHeight - height) / 2;
    return {left, top, left + width, top + height};
}
