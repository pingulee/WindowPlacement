#include "Config.h"

#include <windows.h>
#include <algorithm>
#include <cwctype>
#include <fstream>
#include <map>

namespace {
using SectionMap = std::map<std::wstring, std::map<std::wstring, std::wstring>>;

std::wstring trim(std::wstring value) {
    const auto notSpace = [](wchar_t c) { return !std::iswspace(c); };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), notSpace));
    value.erase(std::find_if(value.rbegin(), value.rend(), notSpace).base(), value.end());
    return value;
}

std::wstring lower(std::wstring value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    return value;
}

std::wstring stripExe(std::wstring value) {
    value = lower(std::move(value));
    if (value.size() > 4 && value.substr(value.size() - 4) == L".exe") value.resize(value.size() - 4);
    return value;
}

unsigned number(const std::map<std::wstring, std::wstring>& values, const wchar_t* key, unsigned fallback) {
    const auto it = values.find(lower(key));
    if (it == values.end()) return fallback;
    try { return static_cast<unsigned>(std::stoul(it->second)); } catch (...) { return fallback; }
}

bool boolean(const std::map<std::wstring, std::wstring>& values, const wchar_t* key, bool fallback) {
    const auto it = values.find(lower(key));
    if (it == values.end()) return fallback;
    const auto value = lower(it->second);
    return value == L"1" || value == L"true" || value == L"yes" ? true
         : value == L"0" || value == L"false" || value == L"no" ? false : fallback;
}
}

Config::Config(std::filesystem::path path) : path_(std::move(path)) {}

bool Config::load() {
    std::wifstream input(path_);
    if (!input) return false;
    SectionMap sections;
    std::wstring current, line;
    while (std::getline(input, line)) {
        line = trim(line);
        if (line.empty() || line[0] == L';' || line[0] == L'#') continue;
        if (line.front() == L'[' && line.back() == L']') {
            current = trim(line.substr(1, line.size() - 2));
            continue;
        }
        const auto equals = line.find(L'=');
        if (!current.empty() && equals != std::wstring::npos)
            sections[current][lower(trim(line.substr(0, equals)))] = trim(line.substr(equals + 1));
    }

    GeneralConfig nextGeneral;
    std::vector<TargetConfig> nextTargets;
    for (const auto& [name, values] : sections) {
        if (lower(name) == L"general") {
            nextGeneral.restoreDelayMs = number(values, L"RestoreDelay", 1200);
            nextGeneral.restoreRetryDelayMs = number(values, L"RestoreRetryDelay", 1200);
            nextGeneral.saveDelayMs = number(values, L"SaveDelay", 300);
            nextGeneral.pollingIntervalMs = std::max(250u, number(values, L"PollingInterval", 1000));
            nextGeneral.enableLogging = boolean(values, L"EnableLogging", false);
            continue;
        }
        const auto process = values.find(L"processname");
        if (process == values.end() || process->second.empty()) continue;
        TargetConfig target{name, boolean(values, L"Enabled", true), stripExe(process->second), L""};
        if (const auto title = values.find(L"windowtitle"); title != values.end()) target.windowTitle = title->second;
        nextTargets.push_back(std::move(target));
    }
    general_ = nextGeneral;
    targets_ = std::move(nextTargets);
    std::error_code ec;
    lastWrite_ = std::filesystem::last_write_time(path_, ec);
    return true;
}

bool Config::reloadIfChanged() {
    std::error_code ec;
    const auto changed = std::filesystem::last_write_time(path_, ec);
    return !ec && changed != lastWrite_ ? load() : false;
}

std::optional<TargetConfig> Config::match(const std::wstring& processName, const std::wstring& title) const {
    const auto executable = stripExe(processName);
    for (const auto& target : targets_) {
        if (!target.enabled || target.processName != executable) continue;
        if (!target.windowTitle.empty() && title.find(target.windowTitle) == std::wstring::npos) continue;
        return target;
    }
    return std::nullopt;
}
