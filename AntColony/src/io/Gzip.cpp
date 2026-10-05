#include "io/Gzip.h"

#include <stdexcept>
#include <string>

#include <zlib.h>

namespace ant::io {

bool isGzip(const uint8_t* data, size_t n) { return n >= 2 && data[0] == 0x1F && data[1] == 0x8B; }

std::vector<uint8_t> gzip(const uint8_t* data, size_t n, int level) {
    z_stream zs{};
    // windowBits 15 + 16 = gzip wrapper; zlib writes mtime 0 and no name unless deflateSetHeader is used
    if (deflateInit2(&zs, level, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY) != Z_OK) throw std::runtime_error("deflateInit2 failed");
    std::vector<uint8_t> out(deflateBound(&zs, uLong(n)) + 32);
    zs.next_in = const_cast<Bytef*>(data);
    zs.avail_in = uInt(n);
    zs.next_out = out.data();
    zs.avail_out = uInt(out.size());
    const int rc = deflate(&zs, Z_FINISH);
    const size_t written = zs.total_out;
    deflateEnd(&zs);
    if (rc != Z_STREAM_END) throw std::runtime_error("gzip compression failed");
    out.resize(written);
    return out;
}

std::vector<uint8_t> gunzip(const uint8_t* data, size_t n) {
    z_stream zs{};
    if (inflateInit2(&zs, 15 + 32) != Z_OK) throw std::runtime_error("inflateInit2 failed");   // +32: gzip or zlib header
    std::vector<uint8_t> out;
    out.resize(n * 4 + 1024);
    zs.next_in = const_cast<Bytef*>(data);
    zs.avail_in = uInt(n);
    int rc = Z_OK;
    while (rc != Z_STREAM_END) {
        if (zs.total_out >= out.size()) out.resize(out.size() * 2);
        zs.next_out = out.data() + zs.total_out;
        zs.avail_out = uInt(out.size() - zs.total_out);
        rc = inflate(&zs, Z_NO_FLUSH);
        if (rc == Z_BUF_ERROR && zs.avail_in == 0) break;   // truncated input
        if (rc != Z_OK && rc != Z_STREAM_END && rc != Z_BUF_ERROR) {
            const std::string msg = zs.msg ? zs.msg : "inflate error";
            inflateEnd(&zs);
            throw std::runtime_error("not a valid save file (" + msg + ")");
        }
    }
    const size_t total = zs.total_out;
    inflateEnd(&zs);
    if (rc != Z_STREAM_END) throw std::runtime_error("the save file is truncated");
    out.resize(total);
    return out;
}

} // namespace ant::io
