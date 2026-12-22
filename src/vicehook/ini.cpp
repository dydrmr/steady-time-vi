// SPDX-License-Identifier: GPL-3.0-or-later
#include "ini.h"

#include <string>

#include "default_ini.h"
#include "vicehook_api.h"

namespace steadytime {
namespace {

constexpr wchar_t kSection[] = L"SteadyTime";

const std::wstring& iniPath() {
    static const std::wstring path = [] {
        wchar_t dll[2048] = {};
        const DWORD n = GetModuleFileNameW(vh.module, dll, 2048);
        std::wstring p(dll, n);
        return p.substr(0, p.find_last_of(L"\\/") + 1) + L"SteadyTime.ini";
    }();
    return path;
}

void writeDefaults(DWORD mode) {
    HANDLE file = CreateFileW(iniPath().c_str(), GENERIC_WRITE, 0, nullptr, mode, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;  // CREATE_NEW: there already
    DWORD written = 0;
    WriteFile(file, kDefaultIni, sizeof kDefaultIni - 1, &written, nullptr);
    CloseHandle(file);
}

int readInt(const wchar_t* key, int fallback) {
    return static_cast<int>(GetPrivateProfileIntW(kSection, key, fallback, iniPath().c_str()));
}

bool readText(const wchar_t* key, std::string& out) {
    wchar_t text[64] = {};
    GetPrivateProfileStringW(kSection, key, L"\x1", text, 64, iniPath().c_str());
    if (text[0] == L'\x1') return false;
    out.clear();
    for (const wchar_t* c = text; *c; c++) out += *c < 128 ? static_cast<char>(*c) : '?';
    return true;
}

float readSeconds(const wchar_t* key) {
    std::string text;
    float value = 0.0f;
    return readText(key, text) && parseSeconds(text, value) ? cleanSeconds(value) : kDefaultSeconds;
}

bool writeText(const wchar_t* key, const std::string& value) {
    return WritePrivateProfileStringW(kSection, key, std::wstring(value.begin(), value.end()).c_str(), iniPath().c_str());
}

}  // namespace

Settings loadSettings(bool& replaced) {
    writeDefaults(CREATE_NEW);
    const Settings defaults;
    // Before 2.0 the lengths were percentages: the file is written again, keeping what still means the same.
    std::string text;
    replaced = !readText(L"DaySecondsPerMinute", text);
    if (replaced) {
        const int enabled = readInt(L"Enabled", defaults.enabled), debug = readInt(L"Debug", defaults.debug);
        writeDefaults(CREATE_ALWAYS);
        writeText(L"Enabled", std::to_string(enabled != 0));
        writeText(L"Debug", std::to_string(debug != 0));
    }
    Settings s;
    s.enabled = readInt(L"Enabled", defaults.enabled) != 0;
    s.daySeconds = readSeconds(L"DaySecondsPerMinute");
    s.nightSeconds = readSeconds(L"NightSecondsPerMinute");
    s.debug = readInt(L"Debug", defaults.debug) != 0;
    return s;
}

bool saveSettings(const Settings& s) {
    const bool enabled = writeText(L"Enabled", std::to_string(s.enabled));
    const bool day = writeText(L"DaySecondsPerMinute", secondsText(s.daySeconds));
    const bool night = writeText(L"NightSecondsPerMinute", secondsText(s.nightSeconds));
    return enabled && day && night;
}

}  // namespace steadytime
