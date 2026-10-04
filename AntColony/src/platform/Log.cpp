#include "platform/Log.h"

#include <chrono>
#include <fstream>
#include <mutex>

#include "platform/Paths.h"

namespace ant::log {

static std::mutex g_mu;
static std::ofstream g_out;

void open() {
    std::lock_guard lk(g_mu);
    if (g_out.is_open()) return;
    g_out.open(paths::logs() / L"last.log", std::ios::out | std::ios::trunc);
}

void write(const std::string& line) {
    std::lock_guard lk(g_mu);
    if (!g_out.is_open()) return;
    const auto now = std::chrono::floor<std::chrono::milliseconds>(std::chrono::system_clock::now());
    g_out << std::format("{:%H:%M:%S} ", now) << line << '\n';
    g_out.flush();
}

} // namespace ant::log
