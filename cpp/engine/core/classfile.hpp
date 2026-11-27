// Bounds-checked reader for the JAR's .class files: member names, descriptors and Code bytes.
// Used to tell which build of a game a JAR is (class_signature) and by the language switch
// (app::switch_constants). Damaged input gives false, never a read outside the bytes.
#pragma once
#include "core/jar.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace deep {

struct ClassMember {
    bool method;
    std::string name, desc;
    const uint8_t* code = nullptr;  // methods with a Code attribute: points into the class bytes
    uint32_t code_len = 0;
};

// Fields and methods of a class file. `code` pointers stay valid while `bytes` lives.
bool parse_class(const Bytes& bytes, std::vector<ClassMember>& members);

// The build of a game's logic: FNV-1a 64 over every .class entry name (sorted) and, per class,
// its sorted "F|M name descriptor" lines. Bytecode and string literals are left out, so a
// translated JAR of the same build (DEEP EN / RU) matches; tools/j2cpp/gen.py computes the same
// value at build time. 0 if a class file is unreadable.
uint64_t class_signature(const Jar& jar);

} // namespace deep
