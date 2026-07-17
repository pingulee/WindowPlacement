#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

struct GeneralConfig {
    unsigned restoreDelayMs{1200};
    unsigned restoreRetryDelayMs{1200};
    unsigned saveDelayMs{300};
    unsigned pollingIntervalMs{1000};
    bool enableLogging{false};
};

struct TargetConfig {
    std::wstring id;
    bool enabled{true};
    std::wstring processName;
    std::wstring windowTitle;
};

class Config final {
public:
    explicit Config(std::filesystem::path path);
    bool reloadIfChanged();
    bool load();
    const GeneralConfig& general() const noexcept { return general_; }
    const std::vector<TargetConfig>& targets() const noexcept { return targets_; }
    std::optional<TargetConfig> match(const std::wstring& processName,
                                      const std::wstring& title) const;

private:
    std::filesystem::path path_;
    std::filesystem::file_time_type lastWrite_{};
    GeneralConfig general_;
    std::vector<TargetConfig> targets_;
};
