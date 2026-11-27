#include "core/classfile.hpp"

#include <algorithm>

namespace deep {

namespace {

struct Reader {
    const uint8_t* p;
    size_t n, at = 0;
    bool ok = true;
    bool need(size_t k) { if (!ok || k > n - at) ok = false; return ok; }
    uint32_t u1() { if (!need(1)) return 0; return p[at++]; }
    uint32_t u2() { if (!need(2)) return 0; uint32_t v = uint32_t(p[at]) << 8 | p[at + 1]; at += 2; return v; }
    uint32_t u4() { if (!need(4)) return 0; uint32_t v = uint32_t(p[at]) << 24 | uint32_t(p[at + 1]) << 16 | uint32_t(p[at + 2]) << 8 | p[at + 3]; at += 4; return v; }
    void skip(size_t k) { if (need(k)) at += k; }
};

} // namespace

bool parse_class(const Bytes& bytes, std::vector<ClassMember>& members) {
    members.clear();
    Reader r{bytes.data(), bytes.size()};
    if (r.u4() != 0xCAFEBABEu) return false;
    r.skip(4);  // minor, major
    const uint32_t count = r.u2();
    if (!r.ok || count == 0) return false;
    std::vector<std::string> utf(count);
    std::vector<bool> is_utf(count, false);
    for (uint32_t i = 1; i < count && r.ok; ++i) {
        switch (r.u1()) {
        case 1: {
            const uint32_t len = r.u2();
            if (!r.need(len)) return false;
            utf[i].assign(reinterpret_cast<const char*>(r.p + r.at), len);
            is_utf[i] = true;
            r.at += len;
            break;
        }
        case 3: case 4: case 9: case 10: case 11: case 12: case 17: case 18: r.skip(4); break;
        case 5: case 6: r.skip(8); ++i; break;  // takes two slots
        case 7: case 8: case 16: case 19: case 20: r.skip(2); break;
        case 15: r.skip(3); break;
        default: return false;
        }
    }
    if (!r.ok) return false;
    auto name = [&](uint32_t idx, const std::string*& out) {
        if (idx == 0 || idx >= count || !is_utf[idx]) return false;
        out = &utf[idx];
        return true;
    };
    r.skip(6);                 // access, this, super
    r.skip(size_t(r.u2()) * 2);  // interfaces
    for (int kind = 0; kind < 2 && r.ok; ++kind) {
        const uint32_t n = r.u2();
        for (uint32_t i = 0; i < n && r.ok; ++i) {
            r.skip(2);  // access
            const std::string *mn, *md;
            const uint32_t ni = r.u2(), di = r.u2();
            if (!r.ok || !name(ni, mn) || !name(di, md)) return false;
            ClassMember m{kind == 1, *mn, *md};
            const uint32_t attrs = r.u2();
            for (uint32_t a = 0; a < attrs && r.ok; ++a) {
                const std::string* an;
                if (!name(r.u2(), an)) return false;
                const uint32_t len = r.u4();
                if (!r.need(len)) return false;
                const size_t body = r.at;
                if (m.method && *an == "Code") {
                    if (len < 8) return false;
                    Reader c{r.p + body, len};
                    c.skip(4);  // max_stack, max_locals
                    const uint32_t code_len = c.u4();
                    if (!c.need(code_len)) return false;
                    m.code = r.p + body + c.at;
                    m.code_len = code_len;
                }
                r.at = body + len;
            }
            members.push_back(std::move(m));
        }
    }
    return r.ok;
}

uint64_t class_signature(const Jar& jar) {
    std::vector<std::string> classes;
    for (const auto& n : jar.names())
        if (n.size() > 6 && n.compare(n.size() - 6, 6, ".class") == 0) classes.push_back(n);
    std::sort(classes.begin(), classes.end());
    uint64_t h = 0xcbf29ce484222325ull;
    auto mix = [&](const std::string& s) {
        for (unsigned char c : s) { h ^= c; h *= 0x100000001b3ull; }
        h ^= 0; h *= 0x100000001b3ull;  // the terminating '\0'
    };
    Bytes b;
    std::vector<ClassMember> members;
    std::vector<std::string> lines;
    for (const auto& c : classes) {
        if (!jar.read(c, b) || !parse_class(b, members)) return 0;
        mix(c);
        lines.clear();
        for (const auto& m : members) lines.push_back(std::string(m.method ? "M" : "F") + m.name + " " + m.desc);
        std::sort(lines.begin(), lines.end());
        for (const auto& l : lines) mix(l);
    }
    return h;
}

} // namespace deep
