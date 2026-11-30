// The library classes the three Fishlabs JARs use (list: tools/j2cpp/libsig.py), with the names the
// generated code calls. Members a game overrides are virtual here with the same mangled name.
#pragma once
#include "jrt/core.hpp"

#include "gfx/display_list.hpp"
#include "micro3d/graphics3d.hpp"
#include "midp/graphics.hpp"
#include "midp/image.hpp"

#include <deque>
#include <memory>

#define JRT_CLASS(name) \
    const char* java_class_name() const override { return name; } \
    static inline bool jinited = false; \
    static void jclinit() {}

// ======================================================================= java.lang
struct j_java_lang_String : j_java_lang_Object {
    JRT_CLASS("java/lang/String")
    std::u16string s;
    void m_init__LString_V(jobj o);
    void m_init__AB_V(jobj bytes);
    void m_init__ABLString_V(jobj bytes, jobj enc);
    static jobj m_valueOf__C_LString(int32_t c);
    static jobj m_valueOf__F_LString(float f);
    static jobj m_valueOf__I_LString(int32_t i);
    static jobj m_valueOf__J_LString(int64_t l);
    virtual int32_t m_charAt__I_C(int32_t i);
    virtual int32_t m_compareTo__LString_I(jobj o);
    virtual int32_t m_endsWith__LString_Z(jobj o);
    virtual int32_t m_startsWith__LString_Z(jobj o);
    virtual int32_t m_equalsIgnoreCase__LString_Z(jobj o);
    int32_t m_equals__LObject_Z(jobj o) override;
    int32_t m_hashCode___I() override;
    jobj m_toString___LString() override;
    virtual int32_t m_indexOf__II_I(int32_t c, int32_t from);
    virtual int32_t m_indexOf__I_I(int32_t c);
    virtual int32_t m_indexOf__LStringI_I(jobj o, int32_t from);
    virtual int32_t m_indexOf__LString_I(jobj o);
    virtual int32_t m_lastIndexOf__I_I(int32_t c);
    virtual int32_t m_length___I();
    virtual jobj m_concat__LString_LString(jobj o);
    virtual jobj m_getBytes__LString_AB(jobj enc);
    virtual jobj m_getBytes___AB();
    virtual jobj m_replace__CC_LString(int32_t a, int32_t b);
    virtual jobj m_substring__II_LString(int32_t a, int32_t b);
    virtual jobj m_substring__I_LString(int32_t a);
    virtual jobj m_toLowerCase___LString();
    virtual jobj m_toUpperCase___LString();
    virtual jobj m_trim___LString();
};

struct j_java_lang_StringBuffer : j_java_lang_Object {
    JRT_CLASS("java/lang/StringBuffer")
    std::u16string s;
    void m_init___V() {}
    void m_init__I_V(int32_t) {}
    void m_init__LString_V(jobj o);
    virtual jobj m_append__C_LStringBuffer(int32_t c);
    virtual jobj m_append__F_LStringBuffer(float f);
    virtual jobj m_append__I_LStringBuffer(int32_t i);
    virtual jobj m_append__J_LStringBuffer(int64_t l);
    virtual jobj m_append__LObject_LStringBuffer(jobj o);
    virtual jobj m_append__LString_LStringBuffer(jobj o);
    virtual jobj m_append__Z_LStringBuffer(int32_t z);
    virtual jobj m_reverse___LStringBuffer();
    jobj m_toString___LString() override;
};

struct j_java_lang_Class : j_java_lang_Object {
    JRT_CLASS("java/lang/Class")
    std::string name;
    static jobj m_forName__LString_LClass(jobj name);
    virtual jobj m_getResourceAsStream__LString_LInputStream(jobj name);
};

struct j_java_lang_Throwable : j_java_lang_Object {
    JRT_CLASS("java/lang/Throwable")
    jobj message;
    void m_init___V() {}
    void m_init__LString_V(jobj m) { message = m; }
    virtual jobj m_getMessage___LString() { return message; }
    virtual void m_printStackTrace___V();
    jobj m_toString___LString() override;
};
#define JRT_THROWABLE(cls, base, name) \
    struct cls : base { JRT_CLASS(name) };
JRT_THROWABLE(j_java_lang_Exception, j_java_lang_Throwable, "java/lang/Exception")
JRT_THROWABLE(j_java_lang_Error, j_java_lang_Throwable, "java/lang/Error")
JRT_THROWABLE(j_java_lang_RuntimeException, j_java_lang_Exception, "java/lang/RuntimeException")
JRT_THROWABLE(j_java_lang_NullPointerException, j_java_lang_RuntimeException, "java/lang/NullPointerException")
JRT_THROWABLE(j_java_lang_ArithmeticException, j_java_lang_RuntimeException, "java/lang/ArithmeticException")
JRT_THROWABLE(j_java_lang_ClassCastException, j_java_lang_RuntimeException, "java/lang/ClassCastException")
JRT_THROWABLE(j_java_lang_IndexOutOfBoundsException, j_java_lang_RuntimeException, "java/lang/IndexOutOfBoundsException")
JRT_THROWABLE(j_java_lang_ArrayIndexOutOfBoundsException, j_java_lang_IndexOutOfBoundsException, "java/lang/ArrayIndexOutOfBoundsException")
JRT_THROWABLE(j_java_lang_StringIndexOutOfBoundsException, j_java_lang_IndexOutOfBoundsException, "java/lang/StringIndexOutOfBoundsException")
JRT_THROWABLE(j_java_lang_NegativeArraySizeException, j_java_lang_RuntimeException, "java/lang/NegativeArraySizeException")
JRT_THROWABLE(j_java_lang_IllegalArgumentException, j_java_lang_RuntimeException, "java/lang/IllegalArgumentException")
JRT_THROWABLE(j_java_lang_NumberFormatException, j_java_lang_IllegalArgumentException, "java/lang/NumberFormatException")
JRT_THROWABLE(j_java_lang_IllegalStateException, j_java_lang_RuntimeException, "java/lang/IllegalStateException")
JRT_THROWABLE(j_java_lang_SecurityException, j_java_lang_RuntimeException, "java/lang/SecurityException")
JRT_THROWABLE(j_java_lang_InterruptedException, j_java_lang_Exception, "java/lang/InterruptedException")
JRT_THROWABLE(j_java_lang_ClassNotFoundException, j_java_lang_Exception, "java/lang/ClassNotFoundException")
JRT_THROWABLE(j_java_lang_NoClassDefFoundError, j_java_lang_Error, "java/lang/NoClassDefFoundError")
JRT_THROWABLE(j_java_lang_OutOfMemoryError, j_java_lang_Error, "java/lang/OutOfMemoryError")
JRT_THROWABLE(j_java_io_IOException, j_java_lang_Exception, "java/io/IOException")
JRT_THROWABLE(j_java_io_EOFException, j_java_io_IOException, "java/io/EOFException")
JRT_THROWABLE(j_java_io_UTFDataFormatException, j_java_io_IOException, "java/io/UTFDataFormatException")
JRT_THROWABLE(j_javax_microedition_io_ConnectionNotFoundException, j_java_io_IOException, "javax/microedition/io/ConnectionNotFoundException")
JRT_THROWABLE(j_javax_microedition_rms_RecordStoreException, j_java_lang_Exception, "javax/microedition/rms/RecordStoreException")
JRT_THROWABLE(j_javax_microedition_rms_RecordStoreNotFoundException, j_javax_microedition_rms_RecordStoreException, "javax/microedition/rms/RecordStoreNotFoundException")
JRT_THROWABLE(j_javax_microedition_rms_RecordStoreFullException, j_javax_microedition_rms_RecordStoreException, "javax/microedition/rms/RecordStoreFullException")
JRT_THROWABLE(j_javax_microedition_rms_InvalidRecordIDException, j_javax_microedition_rms_RecordStoreException, "javax/microedition/rms/InvalidRecordIDException")
JRT_THROWABLE(j_javax_microedition_rms_RecordStoreNotOpenException, j_javax_microedition_rms_RecordStoreException, "javax/microedition/rms/RecordStoreNotOpenException")
JRT_THROWABLE(j_javax_microedition_media_MediaException, j_java_lang_Exception, "javax/microedition/media/MediaException")
JRT_THROWABLE(j_javax_microedition_midlet_MIDletStateChangeException, j_java_lang_Exception, "javax/microedition/midlet/MIDletStateChangeException")

struct j_java_lang_Integer : j_java_lang_Object {
    JRT_CLASS("java/lang/Integer")
    int32_t value = 0;
    static int32_t m_parseInt__LStringI_I(jobj s, int32_t radix);
    static int32_t m_parseInt__LString_I(jobj s) { return m_parseInt__LStringI_I(s, 10); }
    static jobj m_toHexString__I_LString(int32_t i);
    static jobj m_valueOf__LString_LInteger(jobj s);
    virtual int32_t m_intValue___I() { return value; }
};
struct j_java_lang_Byte : j_java_lang_Object {
    JRT_CLASS("java/lang/Byte")
    static int32_t m_parseByte__LString_B(jobj s);
};
struct j_java_lang_Long : j_java_lang_Object {
    JRT_CLASS("java/lang/Long")
    int64_t value = 0;
    static jobj m_toString__J_LString(int64_t v);
    virtual int64_t m_longValue___J() { return value; }
};
struct j_java_lang_Float : j_java_lang_Object {
    JRT_CLASS("java/lang/Float")
    static float m_intBitsToFloat__I_F(int32_t b) { return jrt::fbits(uint32_t(b)); }
    static int32_t m_floatToIntBits__F_I(float f);
};
struct j_java_lang_Math : j_java_lang_Object {
    JRT_CLASS("java/lang/Math")
    static double m_ceil__D_D(double v) { return std::ceil(v); }
    static double m_floor__D_D(double v) { return std::floor(v); }
    static double m_cos__D_D(double v) { return std::cos(v); }
    static double m_sin__D_D(double v) { return std::sin(v); }
    static double m_sqrt__D_D(double v) { return std::sqrt(v); }
    static int32_t m_abs__I_I(int32_t v) { return v < 0 ? jrt::ineg(v) : v; }
    static int32_t m_max__II_I(int32_t a, int32_t b) { return a > b ? a : b; }
    static int32_t m_min__II_I(int32_t a, int32_t b) { return a < b ? a : b; }
    static int64_t m_abs__J_J(int64_t v) { return v < 0 ? int64_t(0 - uint64_t(v)) : v; }
    static int64_t m_max__JJ_J(int64_t a, int64_t b) { return a > b ? a : b; }
    // Float: NaN wins, -0.0 is below 0.0 (java.lang.Math).
    static float m_abs__F_F(float v) { return std::fabs(v); }
    static float m_max__FF_F(float a, float b) {
        if (a != a) return a;
        if (a == 0.0f && b == 0.0f) return std::signbit(a) ? b : a;
        return a >= b ? a : b;
    }
    static float m_min__FF_F(float a, float b) {
        if (a != a) return a;
        if (a == 0.0f && b == 0.0f) return std::signbit(a) ? a : b;
        return a <= b ? a : b;
    }
};
struct j_java_lang_Runtime : j_java_lang_Object {
    JRT_CLASS("java/lang/Runtime")
    static jobj m_getRuntime___LRuntime();
    // Only printed by RallyMaster Pro's loader (ck): a phone-sized figure.
    virtual int64_t m_freeMemory___J() { return 2 * 1024 * 1024; }
    virtual int64_t m_totalMemory___J() { return 4 * 1024 * 1024; }
};

struct j_java_io_PrintStream;
struct j_java_lang_System : j_java_lang_Object {
    JRT_CLASS("java/lang/System")
    static jobj f_out__LPrintStream;
    static jobj f_err__LPrintStream;
    static int64_t m_currentTimeMillis___J() { return jrt::current_time_millis(); }
    static jobj m_getProperty__LString_LString(jobj key);
    static void m_arraycopy__LObjectILObjectII_V(jobj src, int32_t sp, jobj dst, int32_t dp, int32_t n);
    static void m_exit__I_V(int32_t code);
    static void m_gc___V() {}
};

struct j_java_lang_Runnable : jrt::Interface {
    static inline bool jinited = false;
    static void jclinit() {}
    virtual void m_run___V() = 0;
};

struct j_java_lang_Thread : j_java_lang_Object, j_java_lang_Runnable {
    JRT_CLASS("java/lang/Thread")
    jobj target;
    bool alive = false;
    void* native = nullptr;  // jrt::NativeThread
    ~j_java_lang_Thread() override;
    void m_init___V() {}
    void m_init__LRunnable_V(jobj r) { target = r; }
    void m_run___V() override;
    static void m_sleep__J_V(int64_t ms);
    virtual int32_t m_isAlive___Z() { return alive; }
    virtual void m_join___V();
    virtual void m_start___V();
};

// ======================================================================= java.util
struct j_java_util_Random : j_java_lang_Object {
    JRT_CLASS("java/util/Random")
    uint64_t seed = 0;
    void m_init___V();
    virtual void m_setSeed__J_V(int64_t s) { seed = (uint64_t(s) ^ 0x5DEECE66DULL) & ((1ULL << 48) - 1); }
    int32_t next(int bits);
    virtual int32_t m_nextInt___I() { return next(32); }
    virtual int32_t m_nextInt__I_I(int32_t bound);
    void m_init__J_V(int64_t s) { m_setSeed__J_V(s); }
    virtual float m_nextFloat___F() { return float(next(24)) / float(1 << 24); }
};

struct j_java_util_Date : j_java_lang_Object {
    JRT_CLASS("java/util/Date")
    int64_t ms = 0;
    void m_init___V() { ms = jrt::current_time_millis(); }
    virtual int64_t m_getTime___J() { return ms; }
};
struct j_java_util_Calendar : j_java_lang_Object {
    JRT_CLASS("java/util/Calendar")
    int64_t ms = 0;
    static jobj m_getInstance___LCalendar();
    virtual jobj m_getTime___LDate();
};

struct j_java_util_Enumeration : jrt::Interface {
    static inline bool jinited = false;
    static void jclinit() {}
    virtual int32_t m_hasMoreElements___Z() = 0;
    virtual jobj m_nextElement___LObject() = 0;
};

struct j_java_util_Vector : j_java_lang_Object {
    JRT_CLASS("java/util/Vector")
    std::vector<jobj> v;
    void m_init___V() {}
    virtual int32_t m_contains__LObject_Z(jobj o);
    virtual int32_t m_isEmpty___Z() { return v.empty(); }
    virtual int32_t m_removeElement__LObject_Z(jobj o);
    virtual int32_t m_size___I() { return int32_t(v.size()); }
    virtual jobj m_elementAt__I_LObject(int32_t i);
    virtual jobj m_elements___LEnumeration();
    virtual jobj m_firstElement___LObject();
    virtual void m_addElement__LObject_V(jobj o) { v.push_back(o); }
    virtual void m_insertElementAt__LObjectI_V(jobj o, int32_t i);
    virtual void m_removeAllElements___V() { v.clear(); }
    virtual void m_removeElementAt__I_V(int32_t i);
    virtual int32_t m_capacity___I() { return int32_t(v.capacity() < 10 ? 10 : v.capacity()); }
    virtual void m_trimToSize___V() { v.shrink_to_fit(); }
};

// ======================================================================= java.io
struct j_java_io_InputStream : j_java_lang_Object {
    JRT_CLASS("java/io/InputStream")
    virtual int32_t m_available___I() { return 0; }
    virtual int32_t m_read___I() { return -1; }
    virtual int32_t m_read__ABII_I(jobj b, int32_t off, int32_t len);
    virtual void m_close___V() {}
};
struct j_java_io_ByteArrayInputStream : j_java_io_InputStream {
    JRT_CLASS("java/io/ByteArrayInputStream")
    std::vector<uint8_t> data;
    size_t pos = 0;
    void m_init__AB_V(jobj bytes);
    int32_t m_available___I() override { return int32_t(data.size() - pos); }
    int32_t m_read___I() override { return pos < data.size() ? data[pos++] : -1; }
    int32_t m_read__ABII_I(jobj b, int32_t off, int32_t len) override;
};
struct j_java_io_DataInputStream : j_java_io_InputStream {
    JRT_CLASS("java/io/DataInputStream")
    jobj in;
    void m_init__LInputStream_V(jobj i) { in = i; }
    int32_t byte_or_eof();
    int32_t m_available___I() override;
    int32_t m_read___I() override;
    int32_t m_read__ABII_I(jobj b, int32_t off, int32_t len) override;
    void m_close___V() override;
    virtual int32_t m_readBoolean___Z() { return byte_or_eof() != 0; }
    virtual int32_t m_readByte___B() { return int8_t(byte_or_eof()); }
    virtual int32_t m_readShort___S();
    virtual int32_t m_readInt___I();
    virtual int64_t m_readLong___J();
    virtual jobj m_readUTF___LString();
    virtual int32_t m_readUnsignedByte___I() { return byte_or_eof(); }
    virtual int32_t m_readUnsignedShort___I();
    virtual float m_readFloat___F() { return jrt::fbits(uint32_t(m_readInt___I())); }
    virtual void m_readFully__AB_V(jobj b);
    virtual int32_t m_read__AB_I(jobj b);
    virtual int32_t m_skipBytes__I_I(int32_t n);
};
struct j_java_io_OutputStream : j_java_lang_Object {
    JRT_CLASS("java/io/OutputStream")
    virtual void write_byte(int32_t) {}
    virtual void m_close___V() {}
    virtual void m_write__ABII_V(jobj b, int32_t off, int32_t len);
    virtual void m_write__AB_V(jobj b);
};
struct j_java_io_ByteArrayOutputStream : j_java_io_OutputStream {
    JRT_CLASS("java/io/ByteArrayOutputStream")
    std::vector<uint8_t> data;
    void m_init___V() {}
    void write_byte(int32_t b) override { data.push_back(uint8_t(b)); }
    virtual jobj m_toByteArray___AB();
};
struct j_java_io_DataOutputStream : j_java_io_OutputStream {
    JRT_CLASS("java/io/DataOutputStream")
    jobj out;
    void m_init__LOutputStream_V(jobj o) { out = o; }
    void write_byte(int32_t b) override;
    void m_close___V() override;
    virtual void m_writeBoolean__Z_V(int32_t v) { write_byte(v ? 1 : 0); }
    virtual void m_writeByte__I_V(int32_t v) { write_byte(v); }
    virtual void m_writeShort__I_V(int32_t v);
    virtual void m_writeInt__I_V(int32_t v);
    virtual void m_writeLong__J_V(int64_t v);
    virtual void m_writeUTF__LString_V(jobj s);
    virtual void m_writeFloat__F_V(float v) { m_writeInt__I_V(j_java_lang_Float::m_floatToIntBits__F_I(v)); }
};
struct j_java_io_PrintStream : j_java_lang_Object {
    JRT_CLASS("java/io/PrintStream")
    bool err = false;
    virtual void m_println__LString_V(jobj s);
};

// ======================================================================= MIDP: midlet, display
struct j_javax_microedition_midlet_MIDlet : j_java_lang_Object {
    JRT_CLASS("javax/microedition/midlet/MIDlet")
    void m_init___V() {}
    virtual void m_startApp___V() {}
    virtual void m_pauseApp___V() {}
    virtual void m_destroyApp__Z_V(int32_t) {}
    virtual int32_t m_platformRequest__LString_Z(jobj) { return 0; }
    virtual jobj m_getAppProperty__LString_LString(jobj key);
    virtual void m_notifyDestroyed___V();
};

struct j_javax_microedition_lcdui_Command : j_java_lang_Object {
    JRT_CLASS("javax/microedition/lcdui/Command")
    jobj label;
    int32_t type = 0, priority = 0;
    void m_init__LStringII_V(jobj l, int32_t t, int32_t p) { label = l; type = t; priority = p; }
    virtual jobj m_getLabel___LString() { return label; }
};

struct j_javax_microedition_lcdui_CommandListener : jrt::Interface {
    static inline bool jinited = false;
    static void jclinit() {}
    virtual void m_commandAction__LCommandLDisplayable_V(jobj c, jobj d) = 0;
};

struct j_javax_microedition_lcdui_Displayable : j_java_lang_Object {
    JRT_CLASS("javax/microedition/lcdui/Displayable")
    jobj listener;
    std::vector<jobj> commands;
    virtual int32_t m_getWidth___I();
    virtual int32_t m_getHeight___I();
    virtual void m_addCommand__LCommand_V(jobj c) { commands.push_back(c); }
    virtual void m_setCommandListener__LCommandListener_V(jobj l) { listener = l; }
    virtual void shown(bool) {}
};

struct j_javax_microedition_lcdui_Display : j_java_lang_Object {
    JRT_CLASS("javax/microedition/lcdui/Display")
    jobj current;
    static jobj m_getDisplay__LMIDlet_LDisplay(jobj midlet);
    virtual int32_t m_vibrate__I_Z(int32_t ms);
    virtual void m_setCurrent__LDisplayable_V(jobj d);
};

struct j_javax_microedition_lcdui_Font : j_java_lang_Object {
    JRT_CLASS("javax/microedition/lcdui/Font")
    static jobj m_getFont__III_LFont(int32_t face, int32_t style, int32_t size);
};

struct j_javax_microedition_lcdui_Image : j_java_lang_Object {
    JRT_CLASS("javax/microedition/lcdui/Image")
    midp::ImagePtr img;
    static jobj wrap(midp::ImagePtr p);
    static jobj m_createImage__ABII_LImage(jobj data, int32_t off, int32_t len);
    static jobj m_createImage__LImageIIIII_LImage(jobj src, int32_t x, int32_t y, int32_t w, int32_t h, int32_t t);
    static jobj m_createImage__LString_LImage(jobj name);
    static jobj m_createRGBImage__AIIIZ_LImage(jobj rgb, int32_t w, int32_t h, int32_t alpha);
    virtual int32_t m_getWidth___I() { return img ? img->getWidth() : 0; }
    virtual int32_t m_getHeight___I() { return img ? img->getHeight() : 0; }
    virtual void m_getRGB__AIIIIIII_V(jobj out, int32_t off, int32_t scan, int32_t x, int32_t y, int32_t w, int32_t h);
};

struct j_javax_microedition_lcdui_Graphics : j_java_lang_Object {
    JRT_CLASS("javax/microedition/lcdui/Graphics")
    midp::Graphics g;
    virtual void m_drawArc__IIIIII_V(int32_t x, int32_t y, int32_t w, int32_t h, int32_t s, int32_t a) { g.drawArc(x, y, w, h, s, a); }
    virtual void m_fillArc__IIIIII_V(int32_t x, int32_t y, int32_t w, int32_t h, int32_t s, int32_t a) { g.fillArc(x, y, w, h, s, a); }
    virtual void m_drawImage__LImageIII_V(jobj img, int32_t x, int32_t y, int32_t anchor);
    virtual void m_drawRegion__LImageIIIIIIII_V(jobj img, int32_t sx, int32_t sy, int32_t w, int32_t h, int32_t t, int32_t x, int32_t y, int32_t anchor);
    virtual void m_drawLine__IIII_V(int32_t a, int32_t b, int32_t c, int32_t d) { g.drawLine(a, b, c, d); }
    virtual void m_drawRect__IIII_V(int32_t x, int32_t y, int32_t w, int32_t h) { g.drawRect(x, y, w, h); }
    virtual void m_fillRect__IIII_V(int32_t x, int32_t y, int32_t w, int32_t h) { g.fillRect(x, y, w, h); }
    virtual void m_fillRoundRect__IIIIII_V(int32_t x, int32_t y, int32_t w, int32_t h, int32_t aw, int32_t ah);
    virtual void m_drawString__LStringIII_V(jobj s, int32_t x, int32_t y, int32_t anchor);
    virtual int32_t m_getClipX___I() { return g.getClipX(); }
    virtual int32_t m_getClipY___I() { return g.getClipY(); }
    virtual int32_t m_getClipWidth___I() { return g.getClipWidth(); }
    virtual int32_t m_getClipHeight___I() { return g.getClipHeight(); }
    virtual void m_fillTriangle__IIIIII_V(int32_t a, int32_t b, int32_t c, int32_t d, int32_t e, int32_t f) { g.fillTriangle(a, b, c, d, e, f); }
    virtual void m_drawRGB__AIIIIIIIZ_V(jobj rgb, int32_t off, int32_t scan, int32_t x, int32_t y, int32_t w, int32_t h, int32_t alpha);
    virtual void m_setClip__IIII_V(int32_t x, int32_t y, int32_t w, int32_t h) { g.setClip(x, y, w, h); }
    virtual void m_setColor__III_V(int32_t r, int32_t gg, int32_t b) { g.setColor(r, gg, b); }
    virtual void m_setColor__I_V(int32_t c) { g.setColor(c); }
    virtual void m_setFont__LFont_V(jobj) {}
    virtual void m_setStrokeStyle__I_V(int32_t) {}
};

struct j_javax_microedition_lcdui_Canvas : j_javax_microedition_lcdui_Displayable {
    JRT_CLASS("javax/microedition/lcdui/Canvas")
    bool repaint_pending = false;
    void m_init___V() {}
    virtual void m_repaint___V() { repaint_pending = true; }
    virtual void m_serviceRepaints___V();
    virtual void m_setFullScreenMode__Z_V(int32_t) {}
    // Overridden by the game:
    virtual void m_paint__LGraphics_V(jobj) {}
    virtual void m_keyPressed__I_V(int32_t) {}
    virtual void m_keyReleased__I_V(int32_t) {}
    virtual void m_keyRepeated__I_V(int32_t) {}
    virtual void m_showNotify___V() {}
    virtual void m_hideNotify___V() {}
    virtual void m_sizeChanged__II_V(int32_t, int32_t) {}
    void shown(bool on) override;
};

namespace javax_game {}
struct j_javax_microedition_lcdui_game_GameCanvas : j_javax_microedition_lcdui_Canvas {
    JRT_CLASS("javax/microedition/lcdui/game/GameCanvas")
    jobj graphics;  // the off-screen Graphics
    gfx::DisplayList back;
    // Where the last two flushGraphics frames start in `back` (commands, vertices).
    size_t frame_cmd = 0, frame_vert = 0, prev_cmd = 0, prev_vert = 0;
    size_t frame_keep = 0;  // back.keep.size() when this frame began: its own image owners follow
    uint32_t frame_resets = 0;
    int copies = 0;  // identical frames in a row at the end of `back`
    void drop_repeated_frame();
    int32_t key_states = 0, latched = 0;
    void m_init__Z_V(int32_t suppress);
    int32_t m_getWidth___I() override;
    int32_t m_getHeight___I() override;
    virtual int32_t m_getKeyStates___I();
    virtual jobj m_getGraphics___LGraphics();
    virtual void m_flushGraphics___V();
    void m_setFullScreenMode__Z_V(int32_t) override {}
};

struct j_javax_microedition_lcdui_Item : j_java_lang_Object {
    JRT_CLASS("javax/microedition/lcdui/Item")
    virtual void m_setLayout__I_V(int32_t) {}
};
struct j_javax_microedition_lcdui_Form : j_javax_microedition_lcdui_Displayable {
    JRT_CLASS("javax/microedition/lcdui/Form")
    std::vector<jobj> items;
    void m_init__LString_V(jobj) {}
    virtual int32_t m_append__LString_I(jobj s);
    virtual jobj m_get__I_LItem(int32_t i);
    virtual void m_set__ILItem_V(int32_t i, jobj it);
};
struct j_javax_microedition_lcdui_AlertType : j_java_lang_Object {
    JRT_CLASS("javax/microedition/lcdui/AlertType")
    static jobj f_ERROR__LAlertType;
    virtual int32_t m_playSound__LDisplay_Z(jobj) { return 0; }
};

struct j_javax_microedition_lcdui_game_Layer : j_java_lang_Object {
    JRT_CLASS("javax/microedition/lcdui/game/Layer")
    int32_t x = 0, y = 0, w = 0, h = 0;
    bool visible = true;
    virtual int32_t m_getWidth___I() { return w; }
    virtual int32_t m_getHeight___I() { return h; }
    virtual void m_setPosition__II_V(int32_t nx, int32_t ny) { x = nx; y = ny; }
    virtual void m_paint__LGraphics_V(jobj) {}
};
struct j_javax_microedition_lcdui_game_Sprite : j_javax_microedition_lcdui_game_Layer {
    JRT_CLASS("javax/microedition/lcdui/game/Sprite")
    jobj image;
    // fw / fh: the untransformed frame; w / h (Layer) the transformed bounds at x / y.
    int32_t frame = 0, count = 1, cols = 1, fw = 0, fh = 0, ref_x = 0, ref_y = 0, transform = 0;
    void m_init__LImageII_V(jobj img, int32_t fw, int32_t fh);
    void m_init__LImage_V(jobj img);
    virtual int32_t m_getFrame___I() { return frame; }
    virtual int32_t m_getRawFrameCount___I() { return count; }
    virtual void m_defineReferencePixel__II_V(int32_t rx, int32_t ry) { ref_x = rx; ref_y = ry; }
    virtual void m_nextFrame___V() { frame = (frame + 1) % count; }
    void m_paint__LGraphics_V(jobj g) override;
    virtual void m_setFrame__I_V(int32_t f);
    virtual void m_setRefPixelPosition__II_V(int32_t px, int32_t py);
    virtual void m_setTransform__I_V(int32_t t);
    // The reference pixel inside the transformed bounds (MIDP reference implementation).
    void transformed_ref(int32_t t, int32_t& rx, int32_t& ry) const;
};
struct j_javax_microedition_lcdui_game_TiledLayer : j_javax_microedition_lcdui_game_Layer {
    JRT_CLASS("javax/microedition/lcdui/game/TiledLayer")
    jobj image;
    int32_t cols = 0, rows = 0, cw = 0, ch = 0;
    std::vector<int32_t> cells;
    void m_init__IILImageII_V(int32_t c, int32_t r, jobj img, int32_t tw, int32_t th);
    virtual int32_t m_getCellWidth___I() { return cw; }
    virtual int32_t m_getCellHeight___I() { return ch; }
    virtual int32_t m_getColumns___I() { return cols; }
    virtual int32_t m_getRows___I() { return rows; }
    virtual void m_fillCells__IIIII_V(int32_t c, int32_t r, int32_t nc, int32_t nr, int32_t tile);
    virtual void m_setCell__III_V(int32_t c, int32_t r, int32_t tile);
    void m_paint__LGraphics_V(jobj g) override;
};

// ======================================================================= MIDP: rms, media, io
struct j_javax_microedition_rms_RecordStore : j_java_lang_Object {
    JRT_CLASS("javax/microedition/rms/RecordStore")
    std::string name;
    std::vector<std::vector<uint8_t>> records;  // id = index + 1
    bool open = false;
    bool save() const;  // false: nothing changed on disk
    static jobj m_openRecordStore__LStringZ_LRecordStore(jobj name, int32_t create);
    static void m_deleteRecordStore__LString_V(jobj name);
    virtual int32_t m_addRecord__ABII_I(jobj data, int32_t off, int32_t len);
    virtual int32_t m_getNextRecordID___I() { return int32_t(records.size()) + 1; }
    virtual jobj m_getRecord__I_AB(int32_t id);
    virtual void m_closeRecordStore___V() { open = false; }
};

struct j_javax_microedition_media_Control : jrt::Interface {
    static inline bool jinited = false;
    static void jclinit() {}
};
struct j_javax_microedition_media_Controllable : jrt::Interface {
    static inline bool jinited = false;
    static void jclinit() {}
    virtual jobj m_getControl__LString_LControl(jobj type) = 0;
};
struct j_javax_microedition_media_PlayerListener : jrt::Interface {
    static inline bool jinited = false;
    static void jclinit() {}
    virtual void m_playerUpdate__LPlayerLStringLObject_V(jobj p, jobj event, jobj data) = 0;
};
struct j_javax_microedition_media_Player : j_javax_microedition_media_Controllable {
    static inline bool jinited = false;
    static void jclinit() {}
    virtual int32_t m_getState___I() = 0;
    virtual int64_t m_setMediaTime__J_J(int64_t t) = 0;
    virtual void m_addPlayerListener__LPlayerListener_V(jobj l) = 0;
    virtual void m_close___V() = 0;
    virtual void m_deallocate___V() = 0;
    virtual void m_prefetch___V() = 0;
    virtual void m_realize___V() = 0;
    virtual void m_setLoopCount__I_V(int32_t n) = 0;
    virtual void m_start___V() = 0;
    virtual void m_stop___V() = 0;
};
struct j_javax_microedition_media_control_VolumeControl : j_javax_microedition_media_Control {
    static inline bool jinited = false;
    static void jclinit() {}
    virtual int32_t m_getLevel___I() = 0;
    virtual int32_t m_setLevel__I_I(int32_t l) = 0;
    virtual void m_setMute__Z_V(int32_t m) = 0;
};
struct j_javax_microedition_media_control_VideoControl : j_javax_microedition_media_Control {
    static inline bool jinited = false;
    static void jclinit() {}
    virtual jobj m_getSnapshot__LString_AB(jobj) = 0;
    virtual jobj m_initDisplayMode__ILObject_LObject(int32_t, jobj) = 0;
    virtual void m_setDisplaySize__II_V(int32_t, int32_t) = 0;
};
struct j_javax_microedition_media_Manager : j_java_lang_Object {
    JRT_CLASS("javax/microedition/media/Manager")
    static jobj m_createPlayer__LInputStreamLString_LPlayer(jobj in, jobj type);
    static jobj m_createPlayer__LString_LPlayer(jobj locator);
};
namespace audio { struct Clip; }
namespace jrt {
// Delivers queued PlayerListener events (started, stopped, endOfMedia, closed, volumeChanged).
// Call on the main thread with the jrt lock held; the audio thread only queues end-of-media.
void media_pump();
// Decodes an AMR / WAV clip ahead of its first play (the player for the same bytes reuses it);
// false for other content.
bool media_preload(const std::vector<uint8_t>& data);
// The decoded clip of AMR / WAV bytes (the players' shared one; decoded now if new); null on error.
std::shared_ptr<const audio::Clip> media_clip(const std::vector<uint8_t>& data);
}

struct j_javax_microedition_io_Connection : jrt::Interface {
    static inline bool jinited = false;
    static void jclinit() {}
    virtual void m_close___V() {}
};
// RallyMaster Pro's online scores call these through the interfaces HttpConnection extends. There
// is no network (Connector.open throws ConnectionNotFoundException), so no object implements them.
struct j_javax_microedition_io_InputConnection : j_javax_microedition_io_Connection {
    static inline bool jinited = false;
    static void jclinit() {}
    virtual jobj m_openDataInputStream___LDataInputStream() = 0;
};
struct j_javax_microedition_io_OutputConnection : j_javax_microedition_io_Connection {
    static inline bool jinited = false;
    static void jclinit() {}
    virtual jobj m_openOutputStream___LOutputStream() = 0;
};
struct j_javax_microedition_io_ContentConnection : j_javax_microedition_io_Connection {
    static inline bool jinited = false;
    static void jclinit() {}
    virtual int64_t m_getLength___J() = 0;
};
struct j_javax_microedition_io_HttpConnection : j_javax_microedition_io_Connection {
    static inline bool jinited = false;
    static void jclinit() {}
    virtual int32_t m_getResponseCode___I() = 0;
    virtual int64_t m_getLength___J() = 0;
    virtual jobj m_openDataInputStream___LDataInputStream() = 0;
    virtual jobj m_openOutputStream___LOutputStream() = 0;
    virtual void m_close___V() = 0;
};
struct j_javax_microedition_io_Connector : j_java_lang_Object {
    JRT_CLASS("javax/microedition/io/Connector")
    static jobj m_open__LStringI_LConnection(jobj name, int32_t mode);
    static jobj m_open__LString_LConnection(jobj name);
};
struct j_javax_wireless_messaging_Message : jrt::Interface {
    static inline bool jinited = false;
    static void jclinit() {}
};
struct j_javax_wireless_messaging_TextMessage : j_javax_wireless_messaging_Message {
    static inline bool jinited = false;
    static void jclinit() {}
    virtual void m_setAddress__LString_V(jobj) = 0;
    virtual void m_setPayloadText__LString_V(jobj) = 0;
};
struct j_javax_wireless_messaging_MessageConnection : j_javax_microedition_io_Connection {
    static inline bool jinited = false;
    static void jclinit() {}
    virtual jobj m_newMessage__LString_LMessage(jobj) = 0;
    virtual void m_close___V() = 0;
    virtual void m_send__LMessage_V(jobj) = 0;
};

struct j_com_nokia_mid_ui_DeviceControl : j_java_lang_Object {
    JRT_CLASS("com/nokia/mid/ui/DeviceControl")
    static void m_setLights__II_V(int32_t, int32_t) {}
};

// ======================================================================= Mascot Capsule micro3D v3
struct j_com_mascotcapsule_micro3d_v3_Vector3D : j_java_lang_Object {
    JRT_CLASS("com/mascotcapsule/micro3d/v3/Vector3D")
    int32_t f_x__I = 0, f_y__I = 0, f_z__I = 0;
    void m_init___V() {}
    void m_init__III_V(int32_t x, int32_t y, int32_t z) { f_x__I = x; f_y__I = y; f_z__I = z; }
    virtual void m_set__III_V(int32_t x, int32_t y, int32_t z) { f_x__I = x; f_y__I = y; f_z__I = z; }
    virtual void m_set__LVector3D_V(jobj v);
    virtual void m_unit___V();
};
struct j_com_mascotcapsule_micro3d_v3_AffineTrans : j_java_lang_Object {
    JRT_CLASS("com/mascotcapsule/micro3d/v3/AffineTrans")
    int32_t f_m00__I = 4096, f_m01__I = 0, f_m02__I = 0, f_m03__I = 0;
    int32_t f_m10__I = 0, f_m11__I = 4096, f_m12__I = 0, f_m13__I = 0;
    int32_t f_m20__I = 0, f_m21__I = 0, f_m22__I = 4096, f_m23__I = 0;
    void m_init___V() {}
    m3d::AffineTrans value() const;
    void assign(const int32_t* m);
    virtual void m_lookAt__LVector3DLVector3DLVector3D_V(jobj pos, jobj look, jobj up);
    virtual void m_mul__LAffineTransLAffineTrans_V(jobj a, jobj b);
    virtual void m_mul__LAffineTrans_V(jobj a);
    virtual void m_rotationX__I_V(int32_t a);
    virtual void m_rotationY__I_V(int32_t a);
    virtual void m_rotationZ__I_V(int32_t a);
    virtual void m_setIdentity___V();
    virtual void m_setRotationZ__I_V(int32_t a);
    virtual void m_set__AI_V(jobj a);
    virtual void m_set__LAffineTrans_V(jobj a);
};
struct j_com_mascotcapsule_micro3d_v3_Light : j_java_lang_Object {
    JRT_CLASS("com/mascotcapsule/micro3d/v3/Light")
    m3d::Light light;
    void m_init___V() {}
    void m_init__LVector3DII_V(jobj dir, int32_t di, int32_t amb);
    virtual void m_setAmbIntensity__I_V(int32_t i) { light.amb_ = i; }
    virtual void m_setAmbientIntensity__I_V(int32_t i) { light.amb_ = i; }
    virtual void m_setDirIntensity__I_V(int32_t i) { light.dir_i_ = i; }
    virtual void m_setDirection__LVector3D_V(jobj d);
};
struct j_com_mascotcapsule_micro3d_v3_Texture : j_java_lang_Object {
    JRT_CLASS("com/mascotcapsule/micro3d/v3/Texture")
    std::shared_ptr<m3d::TextureM> tex;
    void m_init__ABZ_V(jobj data, int32_t for_model);
    void m_init__LStringZ_V(jobj name, int32_t for_model);
    virtual void m_dispose___V() {}
};
struct j_com_mascotcapsule_micro3d_v3_Effect3D : j_java_lang_Object {
    JRT_CLASS("com/mascotcapsule/micro3d/v3/Effect3D")
    jobj light, sphere;
    int32_t shading = 0;
    bool semi = true;
    void m_init___V() {}
    void m_init__LLightIZLTexture_V(jobj l, int32_t sh, int32_t semi_, jobj tex) { light = l; shading = sh; semi = semi_ != 0; sphere = tex; }
    m3d::Effect3D value() const;
    virtual jobj m_getLight___LLight() { return light; }
    virtual void m_setLight__LLight_V(jobj l) { light = l; }
    virtual void m_setSemiTransparentEnabled__Z_V(int32_t b) { semi = b != 0; }
    virtual void m_setTransparency__Z_V(int32_t b) { semi = b != 0; }
};
struct j_com_mascotcapsule_micro3d_v3_ActionTable : j_java_lang_Object {
    JRT_CLASS("com/mascotcapsule/micro3d/v3/ActionTable")
    std::shared_ptr<m3d::ActionTableM> table;
    void m_init__AB_V(jobj data);
    void m_init__LString_V(jobj name);
    virtual int32_t m_getNumFrames__I_I(int32_t a) { return table ? table->getNumFrames(a) : 0; }
    virtual void m_dispose___V() {}
};
struct j_com_mascotcapsule_micro3d_v3_Figure : j_java_lang_Object {
    JRT_CLASS("com/mascotcapsule/micro3d/v3/Figure")
    std::shared_ptr<m3d::FigureM> fig;
    std::vector<jobj> textures;  // keeps the Java Texture objects alive
    void m_init__AB_V(jobj data);
    void m_init__LString_V(jobj name);
    virtual void m_dispose___V() {}
    virtual void m_setPosture__LActionTableII_V(jobj t, int32_t a, int32_t f);
    virtual void m_setTexture__ALTexture_V(jobj arr);
    virtual void m_setTexture__LTexture_V(jobj t);
};
struct j_com_mascotcapsule_micro3d_v3_FigureLayout : j_java_lang_Object {
    JRT_CLASS("com/mascotcapsule/micro3d/v3/FigureLayout")
    m3d::FigureLayout layout;
    void m_init___V() {}
    virtual void m_setAffineTrans__LAffineTrans_V(jobj a);
    virtual void m_setCenter__II_V(int32_t x, int32_t y) { layout.setCenter(x, y); }
    virtual void m_setParallelSize__II_V(int32_t w, int32_t h) { layout.setParallelSize(w, h); }
    virtual void m_setPerspective__IIII_V(int32_t n, int32_t f, int32_t w, int32_t h) { layout.setPerspective(n, f, w, h); }
    virtual void m_setPerspective__III_V(int32_t n, int32_t f, int32_t a) { layout.setPerspective(n, f, a); }
};
struct j_com_mascotcapsule_micro3d_v3_Graphics3D : j_java_lang_Object {
    JRT_CLASS("com/mascotcapsule/micro3d/v3/Graphics3D")
    m3d::Graphics3D g3d;
    jobj target;
    void m_init___V() {}
    virtual void m_bind__LGraphics_V(jobj g);
    virtual void m_release__LGraphics_V(jobj g);
    virtual void m_flush___V() { g3d.flush(); }
    virtual void m_renderFigure__LFigureIILFigureLayoutLEffect3D_V(jobj fig, int32_t x, int32_t y, jobj layout, jobj effect);
    virtual void m_drawFigure__LFigureIILFigureLayoutLEffect3D_V(jobj fig, int32_t x, int32_t y, jobj layout, jobj effect);
    virtual void m_renderPrimitives__LTextureIILFigureLayoutLEffect3DIIAIAIAIAI_V(jobj tex, int32_t x, int32_t y, jobj layout, jobj effect,
        int32_t cmd, int32_t num, jobj v, jobj n, jobj t, jobj c);
    virtual void m_drawCommandList__ALTextureIILFigureLayoutLEffect3DAI_V(jobj texs, int32_t x, int32_t y, jobj layout, jobj effect, jobj cmds);
};
struct j_com_mascotcapsule_micro3d_v3_Util3D : j_java_lang_Object {
    JRT_CLASS("com/mascotcapsule/micro3d/v3/Util3D")
    static int32_t m_sin__I_I(int32_t a);
    static int32_t m_cos__I_I(int32_t a) { return m_sin__I_I(a + 1024); }
};

#undef JRT_THROWABLE

// ======================================================================= host interface
// What the front end provides to the runtime and what it reads back.
namespace jrt {
struct Host {
    // Resources from the JAR (raw bytes, as getResourceAsStream).
    virtual bool resource(const std::string& name, std::vector<uint8_t>& out) = 0;
    virtual std::string app_property(const std::string& key) = 0;
    virtual std::string save_dir() = 0;
    virtual int canvas_width() = 0;
    virtual int canvas_height() = 0;
    // A finished frame (GameCanvas.flushGraphics / Canvas.paint). Called with the lock held.
    virtual void present(const gfx::DisplayList& frame) = 0;
    virtual void vibrate(int ms) = 0;
    virtual void quit() = 0;
    virtual ~Host() = default;
};
void set_host(Host* h);
Host& host();
jobj current_displayable();
// Texture packs on or off (Graphics3D::hd_textures) for every texture made so far; with the lock.
void apply_texture_packs();
}
