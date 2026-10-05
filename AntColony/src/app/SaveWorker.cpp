#include "app/SaveWorker.h"

#include <chrono>
#include <fstream>
#include <sstream>

#include <windows.h>

#include "io/SaveContainer.h"
#include "platform/Log.h"
#include "platform/Paths.h"

namespace ant {

SaveWorker::SaveWorker() : thread_([this] { loop(); }) {}

SaveWorker::~SaveWorker() {
    {
        std::lock_guard lk(m_);
        stop_ = true;
    }
    cv_.notify_all();
    thread_.join();
}

std::filesystem::path SaveWorker::autosavePath() { return paths::appData() / "autosave.antsave"; }

std::optional<io::SaveInfo> SaveWorker::readAutosaveInfo() {
    auto infoPath = autosavePath();
    infoPath.replace_extension(".info.json");
    std::error_code ec;
    if (!std::filesystem::exists(autosavePath(), ec)) return std::nullopt;
    std::ifstream f(infoPath);
    if (!f) return std::nullopt;
    std::stringstream ss;
    ss << f.rdbuf();
    io::SaveInfo info;
    if (!io::infoFromJson(ss.str(), info)) return std::nullopt;
    return info;
}

SaveWorker::Done SaveWorker::write(const io::Snapshot& snap, const std::filesystem::path& path, bool autosave) {
    Done d;
    d.path = path;
    d.autosave = autosave;
    try {
        const auto t0 = std::chrono::steady_clock::now();
        const auto bytes = io::encode(snap);
        if (autosave) {
            // keep the previous autosave as a backup
            std::error_code ec;
            if (std::filesystem::exists(path, ec)) {
                auto prev = path;
                prev += L".prev";
                MoveFileExW(path.c_str(), prev.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
            }
        }
        io::writeFileAtomic(path, bytes);
        if (autosave) {
            auto infoPath = path;
            infoPath.replace_extension(".info.json");
            const std::string j = io::infoToJson(snap.info);
            io::writeFileAtomic(infoPath, std::vector<uint8_t>(j.begin(), j.end()));
        }
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
        log::info("saved {} ({} KB, {} ms)", path.filename().string(), bytes.size() / 1024, ms);
        d.ok = true;
    } catch (const std::exception& e) {
        d.error = e.what();
        log::info("saving {} failed: {}", path.string(), d.error);
    }
    return d;
}

void SaveWorker::submit(io::Snapshot snap, std::filesystem::path path, bool autosave) {
    {
        std::lock_guard lk(m_);
        // a newer autosave makes a queued one pointless
        if (autosave) std::erase_if(jobs_, [](const Job& j) { return j.autosave; });
        jobs_.push_back({std::move(snap), std::move(path), autosave});
    }
    cv_.notify_all();
}

SaveWorker::Done SaveWorker::saveNow(const io::Snapshot& snap, const std::filesystem::path& path, bool autosave) {
    waitIdle();
    return write(snap, path, autosave);
}

void SaveWorker::waitIdle() {
    std::unique_lock lk(m_);
    idleCv_.wait(lk, [this] { return jobs_.empty() && !working_; });
}

bool SaveWorker::idle() {
    std::lock_guard lk(m_);
    return jobs_.empty() && !working_;
}

std::optional<SaveWorker::Done> SaveWorker::poll() {
    std::lock_guard lk(m_);
    if (done_.empty()) return std::nullopt;
    Done d = std::move(done_.front());
    done_.pop_front();
    return d;
}

void SaveWorker::loop() {
    std::unique_lock lk(m_);
    while (true) {
        cv_.wait(lk, [this] { return stop_ || !jobs_.empty(); });
        if (jobs_.empty() && stop_) break;
        Job job = std::move(jobs_.front());
        jobs_.pop_front();
        working_ = true;
        lk.unlock();
        Done d = write(job.snap, job.path, job.autosave);
        lk.lock();
        working_ = false;
        done_.push_back(std::move(d));
        idleCv_.notify_all();
    }
    idleCv_.notify_all();
}

} // namespace ant
