#include "State.h"

#include <windows.h>
#include <array>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace {
std::optional<int> readInt(const std::filesystem::path& path, const std::wstring& section,
                           const wchar_t* key) {
    std::array<wchar_t, 64> value{};
    if (GetPrivateProfileStringW(section.c_str(), key, L"", value.data(),
                                 static_cast<DWORD>(value.size()), path.c_str()) == 0) return std::nullopt;
    try { return std::stoi(value.data()); } catch (...) { return std::nullopt; }
}

std::wstring timestamp() {
    const auto now = std::chrono::system_clock::now();
    const auto time = std::chrono::system_clock::to_time_t(now);
    std::tm local{};
    localtime_s(&local, &time);
    std::wostringstream out;
    out << std::put_time(&local, L"%Y-%m-%dT%H:%M:%S");
    return out.str();
}
}

StateStore::StateStore(std::filesystem::path path) : path_(std::move(path)) {}

std::optional<SavedPlacement> StateStore::load(const std::wstring& id) const {
    std::lock_guard lock(mutex_);
    const auto left = readInt(path_, id, L"Left");
    const auto top = readInt(path_, id, L"Top");
    const auto right = readInt(path_, id, L"Right");
    const auto bottom = readInt(path_, id, L"Bottom");
    if (!left || !top || !right || !bottom || *right <= *left || *bottom <= *top) return std::nullopt;
    const auto show = readInt(path_, id, L"ShowCmd");
    return SavedPlacement{{*left, *top, *right, *bottom}, show && *show == SW_SHOWMAXIMIZED};
}

bool StateStore::save(const std::wstring& id, const SavedPlacement& placement) {
    std::lock_guard lock(mutex_);
    const auto write = [&](const wchar_t* key, const std::wstring& value) {
        return WritePrivateProfileStringW(id.c_str(), key, value.c_str(), path_.c_str()) != FALSE;
    };
    bool ok = write(L"Left", std::to_wstring(placement.normalPosition.left));
    ok = write(L"Top", std::to_wstring(placement.normalPosition.top)) && ok;
    ok = write(L"Right", std::to_wstring(placement.normalPosition.right)) && ok;
    ok = write(L"Bottom", std::to_wstring(placement.normalPosition.bottom)) && ok;
    ok = write(L"ShowCmd", std::to_wstring(placement.maximized ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL)) && ok;
    ok = write(L"Saved", timestamp()) && ok;
    WritePrivateProfileStringW(nullptr, nullptr, nullptr, path_.c_str());
    return ok;
}
