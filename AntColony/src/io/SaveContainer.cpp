#include "io/SaveContainer.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <stdexcept>

#include <windows.h>

#include "io/Gzip.h"

namespace ant::io {

std::vector<uint8_t> packSave(const std::string& json, const std::vector<uint8_t>& bin, int level) {
    std::vector<uint8_t> all(8 + json.size() + bin.size(), 0);
    const uint32_t n = uint32_t(json.size());
    all[0] = uint8_t(n >> 24); all[1] = uint8_t(n >> 16); all[2] = uint8_t(n >> 8); all[3] = uint8_t(n);
    std::memcpy(all.data() + 8, json.data(), json.size());
    if (!bin.empty()) std::memcpy(all.data() + 8 + json.size(), bin.data(), bin.size());
    return gzip(all.data(), all.size(), level);
}

SaveBlob unpackSave(const std::vector<uint8_t>& bytes) {
    std::vector<uint8_t> raw;
    const std::vector<uint8_t>* all = &bytes;
    if (isGzip(bytes.data(), bytes.size())) { raw = gunzip(bytes.data(), bytes.size()); all = &raw; }
    const auto& a = *all;
    if (a.size() < 9) throw std::runtime_error("the file is too short to be a save");
    const uint32_t n = (uint32_t(a[0]) << 24) | (uint32_t(a[1]) << 16) | (uint32_t(a[2]) << 8) | uint32_t(a[3]);
    if (size_t(n) + 8 > a.size() || a[8] != '{') throw std::runtime_error("this is not an Ant Colony save file");
    SaveBlob b;
    b.json.assign(reinterpret_cast<const char*>(a.data() + 8), n);
    b.bin.assign(a.begin() + 8 + n, a.end());
    return b;
}

std::vector<uint8_t> readFile(const std::filesystem::path& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + p.filename().string());
    f.seekg(0, std::ios::end);
    const auto size = f.tellg();
    f.seekg(0, std::ios::beg);
    std::vector<uint8_t> out(size_t(std::max<std::streamoff>(0, size)));
    if (!out.empty() && !f.read(reinterpret_cast<char*>(out.data()), std::streamsize(out.size())))
        throw std::runtime_error("cannot read " + p.filename().string());
    return out;
}

void writeFileAtomic(const std::filesystem::path& p, const std::vector<uint8_t>& bytes) {
    auto tmp = p;
    tmp += L".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) throw std::runtime_error("cannot write " + tmp.string());
        f.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
        f.flush();
        if (!f) throw std::runtime_error("writing " + tmp.string() + " failed (disk full?)");
    }
    if (!MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("cannot replace " + p.string() + " (error " + std::to_string(GetLastError()) + ")");
}

} // namespace ant::io
