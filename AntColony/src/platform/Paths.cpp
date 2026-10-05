#include "platform/Paths.h"

#include <windows.h>
#include <shlobj.h>

namespace ant::paths {

namespace fs = std::filesystem;

static fs::path ensure(const fs::path& p) {
    std::error_code ec;
    fs::create_directories(p, ec);
    return p;
}

namespace {
fs::path g_override;
}

void setAppData(const fs::path& dir) { g_override = dir; }

fs::path appData() {
    if (!g_override.empty()) return ensure(g_override);
    static const fs::path dir = [] {
        PWSTR raw = nullptr;
        fs::path base;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, KF_FLAG_DEFAULT, nullptr, &raw))) base = raw;
        CoTaskMemFree(raw);
        if (base.empty()) base = fs::temp_directory_path();
        return ensure(base / L"AntColony");
    }();
    return dir;
}

fs::path logs() { return ensure(appData() / L"logs"); }

fs::path windowsFonts() {
    PWSTR raw = nullptr;
    fs::path p;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Fonts, KF_FLAG_DEFAULT, nullptr, &raw))) p = raw;
    CoTaskMemFree(raw);
    if (p.empty()) p = L"C:\\Windows\\Fonts";
    return p;
}

fs::path exeDir() {
    wchar_t buf[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return fs::path(std::wstring(buf, n)).parent_path();
}

} // namespace ant::paths
