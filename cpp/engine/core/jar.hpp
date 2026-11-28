// Read-only access to the player's JAR (a ZIP archive): stored and deflated entries.
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace deep {

using Bytes = std::vector<uint8_t>;

class Jar {
public:
    bool open(const std::string& path);
    // A JAR already in memory (taken over).
    bool open_memory(Bytes data);
    // The JAR built into the executable (cmake fl_embed_jar): a 4-byte little-endian size, then
    // the JAR as one zlib stream.
    bool open_compressed(const uint8_t* data, size_t size);
    bool has(const std::string& name) const;
    // Raw entry bytes; false if missing or damaged. Names are relative, no leading '/'.
    bool read(const std::string& name, Bytes& out) const;
    std::vector<std::string> names() const;
    // An entry held in memory (a language pack built into the port): read() returns it as is.
    void add(const std::string& name, const uint8_t* data, size_t size);
    const std::string& error() const { return error_; }

private:
    bool parse();  // the ZIP directory of data_
    struct Entry { uint32_t local_offset, comp_size, size, crc; uint16_t method, flags; };
    // Per-entry inflate budget: the largest resource in any known JAR is ~120 KiB.
    static constexpr uint32_t kMaxEntry = 16u * 1024 * 1024;
    Bytes data_;
    std::unordered_map<std::string, Entry> entries_;
    std::unordered_map<std::string, Bytes> memory_;
    std::vector<std::string> order_;
    std::string error_;
};

// cv.a(String) @0..201 / cv.a(String)[B: every data/ resource except the MIDlet icon is stored with
// its first and last k bytes swapped pairwise, k = f(length). Its own inverse.
void unwrap_resource(Bytes& b);

// cv.a(String) for the game's resources: getResourceAsStream + unwrap.
bool read_resource(const Jar& jar, const std::string& name, Bytes& out);

} // namespace deep
