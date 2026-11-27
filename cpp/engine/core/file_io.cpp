#include "core/file_io.hpp"

#include <cstdio>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace deep {

bool write_file_safely(const std::string& path, const void* data, size_t size) {
    const std::string tmp = path + ".tmp";
    FILE* f = std::fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = size == 0 || std::fwrite(data, 1, size, f) == size;
    ok = std::fflush(f) == 0 && ok;
    ok = std::fclose(f) == 0 && ok;
    if (!ok) { std::remove(tmp.c_str()); return false; }
#ifdef _WIN32
    if (MoveFileExA(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
#else
    if (std::rename(tmp.c_str(), path.c_str()) == 0) return true;  // POSIX replaces atomically
    // Console file systems refuse to rename over an existing file: the old file goes to .bak first.
    // No copy of old data is deleted before the new file is in place: with no primary the .bak may
    // be the only save left (midp.cpp restores from it), and an older .bak is set aside as
    // .bak.old, not removed, until the swap has worked.
    auto exists = [](const std::string& p) {
        FILE* f = std::fopen(p.c_str(), "rb");
        if (f) std::fclose(f);
        return f != nullptr;
    };
    if (!exists(path)) { std::remove(tmp.c_str()); return false; }  // nothing in the way: a real failure
    const std::string bak = backup_path(path), old_bak = bak + ".old";
    const bool had_bak = exists(bak);
    if (had_bak) {
        std::remove(old_bak.c_str());  // a leftover of an earlier failed swap; `bak` is newer
        if (std::rename(bak.c_str(), old_bak.c_str()) != 0) { std::remove(tmp.c_str()); return false; }
    }
    auto restore_bak = [&] { if (had_bak) std::rename(old_bak.c_str(), bak.c_str()); };
    if (std::rename(path.c_str(), bak.c_str()) != 0) { restore_bak(); std::remove(tmp.c_str()); return false; }
    if (std::rename(tmp.c_str(), path.c_str()) == 0) {
        std::remove(bak.c_str());
        std::remove(old_bak.c_str());
        return true;
    }
    // Put everything back: the old primary, then the old backup.
    if (std::rename(bak.c_str(), path.c_str()) == 0) restore_bak();
#endif
    std::remove(tmp.c_str());
    return false;
}

bool read_file(const std::string& path, std::vector<uint8_t>& out) {
    out.clear();
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    uint8_t buf[16384];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out.insert(out.end(), buf, buf + n);
    const bool ok = !std::ferror(f);
    std::fclose(f);
    return ok;
}

} // namespace deep
