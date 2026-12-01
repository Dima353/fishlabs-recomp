// jrt core, java.lang, java.util, java.io.
#include "jrt/lib.hpp"
#include "core/prof.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <map>
#include <mutex>
#include <unordered_map>

#include <functional>
#include <thread>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#if defined(_MSC_VER)
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")
#endif
#else
#include <pthread.h>
#endif

// ======================================================================= core
int32_t j_java_lang_Object::array_length() const { jrt::throw_class_cast("array"); }
int32_t j_java_lang_Object::m_equals__LObject_Z(jobj o) { return o.get() == this; }
int32_t j_java_lang_Object::m_hashCode___I() { return int32_t(reinterpret_cast<uintptr_t>(this) >> 3); }
jobj j_java_lang_Object::m_getClass___LClass() { return jrt::class_object(java_class_name()); }
jobj j_java_lang_Object::m_toString___LString() {
    char buf[32];
    std::snprintf(buf, sizeof buf, "@%x", unsigned(m_hashCode___I()));
    std::string s = std::string(java_class_name()) + buf;
    std::replace(s.begin(), s.end(), '/', '.');
    return jrt::string(s.c_str());
}

namespace jrt {

template <> const char* Array<int8_t>::java_class_name() const { return "[B"; }
template <> const char* Array<uint16_t>::java_class_name() const { return "[C"; }
template <> const char* Array<int16_t>::java_class_name() const { return "[S"; }
template <> const char* Array<int32_t>::java_class_name() const { return "[I"; }
template <> const char* Array<int64_t>::java_class_name() const { return "[J"; }
template <> const char* Array<float>::java_class_name() const { return "[F"; }
template <> const char* Array<double>::java_class_name() const { return "[D"; }
template <> const char* Array<jobj>::java_class_name() const { return "[Ljava/lang/Object;"; }

namespace {
using Factory = jobj (*)();
std::map<std::string, Factory>& factories() { static std::map<std::string, Factory> m; return m; }
std::map<std::string, void (*)()>& clinits() { static std::map<std::string, void (*)()> m; return m; }

template <class T> jobj make_with_message(const std::string& msg) {
    T* t = new T();
    jobj o(t);
    if (!msg.empty()) t->message = string(msg.c_str());
    return o;
}
using ThrowFactory = jobj (*)(const std::string&);
const std::map<std::string, ThrowFactory>& throwables() {
    static const std::map<std::string, ThrowFactory> m = {
        {"java/lang/NullPointerException", make_with_message<j_java_lang_NullPointerException>},
        {"java/lang/ArithmeticException", make_with_message<j_java_lang_ArithmeticException>},
        {"java/lang/ClassCastException", make_with_message<j_java_lang_ClassCastException>},
        {"java/lang/ArrayIndexOutOfBoundsException", make_with_message<j_java_lang_ArrayIndexOutOfBoundsException>},
        {"java/lang/StringIndexOutOfBoundsException", make_with_message<j_java_lang_StringIndexOutOfBoundsException>},
        {"java/lang/NegativeArraySizeException", make_with_message<j_java_lang_NegativeArraySizeException>},
        {"java/lang/IllegalArgumentException", make_with_message<j_java_lang_IllegalArgumentException>},
        {"java/lang/NumberFormatException", make_with_message<j_java_lang_NumberFormatException>},
        {"java/lang/IllegalStateException", make_with_message<j_java_lang_IllegalStateException>},
        {"java/lang/ClassNotFoundException", make_with_message<j_java_lang_ClassNotFoundException>},
        {"java/lang/InterruptedException", make_with_message<j_java_lang_InterruptedException>},
        {"java/lang/SecurityException", make_with_message<j_java_lang_SecurityException>},
        {"java/lang/Error", make_with_message<j_java_lang_Error>},
        {"java/lang/NoClassDefFoundError", make_with_message<j_java_lang_NoClassDefFoundError>},
        {"java/io/IOException", make_with_message<j_java_io_IOException>},
        {"java/io/EOFException", make_with_message<j_java_io_EOFException>},
        {"java/io/UTFDataFormatException", make_with_message<j_java_io_UTFDataFormatException>},
        {"javax/microedition/io/ConnectionNotFoundException", make_with_message<j_javax_microedition_io_ConnectionNotFoundException>},
        {"javax/microedition/rms/RecordStoreException", make_with_message<j_javax_microedition_rms_RecordStoreException>},
        {"javax/microedition/rms/RecordStoreNotFoundException", make_with_message<j_javax_microedition_rms_RecordStoreNotFoundException>},
        {"javax/microedition/rms/InvalidRecordIDException", make_with_message<j_javax_microedition_rms_InvalidRecordIDException>},
        {"javax/microedition/rms/RecordStoreFullException", make_with_message<j_javax_microedition_rms_RecordStoreFullException>},
        {"javax/microedition/rms/RecordStoreNotOpenException", make_with_message<j_javax_microedition_rms_RecordStoreNotOpenException>},
        {"javax/microedition/media/MediaException", make_with_message<j_javax_microedition_media_MediaException>},
    };
    return m;
}
} // namespace

void athrow(const jobj& o) {
    if (!o) throw_npe();
    throw Throw{o};
}
void throw_new(const char* cls, const std::string& msg) {
    static const char* trace = std::getenv("FL_TRACE_THROW");  // runtime errors the game may catch
    if (trace) {
        std::fprintf(stderr, "throw %s %s\n", cls, msg.c_str());
#if defined(_WIN32) && defined(_MSC_VER)
        // FL_TRACE_THROW=2 with a build that has a PDB (RelWithDebInfo): the native frames. They
        // name lines of the generated j_<class>.cpp, so the Java method that failed.
        if (trace[0] == '2') {
            static std::mutex m;
            std::lock_guard<std::mutex> lock(m);
            static const bool sym = SymInitialize(GetCurrentProcess(), nullptr, TRUE) != FALSE;
            void* frames[24];
            const USHORT n = CaptureStackBackTrace(1, 24, frames, nullptr);
            for (USHORT i = 0; sym && i < n; ++i) {
                alignas(SYMBOL_INFO) char buf[sizeof(SYMBOL_INFO) + 256];
                SYMBOL_INFO* si = reinterpret_cast<SYMBOL_INFO*>(buf);
                si->SizeOfStruct = sizeof(SYMBOL_INFO);
                si->MaxNameLen = 255;
                DWORD64 d = 0;
                DWORD dl = 0;
                IMAGEHLP_LINE64 line{};
                line.SizeOfStruct = sizeof line;
                const DWORD64 a = DWORD64(reinterpret_cast<uintptr_t>(frames[i]));
                const bool has_sym = SymFromAddr(GetCurrentProcess(), a, &d, si) != FALSE;
                const bool has_line = SymGetLineFromAddr64(GetCurrentProcess(), a, &dl, &line) != FALSE;
                std::fprintf(stderr, "  at %s %s:%lu\n", has_sym ? si->Name : "?", has_line ? line.FileName : "?",
                             has_line ? (unsigned long)line.LineNumber : 0ul);
            }
        }
#endif
    }
    auto it = throwables().find(cls);
    jobj o = it != throwables().end() ? it->second(msg) : make_with_message<j_java_lang_Error>(std::string(cls) + ": " + msg);
    throw Throw{o};
}
void throw_npe() { throw_new("java/lang/NullPointerException", ""); }
void throw_index(int32_t i, int32_t n) { throw_new("java/lang/ArrayIndexOutOfBoundsException", std::to_string(i) + " / " + std::to_string(n)); }
void throw_arith() { throw_new("java/lang/ArithmeticException", "/ by zero"); }
void throw_class_cast(const char* to) { throw_new("java/lang/ClassCastException", to); }
void throw_negative_size(int32_t n) { throw_new("java/lang/NegativeArraySizeException", std::to_string(n)); }
void abstract_call(const char* what) { throw_new("java/lang/Error", std::string("abstract method ") + what); }

jobj multi_array(const char* type, const int32_t* dims, int n) {
    // type is the array class, e.g. "[[I": element type after n brackets.
    if (dims[0] < 0) throw_negative_size(dims[0]);
    if (n == 1) {
        const char* e = type + 1;
        switch (*e) {
        case 'Z': case 'B': return Array<int8_t>::make(dims[0]);
        case 'C': return Array<uint16_t>::make(dims[0]);
        case 'S': return Array<int16_t>::make(dims[0]);
        case 'I': return Array<int32_t>::make(dims[0]);
        case 'J': return Array<int64_t>::make(dims[0]);
        case 'F': return Array<float>::make(dims[0]);
        case 'D': return Array<double>::make(dims[0]);
        default: return Array<jobj>::make(dims[0]);
        }
    }
    jobj outer = Array<jobj>::make(dims[0]);
    for (int32_t i = 0; i < dims[0]; ++i) array<jobj>(outer)->at(i) = multi_array(type + 1, dims + 1, n - 1);
    return outer;
}

// -------- strings
namespace {
std::unordered_map<std::u16string, jobj>& interned() { static std::unordered_map<std::u16string, jobj> m; return m; }
std::unordered_map<const uint16_t*, jobj>& by_site() { static std::unordered_map<const uint16_t*, jobj> m; return m; }
}
jobj literal(const uint16_t* units, int len) {
    auto& site = by_site();
    auto it = site.find(units);
    if (it != site.end()) return it->second;
    std::u16string s(reinterpret_cast<const char16_t*>(units), size_t(len));
    auto& in = interned();
    auto jt = in.find(s);
    jobj o;
    if (jt != in.end()) o = jt->second;
    else { o = string(s); in.emplace(s, o); }
    site.emplace(units, o);
    return o;
}
jobj string(const std::u16string& s) {
    auto* p = new j_java_lang_String();
    p->s = s;
    return jobj(p);
}
static std::u16string from_utf8(const char* u) {
    std::u16string out;
    const unsigned char* p = reinterpret_cast<const unsigned char*>(u);
    while (*p) {
        uint32_t c = *p++;
        if (c >= 0xC0 && (*p & 0xC0) == 0x80) {
            if (c < 0xE0) c = (c & 0x1F) << 6 | (*p++ & 0x3F);
            else if (c < 0xF0 && (p[1] & 0xC0) == 0x80) { c = (c & 0x0F) << 12 | (p[0] & 0x3F) << 6 | (p[1] & 0x3F); p += 2; }
        }
        out.push_back(char16_t(c));
    }
    return out;
}
jobj string(const char* utf8) { return string(from_utf8(utf8)); }
std::u16string& str(const jobj& s) { return field<j_java_lang_String>(s)->s; }
std::string utf8(const jobj& s) {
    if (!s) return "null";
    std::string out;
    for (char16_t c : str(s)) {
        if (c < 0x80) out.push_back(char(c));
        else if (c < 0x800) { out.push_back(char(0xC0 | c >> 6)); out.push_back(char(0x80 | (c & 0x3F))); }
        else { out.push_back(char(0xE0 | c >> 12)); out.push_back(char(0x80 | (c >> 6 & 0x3F))); out.push_back(char(0x80 | (c & 0x3F))); }
    }
    return out;
}

// -------- classes
jobj class_object(const char* name) {
    static std::map<std::string, jobj> classes;
    auto it = classes.find(name);
    if (it != classes.end()) return it->second;
    auto* c = new j_java_lang_Class();
    c->name = name;
    jobj o(c);
    classes.emplace(name, o);
    return o;
}
void register_class(const char* name, void (*clinit)()) { clinits()[name] = clinit; }
void register_factory(const char* name, jobj (*make)()) { factories()[name] = make; }
jobj new_instance(const char* name) {
    auto it = factories().find(name);
    if (it == factories().end()) throw_new("java/lang/ClassNotFoundException", name);
    return it->second();
}
bool class_known(const std::string& name) { return clinits().count(name) != 0; }

// Class.forName for the runtime's own classes (lib.hpp / core.hpp). Every struct j_* there must be
// listed: an unlisted one makes forName throw ClassNotFoundException, as on a phone without it.
static bool library_class(const std::string& name) {
    static const char* const names[] = {
    "com/mascotcapsule/micro3d/v3/ActionTable",
    "com/mascotcapsule/micro3d/v3/AffineTrans",
    "com/mascotcapsule/micro3d/v3/Effect3D",
    "com/mascotcapsule/micro3d/v3/Figure",
    "com/mascotcapsule/micro3d/v3/FigureLayout",
    "com/mascotcapsule/micro3d/v3/Graphics3D",
    "com/mascotcapsule/micro3d/v3/Light",
    "com/mascotcapsule/micro3d/v3/Texture",
    "com/mascotcapsule/micro3d/v3/Util3D",
    "com/mascotcapsule/micro3d/v3/Vector3D",
    "com/nokia/mid/ui/DeviceControl",
    "java/io/ByteArrayInputStream",
    "java/io/ByteArrayOutputStream",
    "java/io/DataInputStream",
    "java/io/DataOutputStream",
    "java/io/EOFException",
    "java/io/IOException",
    "java/io/InputStream",
    "java/io/OutputStream",
    "java/io/PrintStream",
    "java/io/UTFDataFormatException",
    "java/lang/ArithmeticException",
    "java/lang/ArrayIndexOutOfBoundsException",
    "java/lang/Byte",
    "java/lang/Class",
    "java/lang/ClassCastException",
    "java/lang/ClassNotFoundException",
    "java/lang/Error",
    "java/lang/Exception",
    "java/lang/Float",
    "java/lang/IllegalArgumentException",
    "java/lang/IllegalStateException",
    "java/lang/IndexOutOfBoundsException",
    "java/lang/Integer",
    "java/lang/InterruptedException",
    "java/lang/Long",
    "java/lang/Math",
    "java/lang/NegativeArraySizeException",
    "java/lang/NoClassDefFoundError",
    "java/lang/NullPointerException",
    "java/lang/NumberFormatException",
    "java/lang/Object",
    "java/lang/OutOfMemoryError",
    "java/lang/Runnable",
    "java/lang/Runtime",
    "java/lang/RuntimeException",
    "java/lang/SecurityException",
    "java/lang/String",
    "java/lang/StringBuffer",
    "java/lang/StringIndexOutOfBoundsException",
    "java/lang/System",
    "java/lang/Thread",
    "java/lang/Throwable",
    "java/util/Calendar",
    "java/util/Date",
    "java/util/Enumeration",
    "java/util/Random",
    "java/util/Vector",
    "javax/microedition/io/Connection",
    "javax/microedition/io/ConnectionNotFoundException",
    "javax/microedition/io/Connector",
    "javax/microedition/io/ContentConnection",
    "javax/microedition/io/HttpConnection",
    "javax/microedition/io/InputConnection",
    "javax/microedition/io/OutputConnection",
    "javax/microedition/lcdui/AlertType",
    "javax/microedition/lcdui/Canvas",
    "javax/microedition/lcdui/Command",
    "javax/microedition/lcdui/CommandListener",
    "javax/microedition/lcdui/Display",
    "javax/microedition/lcdui/Displayable",
    "javax/microedition/lcdui/Font",
    "javax/microedition/lcdui/Form",
    "javax/microedition/lcdui/Graphics",
    "javax/microedition/lcdui/Image",
    "javax/microedition/lcdui/Item",
    "javax/microedition/lcdui/game/GameCanvas",
    "javax/microedition/lcdui/game/Layer",
    "javax/microedition/lcdui/game/Sprite",
    "javax/microedition/lcdui/game/TiledLayer",
    "javax/microedition/media/Control",
    "javax/microedition/media/Controllable",
    "javax/microedition/media/Manager",
    "javax/microedition/media/MediaException",
    "javax/microedition/media/Player",
    "javax/microedition/media/PlayerListener",
    "javax/microedition/media/control/VideoControl",
    "javax/microedition/media/control/VolumeControl",
    "javax/microedition/midlet/MIDlet",
    "javax/microedition/midlet/MIDletStateChangeException",
    "javax/microedition/rms/InvalidRecordIDException",
    "javax/microedition/rms/RecordStore",
    "javax/microedition/rms/RecordStoreException",
    "javax/microedition/rms/RecordStoreFullException",
    "javax/microedition/rms/RecordStoreNotFoundException",
    "javax/microedition/rms/RecordStoreNotOpenException",
    "javax/wireless/messaging/Message",
    "javax/wireless/messaging/MessageConnection",
    "javax/wireless/messaging/TextMessage",
    };
    for (const char* n : names) if (name == n) return true;
    return false;
}
// Class.forName(name): a game class is initialised (its <clinit> runs once); false if unknown.
bool load_class(const std::string& name) {
    auto it = clinits().find(name);
    if (it != clinits().end()) { it->second(); return true; }
    return library_class(name);
}

// -------- threads
namespace {
std::mutex& gil() { static std::mutex m; return m; }
}
void gil_lock() { gil().lock(); }
bool gil_try_lock() { return gil().try_lock(); }
void gil_unlock() { gil().unlock(); }

// Monitors: their table is only touched with the global lock held, which guards it; a thread that
// has to wait for another's monitor waits on `freed` with the global lock released.
namespace {
struct Monitor { std::thread::id owner; int count = 0; int waiting = 0; };
std::unordered_map<const void*, Monitor>& monitors() { static std::unordered_map<const void*, Monitor> m; return m; }
std::condition_variable_any& monitor_freed() { static std::condition_variable_any cv; return cv; }
} // namespace
void monitor_enter(const jobj& o) {
    if (!o) throw_new("java/lang/NullPointerException", "monitorenter");
    const auto me = std::this_thread::get_id();
    Monitor* m = &monitors()[o.get()];
    if (m->count > 0 && m->owner != me) {
        ++m->waiting;
        // The table may rehash while this thread waits: look the monitor up again after each wake.
        monitor_freed().wait(gil(), [&] { m = &monitors()[o.get()]; return m->count == 0; });
        --m->waiting;
    }
    m->owner = me;
    ++m->count;
}
void monitor_exit(const jobj& o) {
    if (!o) return;
    auto& table = monitors();
    auto it = table.find(o.get());
    if (it == table.end() || it->second.count == 0 || it->second.owner != std::this_thread::get_id()) return;
    if (--it->second.count > 0) return;
    if (it->second.waiting > 0) monitor_freed().notify_all();
    else table.erase(it);
}
int64_t current_time_millis() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

// -------- host
namespace { Host* g_host = nullptr; }
void set_host(Host* h) { g_host = h; }
Host& host() { return *g_host; }

} // namespace jrt

// ======================================================================= java.lang.String
static std::u16string bytes_to_string(jrt::Array<int8_t>* a, int32_t off, int32_t len, bool utf8) {
    std::u16string out;
    const uint8_t* p = reinterpret_cast<const uint8_t*>(a->data()) + off;
    if (!utf8) {
        for (int32_t i = 0; i < len; ++i) out.push_back(char16_t(p[i]));
        return out;
    }
    for (int32_t i = 0; i < len;) {
        uint32_t c = p[i++];
        if (c >= 0xC0 && c < 0xE0 && i < len) c = (c & 0x1F) << 6 | (p[i++] & 0x3F);
        else if (c >= 0xE0 && i + 1 < len) { c = (c & 0x0F) << 12 | (p[i] & 0x3F) << 6 | (p[i + 1] & 0x3F); i += 2; }
        out.push_back(char16_t(c));
    }
    return out;
}
static bool is_utf8_name(const jobj& enc) {
    if (!enc) return false;
    std::string e = jrt::utf8(enc);
    for (auto& ch : e) ch = char(std::toupper(static_cast<unsigned char>(ch)));
    return e == "UTF-8" || e == "UTF8";
}
static jobj string_to_bytes(const std::u16string& s, bool utf8) {
    std::vector<uint8_t> out;
    for (char16_t c : s) {
        if (!utf8) out.push_back(uint8_t(c));
        else if (c < 0x80) out.push_back(uint8_t(c));
        else if (c < 0x800) { out.push_back(uint8_t(0xC0 | c >> 6)); out.push_back(uint8_t(0x80 | (c & 0x3F))); }
        else { out.push_back(uint8_t(0xE0 | c >> 12)); out.push_back(uint8_t(0x80 | (c >> 6 & 0x3F))); out.push_back(uint8_t(0x80 | (c & 0x3F))); }
    }
    jobj a = jrt::Array<int8_t>::make(int32_t(out.size()));
    if (!out.empty()) std::memcpy(jrt::array<int8_t>(a)->data(), out.data(), out.size());
    return a;
}
// The phones' default encoding: ISO-8859-1 for byte↔char without a charset name.
void j_java_lang_String::m_init__LString_V(jobj o) { s = jrt::str(o); }
void j_java_lang_String::m_init__AB_V(jobj b) { auto* a = jrt::array<int8_t>(b); s = bytes_to_string(a, 0, a->length(), false); }
void j_java_lang_String::m_init__ABLString_V(jobj b, jobj enc) { auto* a = jrt::array<int8_t>(b); s = bytes_to_string(a, 0, a->length(), is_utf8_name(enc)); }
jobj j_java_lang_String::m_valueOf__C_LString(int32_t c) { return jrt::string(std::u16string(1, char16_t(c))); }
jobj j_java_lang_String::m_valueOf__I_LString(int32_t i) { return jrt::string(std::to_string(i).c_str()); }
jobj j_java_lang_String::m_valueOf__J_LString(int64_t l) { return jrt::string(std::to_string(l).c_str()); }
static std::string java_float(float f) {
    if (f != f) return "NaN";
    if (std::isinf(f)) return f > 0 ? "Infinity" : "-Infinity";
    if (f == 0) return std::signbit(f) ? "-0.0" : "0.0";
    float a = std::fabs(f);
    char buf[48];
    // Shortest decimal that reads back as the same float (Java's Float.toString digits).
    for (int prec = 1; prec <= 9; ++prec) {
        std::snprintf(buf, sizeof buf, "%.*e", prec - 1, double(a));
        if (std::strtof(buf, nullptr) == a) break;
    }
    // buf = d.ddde±XX → Java layout: plain for 1e-3 <= a < 1e7, else computerized.
    std::string m = buf;
    size_t epos = m.find('e');
    int exp = std::atoi(m.c_str() + epos + 1);
    std::string digits = m.substr(0, epos);
    digits.erase(std::remove(digits.begin(), digits.end(), '.'), digits.end());
    std::string out;
    if (a >= 1e-3f && a < 1e7f) {
        if (exp >= 0) {
            std::string ip = digits.substr(0, std::min(digits.size(), size_t(exp + 1)));
            while (int(ip.size()) < exp + 1) ip.push_back('0');
            std::string fp = digits.size() > size_t(exp + 1) ? digits.substr(size_t(exp + 1)) : "0";
            out = ip + "." + fp;
        } else {
            out = "0." + std::string(size_t(-exp - 1), '0') + digits;
        }
    } else {
        out = digits.substr(0, 1) + "." + (digits.size() > 1 ? digits.substr(1) : "0") + "E" + std::to_string(exp);
    }
    return (f < 0 ? "-" : "") + out;
}
jobj j_java_lang_String::m_valueOf__F_LString(float f) { return jrt::string(java_float(f).c_str()); }
int32_t j_java_lang_String::m_charAt__I_C(int32_t i) {
    if (uint32_t(i) >= s.size()) jrt::throw_new("java/lang/StringIndexOutOfBoundsException", std::to_string(i));
    return s[size_t(i)];
}
int32_t j_java_lang_String::m_compareTo__LString_I(jobj o) {
    const std::u16string& b = jrt::str(o);
    size_t n = std::min(s.size(), b.size());
    for (size_t i = 0; i < n; ++i) if (s[i] != b[i]) return int32_t(s[i]) - int32_t(b[i]);
    return int32_t(s.size()) - int32_t(b.size());
}
int32_t j_java_lang_String::m_endsWith__LString_Z(jobj o) {
    const std::u16string& b = jrt::str(o);
    return b.size() <= s.size() && s.compare(s.size() - b.size(), b.size(), b) == 0;
}
int32_t j_java_lang_String::m_startsWith__LString_Z(jobj o) {
    const std::u16string& b = jrt::str(o);
    return s.compare(0, b.size(), b) == 0;
}
static char16_t lower16(char16_t c) {
    if (c >= 'A' && c <= 'Z') return char16_t(c + 32);
    if (c >= 0x410 && c <= 0x42F) return char16_t(c + 32);
    if (c == 0x401) return 0x451;
    return c;
}
static char16_t upper16(char16_t c) {
    if (c >= 'a' && c <= 'z') return char16_t(c - 32);
    if (c >= 0x430 && c <= 0x44F) return char16_t(c - 32);
    if (c == 0x451) return 0x401;
    return c;
}
int32_t j_java_lang_String::m_equalsIgnoreCase__LString_Z(jobj o) {
    if (!o) return 0;
    const std::u16string& b = jrt::str(o);
    if (b.size() != s.size()) return 0;
    for (size_t i = 0; i < s.size(); ++i) if (lower16(s[i]) != lower16(b[i]) && upper16(s[i]) != upper16(b[i])) return 0;
    return 1;
}
int32_t j_java_lang_String::m_equals__LObject_Z(jobj o) {
    auto* p = dynamic_cast<j_java_lang_String*>(o.get());
    return p && p->s == s;
}
int32_t j_java_lang_String::m_hashCode___I() {
    int32_t h = 0;
    for (char16_t c : s) h = jrt::iadd(jrt::imul(31, h), c);
    return h;
}
jobj j_java_lang_String::m_toString___LString() { return jobj(this); }
int32_t j_java_lang_String::m_indexOf__II_I(int32_t c, int32_t from) {
    if (from < 0) from = 0;
    for (size_t i = size_t(from); i < s.size(); ++i) if (s[i] == char16_t(c)) return int32_t(i);
    return -1;
}
int32_t j_java_lang_String::m_indexOf__I_I(int32_t c) { return m_indexOf__II_I(c, 0); }
int32_t j_java_lang_String::m_indexOf__LStringI_I(jobj o, int32_t from) {
    if (from < 0) from = 0;
    if (size_t(from) > s.size()) return -1;
    size_t r = s.find(jrt::str(o), size_t(from));
    return r == std::u16string::npos ? -1 : int32_t(r);
}
int32_t j_java_lang_String::m_indexOf__LString_I(jobj o) { return m_indexOf__LStringI_I(o, 0); }
int32_t j_java_lang_String::m_lastIndexOf__I_I(int32_t c) {
    size_t r = s.rfind(char16_t(c));
    return r == std::u16string::npos ? -1 : int32_t(r);
}
int32_t j_java_lang_String::m_length___I() { return int32_t(s.size()); }
jobj j_java_lang_String::m_concat__LString_LString(jobj o) { return jrt::string(s + jrt::str(o)); }
jobj j_java_lang_String::m_getBytes__LString_AB(jobj enc) { return string_to_bytes(s, is_utf8_name(enc)); }
jobj j_java_lang_String::m_getBytes___AB() { return string_to_bytes(s, false); }
jobj j_java_lang_String::m_replace__CC_LString(int32_t a, int32_t b) {
    std::u16string r = s;
    for (auto& c : r) if (c == char16_t(a)) c = char16_t(b);
    return jrt::string(r);
}
jobj j_java_lang_String::m_substring__II_LString(int32_t a, int32_t b) {
    if (a < 0 || b > int32_t(s.size()) || a > b) jrt::throw_new("java/lang/StringIndexOutOfBoundsException", std::to_string(a));
    return jrt::string(s.substr(size_t(a), size_t(b - a)));
}
jobj j_java_lang_String::m_substring__I_LString(int32_t a) { return m_substring__II_LString(a, int32_t(s.size())); }
jobj j_java_lang_String::m_toLowerCase___LString() { std::u16string r = s; for (auto& c : r) c = lower16(c); return jrt::string(r); }
jobj j_java_lang_String::m_toUpperCase___LString() { std::u16string r = s; for (auto& c : r) c = upper16(c); return jrt::string(r); }
jobj j_java_lang_String::m_trim___LString() {
    size_t a = 0, b = s.size();
    while (a < b && s[a] <= ' ') ++a;
    while (b > a && s[b - 1] <= ' ') --b;
    if (a == 0 && b == s.size()) return jobj(this);
    return jrt::string(s.substr(a, b - a));
}

// ======================================================================= StringBuffer
void j_java_lang_StringBuffer::m_init__LString_V(jobj o) { s = jrt::str(o); }
jobj j_java_lang_StringBuffer::m_append__C_LStringBuffer(int32_t c) { s.push_back(char16_t(c)); return jobj(this); }
jobj j_java_lang_StringBuffer::m_append__F_LStringBuffer(float f) { s += jrt::str(j_java_lang_String::m_valueOf__F_LString(f)); return jobj(this); }
jobj j_java_lang_StringBuffer::m_append__I_LStringBuffer(int32_t i) { for (char c : std::to_string(i)) s.push_back(char16_t(c)); return jobj(this); }
jobj j_java_lang_StringBuffer::m_append__J_LStringBuffer(int64_t l) { for (char c : std::to_string(l)) s.push_back(char16_t(c)); return jobj(this); }
jobj j_java_lang_StringBuffer::m_append__LObject_LStringBuffer(jobj o) {
    if (!o) { s += u"null"; return jobj(this); }
    s += jrt::str(o->m_toString___LString());
    return jobj(this);
}
jobj j_java_lang_StringBuffer::m_append__LString_LStringBuffer(jobj o) { s += o ? jrt::str(o) : std::u16string(u"null"); return jobj(this); }
jobj j_java_lang_StringBuffer::m_append__Z_LStringBuffer(int32_t z) { s += z ? u"true" : u"false"; return jobj(this); }
jobj j_java_lang_StringBuffer::m_reverse___LStringBuffer() { std::reverse(s.begin(), s.end()); return jobj(this); }
jobj j_java_lang_StringBuffer::m_toString___LString() { return jrt::string(s); }

namespace jrt { void note_resource(const std::string& name, const std::vector<uint8_t>& data); }  // midp.cpp (texture packs)

// ======================================================================= Class, Throwable
jobj j_java_lang_Class::m_forName__LString_LClass(jobj n) {
    if (!n) jrt::throw_npe();
    std::string name = jrt::utf8(n);
    std::replace(name.begin(), name.end(), '.', '/');
    if (!jrt::load_class(name)) jrt::throw_new("java/lang/ClassNotFoundException", jrt::utf8(n));
    return jrt::class_object(name.c_str());
}
jobj j_java_lang_Class::m_getResourceAsStream__LString_LInputStream(jobj n) {
    std::string name = jrt::utf8(n);
    if (!name.empty() && name[0] == '/') name.erase(0, 1);
    std::vector<uint8_t> data;
    if (!jrt::host().resource(name, data)) {
        // Checks (FL_TRACE_THROW): a missing resource is a null stream, which games often catch.
        static const bool trace = std::getenv("FL_TRACE_THROW") != nullptr;
        if (trace) std::fprintf(stderr, "resource missing: %s\n", name.c_str());
        return jobj();
    }
    jrt::note_resource(name, data);
    auto* in = new j_java_io_ByteArrayInputStream();
    in->data = std::move(data);
    return jobj(in);
}
void j_java_lang_Throwable::m_printStackTrace___V() {
    std::fprintf(stderr, "%s\n", jrt::utf8(m_toString___LString()).c_str());
}
jobj j_java_lang_Throwable::m_toString___LString() {
    std::string n = java_class_name();
    std::replace(n.begin(), n.end(), '/', '.');
    if (message) n += ": " + jrt::utf8(message);
    return jrt::string(n.c_str());
}

// ======================================================================= numbers
int32_t j_java_lang_Integer::m_parseInt__LStringI_I(jobj so, int32_t radix) {
    const std::u16string& s = jrt::str(so);
    if (s.empty()) jrt::throw_new("java/lang/NumberFormatException", "");
    size_t i = 0;
    bool neg = false;
    if (s[0] == '-' || s[0] == '+') { neg = s[0] == '-'; i = 1; }
    if (i >= s.size()) jrt::throw_new("java/lang/NumberFormatException", jrt::utf8(so));
    int64_t v = 0;
    for (; i < s.size(); ++i) {
        char16_t c = s[i];
        int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : 99;
        if (d >= radix) jrt::throw_new("java/lang/NumberFormatException", jrt::utf8(so));
        v = v * radix + d;
        if (v > 2147483648LL) jrt::throw_new("java/lang/NumberFormatException", jrt::utf8(so));
    }
    if (neg) v = -v;
    if (v > 2147483647LL) jrt::throw_new("java/lang/NumberFormatException", jrt::utf8(so));
    return int32_t(v);
}
jobj j_java_lang_Integer::m_toHexString__I_LString(int32_t i) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%x", unsigned(i));
    return jrt::string(buf);
}
jobj j_java_lang_Integer::m_valueOf__LString_LInteger(jobj s) {
    auto* p = new j_java_lang_Integer();
    jobj o(p);
    p->value = m_parseInt__LString_I(s);
    return o;
}
int32_t j_java_lang_Byte::m_parseByte__LString_B(jobj s) {
    int32_t v = j_java_lang_Integer::m_parseInt__LString_I(s);
    if (v < -128 || v > 127) jrt::throw_new("java/lang/NumberFormatException", jrt::utf8(s));
    return v;
}
jobj j_java_lang_Long::m_toString__J_LString(int64_t v) { return jrt::string(std::to_string(v).c_str()); }
int32_t j_java_lang_Float::m_floatToIntBits__F_I(float f) {
    if (f != f) return 0x7fc00000;
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return int32_t(b);
}

// ======================================================================= System
jobj j_java_lang_System::f_out__LPrintStream;
jobj j_java_lang_System::f_err__LPrintStream;
static struct SystemStreams {
    SystemStreams() {
        j_java_lang_System::f_out__LPrintStream = jrt::make<j_java_io_PrintStream>();
        auto* e = new j_java_io_PrintStream();
        e->err = true;
        j_java_lang_System::f_err__LPrintStream = jobj(e);
    }
} system_streams;

jobj j_java_lang_System::m_getProperty__LString_LString(jobj key) {
    std::string k = jrt::utf8(key);
    if (k == "microedition.platform") return jrt::string("SonyEricssonK800i");
    if (k == "microedition.locale") return jrt::string("ru-RU");
    if (k == "microedition.configuration") return jrt::string("CLDC-1.1");
    if (k == "microedition.profiles") return jrt::string("MIDP-2.0");
    return jobj();
}
void j_java_lang_System::m_arraycopy__LObjectILObjectII_V(jobj src, int32_t sp, jobj dst, int32_t dp, int32_t n) {
    if (!src || !dst) jrt::throw_npe();
    int32_t sl = src->array_length(), dl = dst->array_length();
    if (n < 0 || sp < 0 || dp < 0 || sp > sl - n || dp > dl - n) jrt::throw_index(sp, sl);
    if (std::strcmp(src->java_class_name(), dst->java_class_name()) != 0 &&
        !(src->java_class_name()[1] == 'L' && dst->java_class_name()[1] == 'L'))
        jrt::throw_new("java/lang/ArrayStoreException", "");
    auto copy = [&](auto* s, auto* d) { std::copy_n(s->data() + sp, n, d->data() + dp); };
    auto copy_overlap = [&](auto* a) {
        if (sp < dp) std::copy_backward(a->data() + sp, a->data() + sp + n, a->data() + dp + n);
        else std::copy_n(a->data() + sp, n, a->data() + dp);
    };
    switch (src->java_class_name()[1]) {
#define JRT_COPY(ch, T) case ch: { auto* s = jrt::array<T>(src); auto* d = jrt::array<T>(dst); if (s == d) copy_overlap(s); else copy(s, d); break; }
    JRT_COPY('B', int8_t) JRT_COPY('C', uint16_t) JRT_COPY('S', int16_t) JRT_COPY('I', int32_t)
    JRT_COPY('J', int64_t) JRT_COPY('F', float) JRT_COPY('D', double)
    default: { auto* s = jrt::array<jobj>(src); auto* d = jrt::array<jobj>(dst); if (s == d) copy_overlap(s); else copy(s, d); break; }
#undef JRT_COPY
    }
}
void j_java_lang_System::m_exit__I_V(int32_t) { jrt::host().quit(); }
void j_java_io_PrintStream::m_println__LString_V(jobj s) {
    std::fprintf(err ? stderr : stdout, "%s\n", jrt::utf8(s).c_str());
}

// ======================================================================= Thread
// Java threads run translated code with large frames (every local and stack slot is a variable)
// and deep call chains: the platform default stacks (libnx and VitaSDK pthreads are small)
// overflow. Every Java thread gets FL_THREAD_STACK_KB (default 8 MB; PSP and 3DS 512 KB, where the
// stacks come out of 24-64 MB: DEEP's threads run within 128 KB on x86-64).
#ifndef FL_THREAD_STACK_DEFAULT_KB
#define FL_THREAD_STACK_DEFAULT_KB 8192
#endif
#if defined(__psp__)
#include <pspsdk.h>
#endif
namespace jrt {
struct NativeThread {
#if defined(_WIN32)
    HANDLE handle = nullptr;
    DWORD id = 0;
#else
    pthread_t handle{};
#endif
    std::function<void()> body;
    bool started = false;
    // The OS thread is detached at once (no HANDLE or joinable pthread left behind per thread);
    // join waits for this flag, set after the body and its GIL hold are done.
    std::mutex m;
    std::condition_variable done_cv;
    bool finished = false;

    void run() {
        body();
        { std::lock_guard<std::mutex> lock(m); finished = true; }
        done_cv.notify_all();  // the record is never freed (see ~Thread), so this stays valid
    }

    static size_t stack_bytes() {
        static size_t bytes = [] {
            const char* e = std::getenv("FL_THREAD_STACK_KB");
            long kb = e ? std::atol(e) : FL_THREAD_STACK_DEFAULT_KB;
            return size_t(kb > 64 ? kb : 64) * 1024;
        }();
        return bytes;
    }
#if defined(_WIN32)
    static DWORD WINAPI entry(LPVOID p) { static_cast<NativeThread*>(p)->run(); return 0; }
#else
    static void* entry(void* p) {
#if defined(__psp__)
        pspSdkDisableFPUExceptions();  // per thread on the PSP: Java's 1/0 is infinity, not a trap
#endif
        static_cast<NativeThread*>(p)->run();
        return nullptr;
    }
#endif
    bool start(std::function<void()> fn) {
        body = std::move(fn);
#if defined(_WIN32)
        handle = CreateThread(nullptr, stack_bytes(), entry, this, STACK_SIZE_PARAM_IS_A_RESERVATION, &id);
        started = handle != nullptr;
        if (started) { CloseHandle(handle); handle = nullptr; }  // `id` still names it for is_current
#else
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setstacksize(&attr, stack_bytes());
        started = pthread_create(&handle, &attr, entry, this) == 0;
        pthread_attr_destroy(&attr);
        if (started) pthread_detach(handle);
#endif
        return started;
    }
    bool is_current() const {
#if defined(_WIN32)
        return GetCurrentThreadId() == id;
#else
        return started && pthread_equal(pthread_self(), handle);
#endif
    }
    void join() {
        if (!started) return;
        std::unique_lock<std::mutex> lock(m);
        done_cv.wait(lock, [this] { return finished; });
    }
};
} // namespace jrt

// The native thread record is kept: its body may still be unwinding when the last reference to
// the Thread object goes (a few bytes per thread; the games start two or three).
j_java_lang_Thread::~j_java_lang_Thread() = default;
void j_java_lang_Thread::m_run___V() {
    if (target) jrt::iface<j_java_lang_Runnable>(target)->m_run___V();
}
// Sleeps of up to this many ms take 0.5 ms (the game's choice, set at start; -1: none). RallyMaster
// Pro sleeps 2 ms a frame to let the phone breathe; its race steps by the clock, not by frames. On
// the Vita a 2 ms sleep took 2.2 ms of a frame that had 1-2 ms to spare before the screen's next
// refresh, so the race missed it and ran at 45-50 frames per second. Not a bare yield: in menus
// the loop goes round several times a frame and would spin.
namespace jrt { int g_yield_sleeps_upto = -1; }
void j_java_lang_Thread::m_sleep__J_V(int64_t ms) {
    deep::prof::Scope prof(deep::prof::Sleep);
    jrt::GilRelease release;
    if (ms > 0 && ms <= jrt::g_yield_sleeps_upto) {
        std::this_thread::sleep_for(std::chrono::microseconds(500));
        return;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(ms > 0 ? ms : 0));
}
void j_java_lang_Thread::m_join___V() {
    auto* t = static_cast<jrt::NativeThread*>(native);
    if (t && t->started && !t->is_current()) {
        jrt::GilRelease release;
        t->join();
    }
}
void j_java_lang_Thread::m_start___V() {
    // Java: a Thread starts once, also after its run() returned (`native` stays set from then on).
    if (alive || native) jrt::throw_new("java/lang/IllegalStateException", "thread started");
    alive = true;
    auto* t = new jrt::NativeThread();
    native = t;
    auto* self = new jobj(this);  // the running thread keeps its object alive
    bool ok = t->start([self]() {
        jrt::GilHold hold;
        auto* th = static_cast<j_java_lang_Thread*>(self->get());
        try {
            th->m_run___V();
        } catch (jrt::Throw& e) {
            std::fprintf(stderr, "Uncaught in thread: %s\n", jrt::utf8(e.obj->m_toString___LString()).c_str());
        }
        th->alive = false;
        delete self;  // reference released while the lock is still held
    });
    if (!ok) {
        alive = false;
        native = nullptr;  // never ran: the record goes, a later start may try again
        delete t;
        delete self;
        jrt::throw_new("java/lang/Error", "cannot start thread");
    }
}

// ======================================================================= Random (java.util.Random LCG)
void j_java_util_Random::m_init___V() {
    static uint64_t uniq = 8682522807148012ULL;
    uniq *= 181783497276652981ULL;
    m_setSeed__J_V(int64_t(uniq ^ uint64_t(std::chrono::steady_clock::now().time_since_epoch().count())));
}
int32_t j_java_util_Random::next(int bits) {
    seed = (seed * 0x5DEECE66DULL + 0xBULL) & ((1ULL << 48) - 1);
    return int32_t(uint32_t(seed >> (48 - bits)));
}
int32_t j_java_util_Random::m_nextInt__I_I(int32_t bound) {
    if (bound <= 0) jrt::throw_new("java/lang/IllegalArgumentException", "bound");
    if ((bound & -bound) == bound) return int32_t((int64_t(bound) * int64_t(next(31))) >> 31);
    int32_t bits, val;
    do {
        bits = next(31);
        val = bits % bound;
    } while (jrt::iadd(jrt::isub(bits, val), bound - 1) < 0);
    return val;
}

// ======================================================================= Runtime, Calendar
jobj j_java_lang_Runtime::m_getRuntime___LRuntime() {
    static jobj rt = jrt::make<j_java_lang_Runtime>();
    return rt;
}
jobj j_java_util_Calendar::m_getInstance___LCalendar() {
    auto c = jrt::make<j_java_util_Calendar>();
    static_cast<j_java_util_Calendar*>(c.get())->ms = jrt::current_time_millis();
    return c;
}
jobj j_java_util_Calendar::m_getTime___LDate() {
    auto d = jrt::make<j_java_util_Date>();
    static_cast<j_java_util_Date*>(d.get())->ms = ms;
    return d;
}

// ======================================================================= Vector
int32_t j_java_util_Vector::m_contains__LObject_Z(jobj o) {
    for (auto& e : v) if (e.get() == o.get() || (o && e && o->m_equals__LObject_Z(e))) return 1;
    return 0;
}
int32_t j_java_util_Vector::m_removeElement__LObject_Z(jobj o) {
    for (size_t i = 0; i < v.size(); ++i)
        if (v[i].get() == o.get() || (o && v[i] && o->m_equals__LObject_Z(v[i]))) { v.erase(v.begin() + long(i)); return 1; }
    return 0;
}
jobj j_java_util_Vector::m_elementAt__I_LObject(int32_t i) {
    if (uint32_t(i) >= v.size()) jrt::throw_index(i, int32_t(v.size()));
    return v[size_t(i)];
}
namespace {
struct VectorEnum : j_java_lang_Object, j_java_util_Enumeration {
    std::vector<jobj> items;
    size_t pos = 0;
    int32_t m_hasMoreElements___Z() override { return pos < items.size(); }
    jobj m_nextElement___LObject() override {
        if (pos >= items.size()) jrt::throw_new("java/lang/Error", "NoSuchElementException");
        return items[pos++];
    }
};
}
jobj j_java_util_Vector::m_elements___LEnumeration() {
    auto* e = new VectorEnum();
    e->items = v;
    return jobj(e);
}
jobj j_java_util_Vector::m_firstElement___LObject() {
    if (v.empty()) jrt::throw_new("java/lang/Error", "NoSuchElementException");
    return v.front();
}
void j_java_util_Vector::m_insertElementAt__LObjectI_V(jobj o, int32_t i) {
    if (i < 0 || size_t(i) > v.size()) jrt::throw_index(i, int32_t(v.size()));
    v.insert(v.begin() + i, o);
}
void j_java_util_Vector::m_removeElementAt__I_V(int32_t i) {
    if (uint32_t(i) >= v.size()) jrt::throw_index(i, int32_t(v.size()));
    v.erase(v.begin() + i);
}

// ======================================================================= streams
int32_t j_java_io_InputStream::m_read__ABII_I(jobj b, int32_t off, int32_t len) {
    auto* a = jrt::array<int8_t>(b);
    if (off < 0 || len < 0 || off > a->length() - len) jrt::throw_index(off, a->length());
    int32_t n = 0;
    for (; n < len; ++n) {
        int32_t c = m_read___I();
        if (c < 0) break;
        a->at(off + n) = int8_t(c);
    }
    return n == 0 && len > 0 ? -1 : n;
}
void j_java_io_ByteArrayInputStream::m_init__AB_V(jobj bytes) {
    auto* a = jrt::array<int8_t>(bytes);
    data.assign(reinterpret_cast<uint8_t*>(a->data()), reinterpret_cast<uint8_t*>(a->data()) + a->length());
}
int32_t j_java_io_ByteArrayInputStream::m_read__ABII_I(jobj b, int32_t off, int32_t len) {
    auto* a = jrt::array<int8_t>(b);
    if (off < 0 || len < 0 || off > a->length() - len) jrt::throw_index(off, a->length());
    if (pos >= data.size()) return len == 0 ? 0 : -1;
    int32_t n = int32_t(std::min(size_t(len), data.size() - pos));
    std::memcpy(a->data() + off, data.data() + pos, size_t(n));
    pos += size_t(n);
    return n;
}
int32_t j_java_io_DataInputStream::byte_or_eof() {
    int32_t c = jrt::field<j_java_io_InputStream>(in)->m_read___I();
    if (c < 0) jrt::throw_new("java/io/EOFException", "");
    return c;
}
int32_t j_java_io_DataInputStream::m_available___I() { return jrt::field<j_java_io_InputStream>(in)->m_available___I(); }
int32_t j_java_io_DataInputStream::m_read___I() { return jrt::field<j_java_io_InputStream>(in)->m_read___I(); }
int32_t j_java_io_DataInputStream::m_read__ABII_I(jobj b, int32_t off, int32_t len) {
    return jrt::field<j_java_io_InputStream>(in)->m_read__ABII_I(b, off, len);
}
void j_java_io_DataInputStream::m_close___V() { if (in) jrt::field<j_java_io_InputStream>(in)->m_close___V(); }
int32_t j_java_io_DataInputStream::m_readShort___S() {
    int32_t a = byte_or_eof(), b = byte_or_eof();
    return int16_t(uint16_t(a << 8 | b));
}
int32_t j_java_io_DataInputStream::m_readInt___I() {
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v = v << 8 | uint32_t(byte_or_eof());
    return int32_t(v);
}
int64_t j_java_io_DataInputStream::m_readLong___J() {
    uint64_t v = 0;
    for (int i = 0; i < 8; ++i) v = v << 8 | uint64_t(byte_or_eof());
    return int64_t(v);
}
int32_t j_java_io_DataInputStream::m_readUnsignedShort___I() {
    int32_t a = byte_or_eof(), b = byte_or_eof();
    return a << 8 | b;
}
void j_java_io_DataInputStream::m_readFully__AB_V(jobj b) {
    auto* a = jrt::array<int8_t>(b);
    for (int32_t n = 0; n < a->length();) {
        int32_t got = m_read__ABII_I(b, n, a->length() - n);
        if (got < 0) jrt::throw_new("java/io/EOFException", "");
        n += got;
    }
}
int32_t j_java_io_DataInputStream::m_read__AB_I(jobj b) { return m_read__ABII_I(b, 0, jrt::array<int8_t>(b)->length()); }
int32_t j_java_io_DataInputStream::m_skipBytes__I_I(int32_t n) {
    int32_t k = 0;
    while (k < n && m_read___I() >= 0) ++k;
    return k;
}
jobj j_java_io_DataInputStream::m_readUTF___LString() {
    int32_t len = byte_or_eof() << 8;
    len |= byte_or_eof();
    std::u16string out;
    for (int32_t i = 0; i < len;) {
        int32_t c = byte_or_eof();
        ++i;
        if (c < 0x80) out.push_back(char16_t(c));
        else if ((c & 0xE0) == 0xC0) { int32_t c2 = byte_or_eof(); ++i; out.push_back(char16_t((c & 0x1F) << 6 | (c2 & 0x3F))); }
        else { int32_t c2 = byte_or_eof(), c3 = byte_or_eof(); i += 2; out.push_back(char16_t((c & 0x0F) << 12 | (c2 & 0x3F) << 6 | (c3 & 0x3F))); }
    }
    return jrt::string(out);
}
void j_java_io_OutputStream::m_write__ABII_V(jobj b, int32_t off, int32_t len) {
    auto* a = jrt::array<int8_t>(b);
    if (off < 0 || len < 0 || off > a->length() - len) jrt::throw_index(off, a->length());
    for (int32_t i = 0; i < len; ++i) write_byte(uint8_t(a->at(off + i)));
}
void j_java_io_OutputStream::m_write__AB_V(jobj b) { m_write__ABII_V(b, 0, jrt::array<int8_t>(b)->length()); }
jobj j_java_io_ByteArrayOutputStream::m_toByteArray___AB() {
    jobj a = jrt::Array<int8_t>::make(int32_t(data.size()));
    if (!data.empty()) std::memcpy(jrt::array<int8_t>(a)->data(), data.data(), data.size());
    return a;
}
void j_java_io_DataOutputStream::write_byte(int32_t b) { jrt::field<j_java_io_OutputStream>(out)->write_byte(b & 0xFF); }
void j_java_io_DataOutputStream::m_close___V() { if (out) jrt::field<j_java_io_OutputStream>(out)->m_close___V(); }
void j_java_io_DataOutputStream::m_writeShort__I_V(int32_t v) { write_byte(v >> 8); write_byte(v); }
void j_java_io_DataOutputStream::m_writeInt__I_V(int32_t v) { for (int i = 3; i >= 0; --i) write_byte(int32_t(uint32_t(v) >> (8 * i))); }
void j_java_io_DataOutputStream::m_writeLong__J_V(int64_t v) { for (int i = 7; i >= 0; --i) write_byte(int32_t(uint64_t(v) >> (8 * i))); }
void j_java_io_DataOutputStream::m_writeUTF__LString_V(jobj so) {
    std::vector<uint8_t> b;
    for (char16_t c : jrt::str(so)) {
        if (c >= 1 && c < 0x80) b.push_back(uint8_t(c));
        else if (c < 0x800) { b.push_back(uint8_t(0xC0 | c >> 6)); b.push_back(uint8_t(0x80 | (c & 0x3F))); }
        else { b.push_back(uint8_t(0xE0 | c >> 12)); b.push_back(uint8_t(0x80 | (c >> 6 & 0x3F))); b.push_back(uint8_t(0x80 | (c & 0x3F))); }
    }
    if (b.size() > 65535) jrt::throw_new("java/io/UTFDataFormatException", "");
    write_byte(int32_t(b.size() >> 8));
    write_byte(int32_t(b.size()));
    for (uint8_t c : b) write_byte(c);
}
