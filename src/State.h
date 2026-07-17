#pragma once

#include <windows.h>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>

struct SavedPlacement {
    RECT normalPosition{};
    bool maximized{false};
};

class StateStore final {
public:
    explicit StateStore(std::filesystem::path path);
    std::optional<SavedPlacement> load(const std::wstring& id) const;
    bool save(const std::wstring& id, const SavedPlacement& placement);

private:
    std::filesystem::path path_;
    mutable std::mutex mutex_;
};
