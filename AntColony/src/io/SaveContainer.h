#pragma once
// The .antsave container shared with the web version:
//   gzip( [u32 big-endian JSON length][4 zero bytes] JSON  binary-tail )
// Web saves are version 1; native saves are version 2 (same container, more state).
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace ant::io {

struct SaveBlob {
    std::string json;
    std::vector<uint8_t> bin;
};

std::vector<uint8_t> packSave(const std::string& json, const std::vector<uint8_t>& bin, int level = 6);
SaveBlob unpackSave(const std::vector<uint8_t>& bytes);   // accepts gzip or raw; throws std::runtime_error

std::vector<uint8_t> readFile(const std::filesystem::path& p);   // throws std::runtime_error
// Writes via a temporary file and an atomic rename, so a crash never leaves a half-written save.
void writeFileAtomic(const std::filesystem::path& p, const std::vector<uint8_t>& bytes);

} // namespace ant::io
