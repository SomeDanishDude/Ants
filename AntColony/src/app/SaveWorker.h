#pragma once
// Writes saves on a worker thread: the game takes a snapshot (fast, main thread), the worker
// compresses it and replaces the file atomically. The autosave keeps the previous one as .prev and
// writes autosave.info.json for the menu's "Continue".
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "io/Save.h"

namespace ant {

class SaveWorker {
public:
    struct Done { bool ok = false; bool autosave = false; std::filesystem::path path; std::string error; };

    SaveWorker();
    ~SaveWorker();   // finishes queued saves

    static std::filesystem::path autosavePath();          // %APPDATA%\AntColony\autosave.antsave
    static std::optional<io::SaveInfo> readAutosaveInfo();

    void submit(io::Snapshot snap, std::filesystem::path path, bool autosave);
    Done saveNow(const io::Snapshot& snap, const std::filesystem::path& path, bool autosave);   // synchronous (closing)
    void waitIdle();
    std::optional<Done> poll();                            // finished jobs, for notices
    bool idle();

private:
    struct Job { io::Snapshot snap; std::filesystem::path path; bool autosave; };
    static Done write(const io::Snapshot& snap, const std::filesystem::path& path, bool autosave);
    void loop();

    std::mutex m_;
    std::condition_variable cv_, idleCv_;
    std::deque<Job> jobs_;
    std::deque<Done> done_;
    bool working_ = false, stop_ = false;
    std::thread thread_;
};

} // namespace ant
