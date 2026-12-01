// jrt: the Java runtime under the code tools/j2cpp generates from a JAR.
// Objects are reference counted (cycles leak, as in any refcount scheme; the games build few).
// One Java thread runs at a time: a global lock released only around sleeps and waits (gil()).
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

struct j_java_lang_Object;

namespace jrt {

// ------------------------------------------------------------------ references
template <class T>
class Ref {
public:
    Ref() = default;
    Ref(std::nullptr_t) {}
    Ref(T* p) : p_(p) { if (p_) inc(p_); }
    Ref(const Ref& o) : p_(o.p_) { if (p_) inc(p_); }
    Ref(Ref&& o) noexcept : p_(o.p_) { o.p_ = nullptr; }
    template <class U, class = std::enable_if_t<std::is_convertible<U*, T*>::value>>
    Ref(const Ref<U>& o) : p_(o.get()) { if (p_) inc(p_); }
    ~Ref() { if (p_) dec(p_); }
    Ref& operator=(const Ref& o) { T* old = p_; p_ = o.p_; if (p_) inc(p_); if (old) dec(old); return *this; }
    Ref& operator=(Ref&& o) noexcept { if (this != &o) { T* old = p_; p_ = o.p_; o.p_ = nullptr; if (old) dec(old); } return *this; }
    T* get() const { return p_; }
    T* operator->() const { return p_; }
    explicit operator bool() const { return p_ != nullptr; }
    bool operator!() const { return p_ == nullptr; }

private:
    static void inc(T* p);
    static void dec(T* p);
    T* p_ = nullptr;
};

} // namespace jrt

using jobj = jrt::Ref<j_java_lang_Object>;

// ------------------------------------------------------------------ java.lang.Object
struct j_java_lang_Object {
    uint32_t jrc = 0;  // reference count
    j_java_lang_Object() = default;
    j_java_lang_Object(const j_java_lang_Object&) = delete;
    j_java_lang_Object& operator=(const j_java_lang_Object&) = delete;
    virtual ~j_java_lang_Object() = default;
    virtual const char* java_class_name() const { return "java/lang/Object"; }
    virtual int32_t array_length() const;  // arrays override; others never reach it
    static inline bool jinited = false;
    static void jclinit() {}
    void m_init___V() {}
    virtual int32_t m_equals__LObject_Z(jobj o);
    virtual int32_t m_hashCode___I();
    virtual jobj m_getClass___LClass();
    virtual jobj m_toString___LString();
};

namespace jrt {
template <class T> void Ref<T>::inc(T* p) { ++static_cast<j_java_lang_Object*>(p)->jrc; }
template <class T> void Ref<T>::dec(T* p) {
    j_java_lang_Object* o = static_cast<j_java_lang_Object*>(p);
    if (--o->jrc == 0) delete o;
}

// Base of interfaces: polymorphic, so a jobj can be cross-cast to it.
struct Interface {
    virtual ~Interface() = default;
};

// ------------------------------------------------------------------ exceptions
struct Throw {
    jobj obj;
};
[[noreturn]] void athrow(const jobj& o);
[[noreturn]] void throw_npe();
[[noreturn]] void throw_index(int32_t i, int32_t n);
[[noreturn]] void throw_arith();
[[noreturn]] void throw_class_cast(const char* to);
[[noreturn]] void throw_negative_size(int32_t n);
// Throws a new instance of a library exception class with a message.
[[noreturn]] void throw_new(const char* cls, const std::string& msg);
void abstract_call(const char* what);

template <class T> inline T* make_raw() { return new T(); }
template <class T> inline jobj make() { return jobj(new T()); }

inline j_java_lang_Object* chk(const jobj& o) {
    if (!o) throw_npe();
    return o.get();
}
// Field / method access through a verified reference: null check and downcast.
template <class T> inline T* field(const jobj& o) {
    if (!o) throw_npe();
    return static_cast<T*>(o.get());
}
template <class T> inline T* iface(const jobj& o) {
    if (!o) throw_npe();
    T* p = dynamic_cast<T*>(o.get());
    if (!p) throw_class_cast("interface");
    return p;
}
template <class T> inline bool instance_of(const jobj& o) {
    return o && dynamic_cast<T*>(o.get()) != nullptr;
}
template <class T> inline void checkcast(const jobj& o) {
    if (o && !dynamic_cast<T*>(o.get())) throw_class_cast(typeid(T).name());
}
// A raw pointer to a jobj (a game class or an interface it implements).
template <class T> inline jobj as_obj(T* p) { return jobj(dynamic_cast<j_java_lang_Object*>(p)); }

// ------------------------------------------------------------------ arrays
template <class E>
struct Array : j_java_lang_Object {
    std::vector<E> v;
    const char* java_class_name() const override;
    int32_t array_length() const override { return int32_t(v.size()); }
    E& at(int32_t i) {
        if (uint32_t(i) >= v.size()) throw_index(i, int32_t(v.size()));
        return v[size_t(i)];
    }
    E* data() { return v.data(); }
    int32_t length() const { return int32_t(v.size()); }
    static jobj make(int32_t n) {
        if (n < 0) throw_negative_size(n);
        Array* a = new Array();
        a->v.assign(size_t(n), E());
        return jobj(a);
    }
};
template <class E> inline Array<E>* array(const jobj& o) {
    if (!o) throw_npe();
    return static_cast<Array<E>*>(o.get());
}
jobj multi_array(const char* type, const int32_t* dims, int n);

// ------------------------------------------------------------------ arithmetic (Java semantics)
inline int32_t iadd(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }
inline int32_t isub(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
inline int32_t imul(int32_t a, int32_t b) { return int32_t(uint32_t(a) * uint32_t(b)); }
inline int32_t ineg(int32_t a) { return int32_t(0u - uint32_t(a)); }
inline int32_t idiv(int32_t a, int32_t b) {
    if (b == 0) throw_arith();
    if (b == -1) return ineg(a);
    return a / b;
}
inline int32_t irem(int32_t a, int32_t b) {
    if (b == 0) throw_arith();
    if (b == -1) return 0;
    return a % b;
}
inline int32_t ishl(int32_t a, int32_t b) { return int32_t(uint32_t(a) << (b & 31)); }
inline int32_t ishr(int32_t a, int32_t b) { return a >> (b & 31); }
inline int32_t iushr(int32_t a, int32_t b) { return int32_t(uint32_t(a) >> (b & 31)); }
inline int64_t ladd(int64_t a, int64_t b) { return int64_t(uint64_t(a) + uint64_t(b)); }
inline int64_t lsub(int64_t a, int64_t b) { return int64_t(uint64_t(a) - uint64_t(b)); }
inline int64_t lmul(int64_t a, int64_t b) { return int64_t(uint64_t(a) * uint64_t(b)); }
inline int64_t lneg(int64_t a) { return int64_t(0ull - uint64_t(a)); }
inline int64_t ldiv(int64_t a, int64_t b) {
    if (b == 0) throw_arith();
    if (b == -1) return lneg(a);
    return a / b;
}
inline int64_t lrem(int64_t a, int64_t b) {
    if (b == 0) throw_arith();
    if (b == -1) return 0;
    return a % b;
}
inline int64_t lshl(int64_t a, int32_t b) { return int64_t(uint64_t(a) << (b & 63)); }
inline int64_t lshr(int64_t a, int32_t b) { return a >> (b & 63); }
inline int64_t lushr(int64_t a, int32_t b) { return int64_t(uint64_t(a) >> (b & 63)); }
inline float frem(float a, float b) { return std::fmod(a, b); }
inline double drem(double a, double b) { return std::fmod(a, b); }
inline int32_t lcmp(int64_t a, int64_t b) { return a < b ? -1 : a > b ? 1 : 0; }
inline int32_t fcmpl(float a, float b) { return a > b ? 1 : a == b ? 0 : -1; }
inline int32_t fcmpg(float a, float b) { return a < b ? -1 : a == b ? 0 : 1; }
inline int32_t dcmpl(double a, double b) { return a > b ? 1 : a == b ? 0 : -1; }
inline int32_t dcmpg(double a, double b) { return a < b ? -1 : a == b ? 0 : 1; }
template <class I, class F> inline I fp_to_int(F v) {
    if (v != v) return 0;
    if (v >= F(std::numeric_limits<I>::max())) return std::numeric_limits<I>::max();
    if (v <= F(std::numeric_limits<I>::min())) return std::numeric_limits<I>::min();
    return I(v);
}
inline int32_t f2i(float v) { return fp_to_int<int32_t>(v); }
inline int64_t f2l(float v) { return fp_to_int<int64_t>(v); }
inline int32_t d2i(double v) { return fp_to_int<int32_t>(v); }
inline int64_t d2l(double v) { return fp_to_int<int64_t>(v); }
inline float fbits(uint32_t b) { float f; std::memcpy(&f, &b, 4); return f; }
inline double dbits(uint64_t b) { double d; std::memcpy(&d, &b, 8); return d; }

// ------------------------------------------------------------------ strings and classes
// A string constant: one interned String per (units, length) call site.
jobj literal(const uint16_t* units, int len);
jobj string(const std::u16string& s);
jobj string(const char* utf8);
std::u16string& str(const jobj& s);      // the String's characters (NPE on null)
std::string utf8(const jobj& s);         // for logs and file names
jobj class_object(const char* name);
bool load_class(const std::string& name);  // Class.forName: initialise a game class; false if unknown
void register_class(const char* name, void (*clinit)());
void register_factory(const char* name, jobj (*make)());
jobj new_instance(const char* name);     // no-argument constructor of a game class

// ------------------------------------------------------------------ threads
// The global lock: held by whichever thread runs Java code.
void gil_lock();
bool gil_try_lock();
void gil_unlock();
struct GilRelease {  // releases the lock for a blocking call
    GilRelease() { gil_unlock(); }
    ~GilRelease() { gil_lock(); }
};
struct GilHold {
    explicit GilHold(bool wait = true) {
        if (wait) gil_lock();
        else locked_ = gil_try_lock();
    }
    ~GilHold() { if (locked_) gil_unlock(); }
    explicit operator bool() const { return locked_; }
private:
    bool locked_ = true;
};
// Java monitors (synchronized methods and blocks; audit R04). The global lock lets one Java thread
// run at a time, but Thread.sleep and the frame wait release it, so a second thread could enter a
// synchronized method another one is inside. Each monitor is recursive and owned by one thread;
// entering one another thread holds waits with the global lock released. Called with the lock
// held; monitor_enter on null throws NullPointerException.
void monitor_enter(const jobj& o);
void monitor_exit(const jobj& o);
struct MonitorGuard {  // a synchronized method: released on return and on an exception
    jobj o;
    explicit MonitorGuard(jobj obj) : o(std::move(obj)) { monitor_enter(o); }
    ~MonitorGuard() { monitor_exit(o); }
    MonitorGuard(const MonitorGuard&) = delete;
    MonitorGuard& operator=(const MonitorGuard&) = delete;
};
int64_t current_time_millis();

} // namespace jrt
