#pragma once

#include <filesystem>
#include <mutex>
#include <string>

class Logger final {
public:
    explicit Logger(std::filesystem::path path) : path_(std::move(path)) {}
    void setEnabled(bool enabled) noexcept { enabled_ = enabled; }
    void write(const std::wstring& target, const std::wstring& action,
               const std::wstring& detail = L"");

private:
    std::filesystem::path path_;
    bool enabled_{false};
    std::mutex mutex_;
};
