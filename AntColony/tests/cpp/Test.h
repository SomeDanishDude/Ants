#pragma once
// Minimal test framework for AntTests.exe (console): TEST(group, name) + CHECK macros.
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace test {

struct Case { std::string group, name; std::function<void()> fn; };
std::vector<Case>& registry();
struct Reg { Reg(const char* g, const char* n, std::function<void()> f) { registry().push_back({g, n, std::move(f)}); } };

void fail(const char* file, int line, const std::string& msg);
void note(const std::string& msg);   // informational line under the current test

// Locates AntColony/tests (walking up from the executable's folder).
std::filesystem::path testsDir();
nlohmann::json loadJson(const std::filesystem::path& p);

inline std::string hex8(uint32_t v) { char b[16]; std::snprintf(b, sizeof b, "%08x", v); return b; }

} // namespace test

#define TEST(group, name)                                                   \
    static void group##_##name();                                           \
    static test::Reg reg_##group##_##name(#group, #name, group##_##name);   \
    static void group##_##name()

#define CHECK(cond) do { if (!(cond)) test::fail(__FILE__, __LINE__, "CHECK(" #cond ")"); } while (0)

#define CHECK_EQ(a, b) do {                                                              \
        const auto _va = (a); const auto _vb = (b);                                      \
        if (!(_va == _vb)) {                                                             \
            std::ostringstream _os; _os << #a " == " #b "  (" << _va << " vs " << _vb << ")"; \
            test::fail(__FILE__, __LINE__, _os.str());                                   \
        }                                                                                \
    } while (0)
