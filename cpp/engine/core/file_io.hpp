// Save files that survive a failed write: the new contents go to <path>.tmp and replace the old
// file only once complete. Where rename cannot replace an existing file (console file systems),
// the old file is first moved to <path>.bak and restored if the swap fails.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace deep {

// True only if every byte reached the file and it replaced the old one; on false the previous
// file (or its .bak) is still there.
bool write_file_safely(const std::string& path, const void* data, size_t size);

// The whole file; false if it cannot be opened or read.
bool read_file(const std::string& path, std::vector<uint8_t>& out);

// "<path>.bak": left behind only by a swap interrupted between its two renames.
inline std::string backup_path(const std::string& path) { return path + ".bak"; }

} // namespace deep
