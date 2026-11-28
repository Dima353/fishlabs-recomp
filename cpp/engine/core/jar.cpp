#include "core/jar.hpp"

#include <cstdio>
#include <cctype>
#include <cstring>
#include <new>
#include <utility>
#include <zlib.h>

namespace deep {

static uint16_t u16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
static uint32_t u32(const uint8_t* p) { return uint32_t(p[0] | p[1] << 8 | p[2] << 16) | uint32_t(p[3]) << 24; }

bool Jar::open(const std::string& path) {
    data_.clear(); entries_.clear(); memory_.clear(); order_.clear(); error_.clear();
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) { error_ = "cannot open " + path; return false; }
    std::fseek(f, 0, SEEK_END);
    long n = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (n <= 22 || n > 64L * 1024 * 1024) { std::fclose(f); error_ = "not a JAR"; return false; }
    data_.resize(size_t(n));
    size_t got = std::fread(data_.data(), 1, data_.size(), f);
    std::fclose(f);
    if (got != data_.size()) { error_ = "read error"; return false; }
    return parse();
}

bool Jar::open_memory(Bytes data) {
    entries_.clear(); memory_.clear(); order_.clear(); error_.clear();
    data_ = std::move(data);
    if (data_.size() <= 22 || data_.size() > 64u * 1024 * 1024) { data_.clear(); error_ = "not a JAR"; return false; }
    return parse();
}

bool Jar::open_compressed(const uint8_t* data, size_t size) {
    if (!data || size < 4) { error_ = "no built-in JAR"; return false; }
    const uint32_t n = u32(data);
    if (n <= 22 || n > 64u * 1024 * 1024) { error_ = "bad built-in JAR"; return false; }
    Bytes out;
    try { out.resize(n); } catch (const std::bad_alloc&) { error_ = "out of memory"; return false; }
    uLongf len = n;
    if (uncompress(out.data(), &len, data + 4, uLong(size - 4)) != Z_OK || len != n) { error_ = "damaged built-in JAR"; return false; }
    return open_memory(std::move(out));
}

bool Jar::parse() {
    const long n = long(data_.size());
    // End of central directory: scan back over a comment of up to 64 KiB.
    long eocd = -1;
    for (long i = n - 22; i >= 0 && i >= n - 22 - 65535; --i)
        if (u32(&data_[size_t(i)]) == 0x06054b50) { eocd = i; break; }
    if (eocd < 0) { error_ = "no ZIP directory"; return false; }
    const uint8_t* e = &data_[size_t(eocd)];
    uint32_t count = u16(e + 10), cd_size = u32(e + 12), cd_off = u32(e + 16);
    if (uint64_t(cd_off) + cd_size > uint64_t(n)) { error_ = "bad ZIP directory"; return false; }
    size_t p = cd_off;
    const size_t cd_end = size_t(cd_off) + cd_size;
    for (uint32_t i = 0; i < count; ++i) {
        if (p + 46 > cd_end || u32(&data_[p]) != 0x02014b50) { error_ = "bad ZIP entry"; return false; }
        const uint8_t* c = &data_[p];
        Entry en{u32(c + 42), u32(c + 20), u32(c + 24), u32(c + 16), u16(c + 10), u16(c + 8)};
        uint16_t nl = u16(c + 28), xl = u16(c + 30), cl = u16(c + 32);
        if (p + 46 + nl + xl + cl > cd_end) { error_ = "bad ZIP name"; return false; }
        std::string name(reinterpret_cast<const char*>(c + 46), nl);
        if (entries_.emplace(name, en).second) order_.push_back(name);
        p += 46u + nl + xl + cl;
    }
    return true;
}

bool Jar::has(const std::string& name) const { return entries_.count(name) != 0 || memory_.count(name) != 0; }

std::vector<std::string> Jar::names() const { return order_; }

void Jar::add(const std::string& name, const uint8_t* data, size_t size) {
    if (!memory_.count(name)) order_.push_back(name);
    memory_[name].assign(data, data + size);
}

bool Jar::read(const std::string& name, Bytes& out) const {
    auto mem = memory_.find(name);
    if (mem != memory_.end()) { out = mem->second; return true; }
    auto it = entries_.find(name);
    if (it == entries_.end()) {
        // GoF1 asks for data/sound/GoF_InGame.MID, the JAR holds GoF_Ingame.MID: with an exact
        // lookup the flight music stays silent, so fall back to a case-insensitive match.
        auto lower = [](std::string s) { for (auto& c : s) c = char(std::tolower((unsigned char)c)); return s; };
        const std::string want = lower(name);
        for (it = entries_.begin(); it != entries_.end(); ++it)
            if (lower(it->first) == want) break;
        if (it == entries_.end()) return false;
    }
    const Entry& en = it->second;
    out.clear();
    // Everything is checked against the directory before any allocation: encrypted entries,
    // unknown methods, sizes over the budget or past the end of the archive are damage.
    if (en.flags & 1u) return false;
    if (en.method != 0 && en.method != 8) return false;
    if (en.size > kMaxEntry) return false;
    if (en.method == 0 && en.comp_size != en.size) return false;
    // Deflate cannot expand more than ~1032:1; a larger claim is a corrupt directory.
    if (en.method == 8 && uint64_t(en.size) > uint64_t(en.comp_size) * 1032u + 64u) return false;
    size_t lo = en.local_offset;
    if (uint64_t(lo) + 30 > data_.size() || u32(&data_[lo]) != 0x04034b50) return false;
    size_t start = lo + 30 + u16(&data_[lo + 26]) + u16(&data_[lo + 28]);
    if (uint64_t(start) + en.comp_size > data_.size()) return false;
    try { out.resize(en.size); } catch (const std::bad_alloc&) { out.clear(); return false; }
    bool ok;
    if (en.method == 0) {
        if (en.size) std::memcpy(out.data(), &data_[start], en.size);
        ok = true;
    } else {
        z_stream z{};
        if (inflateInit2(&z, -MAX_WBITS) != Z_OK) { out.clear(); return false; }
        z.next_in = const_cast<Bytef*>(en.comp_size ? &data_[start] : nullptr);
        z.avail_in = en.comp_size;
        Bytef none = 0;  // zlib rejects a null next_out even for an empty entry
        z.next_out = en.size ? out.data() : &none;
        z.avail_out = en.size;
        int r = inflate(&z, Z_FINISH);
        inflateEnd(&z);
        ok = r == Z_STREAM_END && z.total_out == en.size;
    }
    if (ok) ok = uint32_t(crc32(0L, out.data(), uInt(out.size()))) == en.crc;
    if (!ok) out.clear();
    return ok;
}

void unwrap_resource(Bytes& b) {
    const int n = int(b.size());
    int k = n < 100 ? 10 + n % 10 : n < 200 ? 50 + n % 20 : n < 300 ? 80 + n % 20 : 100 + n % 50;
    // Same loop as the original, including the double swap when k > n/2. For k > n Java
    // throws ArrayIndexOutOfBoundsException; clamp (no such file in any known JAR).
    if (k > n) k = n;
    for (int i = 0; i < k; ++i) std::swap(b[size_t(i)], b[size_t(n - 1 - i)]);
}

bool read_resource(const Jar& jar, const std::string& name, Bytes& out) {
    std::string n = !name.empty() && name[0] == '/' ? name.substr(1) : name;
    if (!jar.read(n, out)) return false;
    unwrap_resource(out);
    return true;
}

} // namespace deep
