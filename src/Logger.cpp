#include "Logger.h"

#include <chrono>
#include <fstream>
#include <iomanip>

void Logger::write(const std::wstring& target, const std::wstring& action,
                   const std::wstring& detail) {
    if (!enabled_) return;
    const auto now = std::chrono::system_clock::now();
    const auto time = std::chrono::system_clock::to_time_t(now);
    std::tm local{};
    localtime_s(&local, &time);
    std::lock_guard lock(mutex_);
    std::wofstream output(path_, std::ios::app);
    if (!output) return;
    output << std::put_time(&local, L"%Y-%m-%d %H:%M:%S") << L'\t'
           << target << L'\t' << action;
    if (!detail.empty()) output << L'\t' << detail;
    output << L'\n';
}
