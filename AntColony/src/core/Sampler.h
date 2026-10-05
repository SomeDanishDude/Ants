#pragma once
// A tiny sampling profiler for benchmarks (no admin rights or external tools needed): a helper
// thread repeatedly pauses the calling thread, records where it is, and the report maps the
// addresses to functions and source lines through the PDB. Windows only; links dbghelp.lib.
#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace ant {

class Sampler {
public:
    void start();                       // samples the thread that calls start()
    void stop();
    // "functions" and "lines" sections, the top N of each with their share of the samples.
    std::vector<std::string> report(int topFunctions, int topLines) const;

private:
    void* target_ = nullptr;
    std::thread thread_;
    std::atomic<bool> stop_{false};
    std::unordered_map<uint64_t, int> hits_;
};

} // namespace ant
