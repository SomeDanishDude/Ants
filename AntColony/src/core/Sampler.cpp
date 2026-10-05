#include "core/Sampler.h"

#include <algorithm>
#include <format>
#include <map>

#include <windows.h>
#include <dbghelp.h>

namespace ant {

void Sampler::start() {
    HANDLE h = nullptr;
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &h, 0, FALSE, DUPLICATE_SAME_ACCESS);
    target_ = h;
    stop_ = false;
    hits_.clear();
    thread_ = std::thread([this] {
        LARGE_INTEGER f, a, b;
        QueryPerformanceFrequency(&f);
        while (!stop_) {
            HANDLE t = static_cast<HANDLE>(target_);
            if (SuspendThread(t) != DWORD(-1)) {
                CONTEXT c{};
                c.ContextFlags = CONTEXT_CONTROL;
                const bool ok = GetThreadContext(t, &c) != 0;
                ResumeThread(t);
                // record only after resuming: the paused thread may hold the heap lock
                if (ok) hits_[c.Rip]++;
            }
            // about 5000 samples per second
            QueryPerformanceCounter(&a);
            do { QueryPerformanceCounter(&b); YieldProcessor(); } while ((b.QuadPart - a.QuadPart) * 5000 < f.QuadPart && !stop_);
        }
    });
}

void Sampler::stop() {
    stop_ = true;
    if (thread_.joinable()) thread_.join();
    if (target_) CloseHandle(static_cast<HANDLE>(target_));
    target_ = nullptr;
}

std::vector<std::string> Sampler::report(int topFunctions, int topLines) const {
    HANDLE proc = GetCurrentProcess();
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(proc, nullptr, TRUE);
    std::map<std::string, int> lines, funcs;
    int total = 0;
    for (const auto& [addr, n] : hits_) {
        total += n;
        alignas(SYMBOL_INFO) char buf[sizeof(SYMBOL_INFO) + 256] = {};
        auto* sym = reinterpret_cast<SYMBOL_INFO*>(buf);
        sym->SizeOfStruct = sizeof(SYMBOL_INFO);
        sym->MaxNameLen = 255;
        DWORD64 d64 = 0;
        const std::string fn = SymFromAddr(proc, addr, &d64, sym) ? sym->Name : "?";
        funcs[fn] += n;
        IMAGEHLP_LINE64 ln{};
        ln.SizeOfStruct = sizeof(ln);
        DWORD d = 0;
        if (SymGetLineFromAddr64(proc, addr, &d, &ln)) {
            std::string file = ln.FileName;
            file = file.substr(file.find_last_of("\\/") + 1);
            lines[std::format("{}:{} ({})", file, ln.LineNumber, fn)] += n;
        } else {
            lines["? (" + fn + ")"] += n;
        }
    }
    SymCleanup(proc);
    std::vector<std::string> out;
    auto top = [&](const std::map<std::string, int>& m, int k, const char* title) {
        std::vector<std::pair<int, std::string>> v;
        for (const auto& [s, n] : m) v.push_back({n, s});
        std::sort(v.rbegin(), v.rend());
        out.push_back(std::format("{} ({} samples):", title, total));
        for (int i = 0; i < k && i < int(v.size()); i++)
            out.push_back(std::format("  {:5.1f}%  {}", 100.0 * v[size_t(i)].first / std::max(1, total), v[size_t(i)].second));
    };
    top(funcs, topFunctions, "functions");
    top(lines, topLines, "lines");
    return out;
}

} // namespace ant
