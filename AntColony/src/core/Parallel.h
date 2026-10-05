#pragma once
// A small fixed thread pool for data-parallel loops (soil rows in the moisture pass, bands of the
// world image). The calling thread works too, and forEach returns when every item is done.
// Work items must not depend on each other; results then don't depend on how many threads ran.
#include <functional>

namespace ant::parallel {

// Threads used by forEach, including the caller. Default: the CPU's hardware threads, at most 12.
int threads();
// 1 = everything runs on the calling thread (tests compare against this); 0 = back to the default.
void setThreads(int n);
// Calls fn(k) for every k in [0, count). A forEach started from inside a work item runs serially.
void forEach(int count, const std::function<void(int)>& fn);

} // namespace ant::parallel
