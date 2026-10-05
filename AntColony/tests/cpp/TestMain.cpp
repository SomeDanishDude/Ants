// AntTests.exe — runs headless tests. Usage:
//   AntTests                 run everything
//   AntTests golden core     run only the listed groups
//   AntTests physics.lightning_strike   run single tests (group.name)
// Exit code 0 = all passed, 1 = failures.
#include "Test.h"

#include <chrono>
#include <fstream>
#include <iostream>
#include <set>

#include <windows.h>

namespace test {

std::vector<Case>& registry() { static std::vector<Case> r; return r; }

static int g_fails = 0;
static int g_caseFails = 0;

void fail(const char* file, int line, const std::string& msg) {
    g_fails++; g_caseFails++;
    const std::string f = std::filesystem::path(file).filename().string();
    std::printf("    FAIL %s:%d  %s\n", f.c_str(), line, msg.c_str());
}

void note(const std::string& msg) { std::printf("    .. %s\n", msg.c_str()); }

std::filesystem::path testsDir() {
    wchar_t buf[MAX_PATH];
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::filesystem::path p = std::filesystem::path(buf).parent_path();
    for (int i = 0; i < 6; i++) {
        if (std::filesystem::exists(p / "tests" / "golden")) return p / "tests";
        p = p.parent_path();
    }
    return std::filesystem::current_path() / "tests";
}

nlohmann::json loadJson(const std::filesystem::path& p) {
    std::ifstream f(p);
    if (!f) { std::printf("    cannot open %s\n", p.string().c_str()); return nlohmann::json(); }
    return nlohmann::json::parse(f);
}

} // namespace test

int main(int argc, char** argv) {
    SetConsoleOutputCP(CP_UTF8);
    std::set<std::string> groups;
    for (int i = 1; i < argc; i++) groups.insert(argv[i]);
    int ran = 0, failedCases = 0;
    const auto t0 = std::chrono::steady_clock::now();
    for (auto& c : test::registry()) {
        if (!groups.empty() && !groups.count(c.group) && !groups.count(c.group + "." + c.name)) continue;
        if (groups.empty() && c.group[0] == '_') continue;   // "_groups" (tools like the sampler) run only when named
        std::printf("[%s] %s\n", c.group.c_str(), c.name.c_str());
        std::fflush(stdout);
        test::g_caseFails = 0;
        const auto s = std::chrono::steady_clock::now();
        try {
            c.fn();
        } catch (const std::exception& e) {
            test::fail(__FILE__, __LINE__, std::string("exception: ") + e.what());
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - s).count();
        std::printf("    %s (%.0f ms)\n", test::g_caseFails ? "FAILED" : "ok", ms);
        ran++;
        if (test::g_caseFails) failedCases++;
    }
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("\n%d test(s), %d failed, %d check failure(s), %.1f s\n", ran, failedCases, test::g_fails, secs);
    return test::g_fails ? 1 : 0;
}
