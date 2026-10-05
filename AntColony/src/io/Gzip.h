#pragma once
// gzip (RFC 1952) compression via zlib. Output is deterministic (no timestamp, no file name), so the
// same input always gives the same bytes.
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ant::io {

bool isGzip(const uint8_t* data, size_t n);                              // 1F 8B magic
std::vector<uint8_t> gzip(const uint8_t* data, size_t n, int level = 6);
std::vector<uint8_t> gunzip(const uint8_t* data, size_t n);              // throws std::runtime_error

} // namespace ant::io
