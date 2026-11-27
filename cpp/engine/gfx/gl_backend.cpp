#include "gfx/gl_backend.hpp"
#include "core/prof.hpp"

#if defined(__vita__)
#include <vitaGL.h>
#elif defined(FL_GLES2)
#include <SDL_opengles2.h>
#else
#include <SDL_opengl.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <vector>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_FUNC_ADD
#define GL_FUNC_ADD 0x8006
#endif
#ifndef GL_FUNC_REVERSE_SUBTRACT
#define GL_FUNC_REVERSE_SUBTRACT 0x800B
#endif

#if defined(_WIN32)
#define FL_APIENTRY __stdcall
#else
#define FL_APIENTRY
#endif

namespace gfx {

namespace {
// Entry points beyond GL 1.1, loaded at run time (desktop opengl32 exports only 1.1).
using PBlendEq = void(FL_APIENTRY*)(GLenum);
PBlendEq p_blend_equation = nullptr;

void set_blend_equation(GLenum m) {
#if defined(__vita__)
    glBlendEquation(m);
#else
    if (p_blend_equation) p_blend_equation(m);
#endif
}

// Framebuffer objects (GL 3.0 / ARB_framebuffer_object, GLES2 core, vitaGL), for the
// sharp-bilinear scale. Missing on old desktop drivers: the frame is then drawn directly.
using PGenFb = void(FL_APIENTRY*)(GLsizei, GLuint*);
using PBindFb = void(FL_APIENTRY*)(GLenum, GLuint);
using PFbTex = void(FL_APIENTRY*)(GLenum, GLenum, GLenum, GLuint, GLint);
using PCheckFb = GLenum(FL_APIENTRY*)(GLenum);
using PDelFb = void(FL_APIENTRY*)(GLsizei, const GLuint*);
using PRbStorage = void(FL_APIENTRY*)(GLenum, GLenum, GLsizei, GLsizei);
using PFbRb = void(FL_APIENTRY*)(GLenum, GLenum, GLenum, GLuint);
PGenFb p_gen_fb = nullptr;
PBindFb p_bind_fb = nullptr;
PFbTex p_fb_tex = nullptr;
PCheckFb p_check_fb = nullptr;
PDelFb p_del_fb = nullptr;
// The offscreen frame needs its own depth buffer: the games draw 3D with depth test and write.
PGenFb p_gen_rb = nullptr;
PBindFb p_bind_rb = nullptr;
PRbStorage p_rb_storage = nullptr;
PFbRb p_fb_rb = nullptr;
PDelFb p_del_rb = nullptr;
// Multisample offscreen frame with its resolve (GL 3.0 / ARB_framebuffer_object, GLES 3.0).
using PRbStorageMs = void(FL_APIENTRY*)(GLenum, GLsizei, GLenum, GLsizei, GLsizei);
using PBlitFb = void(FL_APIENTRY*)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
PRbStorageMs p_rb_storage_ms = nullptr;
PBlitFb p_blit_fb = nullptr;
constexpr GLenum kFramebuffer = 0x8D40, kColor0 = 0x8CE0, kFbComplete = 0x8CD5;
constexpr GLenum kRenderbuffer = 0x8D41, kDepthAttachment = 0x8D00, kDepth16 = 0x81A5;
constexpr GLenum kReadFramebuffer = 0x8CA8, kDrawFramebuffer = 0x8CA9, kRgba8 = 0x8058;

void load_fbo(void* (*get_proc)(const char*)) {
#if defined(__vita__)
    (void)get_proc;
    p_gen_fb = glGenFramebuffers;
    p_bind_fb = glBindFramebuffer;
    p_fb_tex = glFramebufferTexture2D;
    p_check_fb = glCheckFramebufferStatus;
    p_del_fb = glDeleteFramebuffers;
    p_gen_rb = glGenRenderbuffers;
    p_bind_rb = glBindRenderbuffer;
    p_rb_storage = glRenderbufferStorage;
    p_fb_rb = glFramebufferRenderbuffer;
    p_del_rb = glDeleteRenderbuffers;
#else
    if (!get_proc) return;
    p_gen_fb = reinterpret_cast<PGenFb>(get_proc("glGenFramebuffers"));
    p_bind_fb = reinterpret_cast<PBindFb>(get_proc("glBindFramebuffer"));
    p_fb_tex = reinterpret_cast<PFbTex>(get_proc("glFramebufferTexture2D"));
    p_check_fb = reinterpret_cast<PCheckFb>(get_proc("glCheckFramebufferStatus"));
    p_del_fb = reinterpret_cast<PDelFb>(get_proc("glDeleteFramebuffers"));
    p_gen_rb = reinterpret_cast<PGenFb>(get_proc("glGenRenderbuffers"));
    p_bind_rb = reinterpret_cast<PBindFb>(get_proc("glBindRenderbuffer"));
    p_rb_storage = reinterpret_cast<PRbStorage>(get_proc("glRenderbufferStorage"));
    p_fb_rb = reinterpret_cast<PFbRb>(get_proc("glFramebufferRenderbuffer"));
    p_del_rb = reinterpret_cast<PDelFb>(get_proc("glDeleteRenderbuffers"));
    p_rb_storage_ms = reinterpret_cast<PRbStorageMs>(get_proc("glRenderbufferStorageMultisample"));
    p_blit_fb = reinterpret_cast<PBlitFb>(get_proc("glBlitFramebuffer"));
#endif
}

bool has_blend_equation() {
#if defined(__vita__)
    return true;
#else
    return p_blend_equation != nullptr;
#endif
}

std::vector<uint8_t> to_rgba(const TextureSource& src) {
    std::vector<uint8_t> rgba(size_t(src.width) * size_t(src.height) * 4);
    for (size_t i = 0; i < size_t(src.width) * size_t(src.height); ++i) {
        uint32_t c = src.argb[i];
        rgba[i * 4] = uint8_t(c >> 16);
        rgba[i * 4 + 1] = uint8_t(c >> 8);
        rgba[i * 4 + 2] = uint8_t(c);
        rgba[i * 4 + 3] = uint8_t(c >> 24);
    }
    return rgba;
}

// Per-command state shared by both paths. Returns false when the command cannot be drawn.
bool apply_state(const Cmd& c) {
    if (c.depth) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    glDepthMask(c.depth_write ? GL_TRUE : GL_FALSE);
    glDepthFunc(c.depth_always ? GL_ALWAYS : c.depth_equal ? GL_EQUAL : GL_LEQUAL);
    if (c.depth_bias) {
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-1.0f, -1.0f);
    } else {
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    switch (c.blend) {
    case Blend::None: glDisable(GL_BLEND); break;
    case Blend::Alpha:
    case Blend::Half:
        glEnable(GL_BLEND);
        set_blend_equation(GL_FUNC_ADD);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        break;
    case Blend::Add:
        glEnable(GL_BLEND);
        set_blend_equation(GL_FUNC_ADD);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        break;
    case Blend::Sub:
        if (!has_blend_equation()) return false;
        glEnable(GL_BLEND);
        set_blend_equation(GL_FUNC_REVERSE_SUBTRACT);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        break;
    }
    return true;
}
} // namespace

#if defined(FL_GL_SHADERS)
// ---------------------------------------------------------------- shader path (GLES2 / GL 2.0)
namespace {
struct Fn {
    GLuint(FL_APIENTRY* CreateShader)(GLenum);
    void(FL_APIENTRY* ShaderSource)(GLuint, GLsizei, const char* const*, const GLint*);
    void(FL_APIENTRY* CompileShader)(GLuint);
    void(FL_APIENTRY* GetShaderiv)(GLuint, GLenum, GLint*);
    void(FL_APIENTRY* GetShaderInfoLog)(GLuint, GLsizei, GLsizei*, char*);
    GLuint(FL_APIENTRY* CreateProgram)();
    void(FL_APIENTRY* AttachShader)(GLuint, GLuint);
    void(FL_APIENTRY* BindAttribLocation)(GLuint, GLuint, const char*);
    void(FL_APIENTRY* LinkProgram)(GLuint);
    void(FL_APIENTRY* GetProgramiv)(GLuint, GLenum, GLint*);
    void(FL_APIENTRY* UseProgram)(GLuint);
    GLint(FL_APIENTRY* GetUniformLocation)(GLuint, const char*);
    void(FL_APIENTRY* Uniform1i)(GLint, GLint);
    void(FL_APIENTRY* Uniform2f)(GLint, GLfloat, GLfloat);
    void(FL_APIENTRY* Uniform4f)(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
    void(FL_APIENTRY* EnableVertexAttribArray)(GLuint);
    void(FL_APIENTRY* DisableVertexAttribArray)(GLuint);
    void(FL_APIENTRY* VertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*);
    void(FL_APIENTRY* ActiveTexture)(GLenum);
} fn;

const char* VS =
    "attribute vec4 a_pos;\n"
    "attribute vec2 a_uv;\n"
    "attribute vec4 a_col;\n"
    "uniform vec2 u_fog_range;\n"  // haze start, 1 / (end - start), in camera depth (w)
    "varying vec2 v_uv;\n"
    "varying vec4 v_col;\n"
    "varying float v_fog;\n"
    "void main() {\n"
    "  v_uv = a_uv; v_col = a_col; gl_Position = a_pos;\n"
    "  v_fog = clamp((a_pos.w - u_fog_range.x) * u_fog_range.y, 0.0, 1.0);\n"
    "}\n";
const char* FS =
    "#ifdef GL_ES\nprecision mediump float;\n#endif\n"
    "uniform sampler2D u_tex;\n"
    "uniform int u_use_tex;\n"
    "uniform int u_alpha_test;\n"
    "uniform int u_fog;\n"         // 0 off, 1 towards the sky picture, 2 fade out (add / sub)
    "uniform sampler2D u_sky;\n"
    "uniform vec4 u_view;\n"       // viewport x, y, 1/w, 1/h in window pixels
    "varying vec2 v_uv;\n"
    "varying vec4 v_col;\n"
    "varying float v_fog;\n"
    "void main() {\n"
    "  vec4 c = v_col;\n"
    "  if (u_use_tex != 0) c *= texture2D(u_tex, v_uv);\n"
    "  if (u_alpha_test != 0 && c.a < 0.5) discard;\n"
    "  if (u_fog == 1) {\n"
    "    vec2 s = (gl_FragCoord.xy - u_view.xy) * u_view.zw;\n"
    "    c.rgb = mix(c.rgb, texture2D(u_sky, vec2(s.x, 1.0 - s.y)).rgb, v_fog);\n"
    "  } else if (u_fog == 2) c.rgb *= 1.0 - v_fog;\n"
    "  gl_FragColor = c;\n"
    "}\n";

GLuint compile(GLenum type, const char* src) {
    GLuint s = fn.CreateShader(type);
    fn.ShaderSource(s, 1, &src, nullptr);
    fn.CompileShader(s);
    GLint ok = 0;
    fn.GetShaderiv(s, 0x8B81 /*GL_COMPILE_STATUS*/, &ok);
    if (!ok) {
        char log[512] = {};
        fn.GetShaderInfoLog(s, sizeof log, nullptr, log);
        std::fprintf(stderr, "shader: %s\n", log);
    }
    return s;
}
} // namespace

const char* GLBackend::name() { return "GLSL"; }

bool GLBackend::init(void* (*get_proc)(const char*)) {
    if (!get_proc) return false;
#define LOAD(n) fn.n = reinterpret_cast<decltype(fn.n)>(get_proc("gl" #n)); if (!fn.n) { std::fprintf(stderr, "missing gl" #n "\n"); return false; }
    LOAD(CreateShader) LOAD(ShaderSource) LOAD(CompileShader) LOAD(GetShaderiv) LOAD(GetShaderInfoLog)
    LOAD(CreateProgram) LOAD(AttachShader) LOAD(BindAttribLocation) LOAD(LinkProgram) LOAD(GetProgramiv)
    LOAD(UseProgram) LOAD(GetUniformLocation) LOAD(Uniform1i) LOAD(Uniform2f) LOAD(Uniform4f) LOAD(EnableVertexAttribArray)
    LOAD(DisableVertexAttribArray) LOAD(VertexAttribPointer) LOAD(ActiveTexture)
#undef LOAD
    p_blend_equation = reinterpret_cast<PBlendEq>(get_proc("glBlendEquation"));
    load_fbo(get_proc);
    GLuint vs = compile(0x8B31 /*GL_VERTEX_SHADER*/, VS), fs = compile(0x8B30 /*GL_FRAGMENT_SHADER*/, FS);
    program_ = fn.CreateProgram();
    fn.AttachShader(program_, vs);
    fn.AttachShader(program_, fs);
    fn.BindAttribLocation(program_, 0, "a_pos");
    fn.BindAttribLocation(program_, 1, "a_uv");
    fn.BindAttribLocation(program_, 2, "a_col");
    fn.LinkProgram(program_);
    GLint ok = 0;
    fn.GetProgramiv(program_, 0x8B82 /*GL_LINK_STATUS*/, &ok);
    if (!ok) { std::fprintf(stderr, "GL program link failed\n"); return false; }
    u_tex_ = fn.GetUniformLocation(program_, "u_tex");
    u_use_tex_ = fn.GetUniformLocation(program_, "u_use_tex");
    u_alpha_test_ = fn.GetUniformLocation(program_, "u_alpha_test");
    u_fog_ = fn.GetUniformLocation(program_, "u_fog");
    u_fog_range_ = fn.GetUniformLocation(program_, "u_fog_range");
    u_sky_ = fn.GetUniformLocation(program_, "u_sky");
    u_view_ = fn.GetUniformLocation(program_, "u_view");
    return true;
}
#else
// ---------------------------------------------------------------- fixed-function path
const char* GLBackend::name() { return "GL fixed"; }

bool GLBackend::init(void* (*get_proc)(const char*)) {
#if !defined(__vita__)
    if (get_proc) p_blend_equation = reinterpret_cast<PBlendEq>(get_proc("glBlendEquation"));
#endif
    load_fbo(get_proc);
    return true;
}
#endif

void GLBackend::purge() {
    for (auto& [id, t] : cache_) {
        GLuint n = t.name;
        glDeleteTextures(1, &n);
    }
    cache_.clear();
}

unsigned GLBackend::texture(const TextureSource& src, const Fold** fold) {
    if (fold) *fold = nullptr;
    // A source no image could have (a command outliving its texture's owner): drawn untextured,
    // never a multi-gigabyte buffer (bad_alloc on the Switch).
    if (!src.argb || src.width <= 0 || src.height <= 0 || src.width > 8192 || src.height > 8192) {
        static bool told = false;
        if (!told) std::fprintf(stderr, "texture: bad source %dx%d, skipped\n", src.width, src.height);
        told = true;
        return 0;
    }
    auto it = cache_.find(src.id);
    if (it != cache_.end() && it->second.version == src.version && it->second.filter == src.filter) {
        it->second.used = frame_;
        if (fold && it->second.fold.rows > 1) *fold = &it->second.fold;
        return it->second.name;
    }
    deep::prof::Scope prof(deep::prof::Upload);
    GLuint name = 0;
    if (it != cache_.end()) name = it->second.name;
    else glGenTextures(1, &name);
    glBindTexture(GL_TEXTURE_2D, name);
    std::vector<uint8_t> rgba = to_rgba(src);
    static const int max_size = [] {
        if (const char* s = std::getenv("FL_TEX_LIMIT")) return std::atoi(s);  // checks: a smaller GPU
        GLint m = 0;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &m);
        return m >= 64 ? int(m) : 4096;
    }();
    Fold fd;
    int tw = src.width, th = src.height;
    if (src.width > max_size && max_size > kFoldOverlap * 2) {
        fd.w = src.width; fd.h = src.height;
        fd.row_w = max_size;
        fd.step = max_size - kFoldOverlap;
        fd.rows = 1 + (src.width - max_size + fd.step - 1) / fd.step;
        fd.pitch = src.height + 2;
        if (fd.rows * fd.pitch <= max_size) {
            tw = fd.row_w; th = fd.rows * fd.pitch;
            std::vector<uint8_t> out(size_t(tw) * size_t(th) * 4, 0);
            for (int k = 0; k < fd.rows; ++k)
                for (int r = 0; r < fd.pitch; ++r) {
                    const int sy = std::min(std::max(r - 1, 0), src.height - 1);
                    const int x0 = k * fd.step, n = std::min(fd.row_w, src.width - x0);
                    std::copy_n(&rgba[(size_t(sy) * size_t(src.width) + size_t(x0)) * 4], size_t(n) * 4,
                                &out[(size_t(k * fd.pitch + r) * size_t(tw)) * 4]);
                }
            rgba.swap(out);
            std::fprintf(stderr, "texture: %dx%d folded into %d rows (GPU limit %d)\n", src.width, src.height, fd.rows, max_size);
        } else {
            fd = Fold{};
        }
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, tw, th, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    GLint f = src.filter ? GL_LINEAR : GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    Tex& t = cache_[src.id];
    t = {name, src.version, src.filter, frame_, fd};
    if (fold && fd.rows > 1) *fold = &t.fold;
    return name;
}

// Textures of images the game dropped are never drawn again (ids are not reused): free every
// texture not used for a second, or GPU memory runs out (Switch: binder BadValue 2349-0004).
void GLBackend::evict() {
    ++frame_;
    if (frame_ % 30 != 0) return;
    for (auto it = cache_.begin(); it != cache_.end();) {
        if (frame_ - it->second.used > 60) {
            GLuint n = it->second.name;
            glDeleteTextures(1, &n);
            it = cache_.erase(it);
        } else {
            ++it;
        }
    }
}

void GLBackend::clear(float r, float g, float b) {
    glDisable(GL_SCISSOR_TEST);
    glDepthMask(GL_TRUE);
    glClearColor(r, g, b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

// Sharp bilinear: when the canvas does not scale to (w, h) by a whole factor, the frame is
// drawn at the next whole multiple of the canvas into a texture and that is scaled down
// smoothly, so one-pixel lines and the games' one-pixel fonts keep an even width instead of
// nearest-neighbour's uneven columns (Vita: a 240x320 canvas at 1.7x).
void GLBackend::present(const DisplayList& list, int x, int y, int w, int h, int window_h) {
    const int cw = list.width, ch = list.height;
    const bool whole = cw > 0 && ch > 0 && w % cw == 0 && h % ch == 0 && w / cw == h / ch;
    const bool have_fbo = p_gen_fb && p_bind_fb && p_fb_tex && p_check_fb && p_del_fb && p_gen_rb && p_bind_rb &&
                          p_rb_storage && p_fb_rb && p_del_rb;
    if (whole || !sharp_scale || cw <= 0 || ch <= 0 || !have_fbo || !fbo_ok_) {
        draw(list, x, y, w, h, window_h);
        return;
    }
    const int m = std::max(1, std::min(8, std::max((w + cw - 1) / cw, (h + ch - 1) / ch)));
    const int fw = cw * m, fh = ch * m;
    if (!fbo_) {
        GLuint fb = 0, tex = 0, rb = 0;
        p_gen_fb(1, &fb);
        glGenTextures(1, &tex);
        p_gen_rb(1, &rb);
        fbo_ = fb;
        fbo_tex_ = tex;
        fbo_depth_ = rb;
    }
    if (fw != fbo_w_ || fh != fbo_h_) {
        glBindTexture(GL_TEXTURE_2D, fbo_tex_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, fw, fh, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        bool ok = false;
        for (;;) {
            while (glGetError() != GL_NO_ERROR) {}
            p_bind_rb(kRenderbuffer, fbo_depth_);
            p_rb_storage(kRenderbuffer, depth_fmt_, fw, fh);  // resized with the colour texture
            p_bind_rb(kRenderbuffer, 0);
            p_bind_fb(kFramebuffer, fbo_);
            p_fb_tex(kFramebuffer, kColor0, GL_TEXTURE_2D, fbo_tex_, 0);
            p_fb_rb(kFramebuffer, kDepthAttachment, kRenderbuffer, fbo_depth_);
            ok = p_check_fb(kFramebuffer) == kFbComplete && glGetError() == GL_NO_ERROR;
            p_bind_fb(kFramebuffer, 0);
            if (ok || depth_fmt_ == kDepth16) break;
            depth_fmt_ = kDepth16;  // no 24-bit depth here
        }
        if (!ok) {
            std::fprintf(stderr, "sharp scale: framebuffer %dx%d incomplete, drawing directly\n", fw, fh);
            fbo_ok_ = false;
            GLuint fb = fbo_, tex = fbo_tex_, rb = fbo_depth_;
            p_del_fb(1, &fb);
            glDeleteTextures(1, &tex);
            p_del_rb(1, &rb);
            fbo_ = fbo_tex_ = fbo_depth_ = 0;
            fbo_w_ = fbo_h_ = 0;
            drop_multisample();
            draw(list, x, y, w, h, window_h);
            return;
        }
        fbo_w_ = fw;
        fbo_h_ = fh;
    }
    const bool ms = offscreen_samples > 1 && multisample_target(fw, fh, offscreen_samples);
    p_bind_fb(kFramebuffer, ms ? ms_fbo_ : fbo_);
    glViewport(0, 0, fw, fh);
    glDisable(GL_SCISSOR_TEST);
    glClearColor(0, 0, 0, 1);
    glDepthMask(GL_TRUE);  // every offscreen frame starts with a clear depth, as the window does
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    draw(list, 0, 0, fw, fh, fh);
    if (ms) {  // resolve the samples into the texture the scale-down reads
        p_bind_fb(kReadFramebuffer, ms_fbo_);
        p_bind_fb(kDrawFramebuffer, fbo_);
        p_blit_fb(0, 0, fw, fh, 0, 0, fw, fh, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    p_bind_fb(kFramebuffer, 0);
    blit(fbo_tex_, x, y, w, h, window_h);
}

// The multisample frame of fw x fh with `samples` samples (colour and depth renderbuffers), made
// or remade when the size or the count changes. A driver that refuses it turns it off for good:
// the frame is then drawn single-sample into the texture as before.
bool GLBackend::multisample_target(int fw, int fh, int samples) {
    if (!ms_ok_ || !p_rb_storage_ms || !p_blit_fb) return false;
    if (ms_fbo_ && fw == ms_w_ && fh == ms_h_ && samples == ms_samples_) return true;
    if (!ms_fbo_) {
        GLuint fb = 0, rb[2] = {0, 0};
        p_gen_fb(1, &fb);
        p_gen_rb(1, &rb[0]);
        p_gen_rb(1, &rb[1]);
        ms_fbo_ = fb;
        ms_color_ = rb[0];
        ms_depth_ = rb[1];
    }
    bool ok = false;
    for (;;) {
        while (glGetError() != GL_NO_ERROR) {}
        p_bind_rb(kRenderbuffer, ms_color_);
        p_rb_storage_ms(kRenderbuffer, samples, kRgba8, fw, fh);
        p_bind_rb(kRenderbuffer, ms_depth_);
        p_rb_storage_ms(kRenderbuffer, samples, depth_fmt_, fw, fh);
        p_bind_rb(kRenderbuffer, 0);
        p_bind_fb(kFramebuffer, ms_fbo_);
        p_fb_rb(kFramebuffer, kColor0, kRenderbuffer, ms_color_);
        p_fb_rb(kFramebuffer, kDepthAttachment, kRenderbuffer, ms_depth_);
        ok = p_check_fb(kFramebuffer) == kFbComplete && glGetError() == GL_NO_ERROR;
        p_bind_fb(kFramebuffer, 0);
        if (ok || depth_fmt_ == kDepth16) break;
        depth_fmt_ = kDepth16;  // no 24-bit depth here
    }
    if (!ok) {
        std::fprintf(stderr, "sharp scale: %dx multisample framebuffer %dx%d refused, without it\n", samples, fw, fh);
        drop_multisample();
        ms_ok_ = false;
        return false;
    }
    ms_w_ = fw;
    ms_h_ = fh;
    ms_samples_ = samples;
    return true;
}

void GLBackend::drop_multisample() {
    if (!ms_fbo_) return;
    GLuint fb = ms_fbo_, rb[2] = {ms_color_, ms_depth_};
    p_del_fb(1, &fb);
    p_del_rb(2, rb);
    ms_fbo_ = ms_color_ = ms_depth_ = 0;
    ms_w_ = ms_h_ = ms_samples_ = 0;
}

// The offscreen frame onto the window rectangle (texture row 0 is the bottom).
void GLBackend::blit(unsigned tex, int x, int y, int w, int h, int window_h) {
    glViewport(x, window_h - (y + h), w, h);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    static const Vertex q[6] = {
        {-1, -1, 0, 1, 0, 0, 0xFFFFFFFFu}, {1, -1, 0, 1, 1, 0, 0xFFFFFFFFu}, {1, 1, 0, 1, 1, 1, 0xFFFFFFFFu},
        {-1, -1, 0, 1, 0, 0, 0xFFFFFFFFu}, {1, 1, 0, 1, 1, 1, 0xFFFFFFFFu}, {-1, 1, 0, 1, 0, 1, 0xFFFFFFFFu},
    };
#if defined(FL_GL_SHADERS)
    fn.UseProgram(program_);
    fn.ActiveTexture(0x84C0 /*GL_TEXTURE0*/);
    glBindTexture(GL_TEXTURE_2D, tex);
    fn.Uniform1i(u_tex_, 0);
    fn.Uniform1i(u_use_tex_, 1);
    fn.Uniform1i(u_alpha_test_, 0);
    fn.Uniform1i(u_fog_, 0);
    fn.EnableVertexAttribArray(0);
    fn.EnableVertexAttribArray(1);
    fn.EnableVertexAttribArray(2);
    fn.VertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), &q->x);
    fn.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), &q->u);
    fn.VertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), &q->rgba);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    fn.DisableVertexAttribArray(0);
    fn.DisableVertexAttribArray(1);
    fn.DisableVertexAttribArray(2);
#else
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_FOG);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(4, GL_FLOAT, sizeof(Vertex), &q->x);
    glTexCoordPointer(2, GL_FLOAT, sizeof(Vertex), &q->u);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertex), &q->rgba);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisable(GL_TEXTURE_2D);
#endif
}

void GLBackend::draw(const DisplayList& list, int x, int y, int w, int h, int window_h) {
    if (list.width <= 0 || list.height <= 0 || list.verts.empty()) return;
    const int gy = window_h - (y + h);
    glViewport(x, gy, w, h);
    glDisable(GL_CULL_FACE);
    glDepthFunc(GL_LEQUAL);
    // Scissor only when a command's clip is smaller than the frame, and set again only when it
    // changes: vitaGL emulates the scissor with the stencil and every glScissor / glEnable of it
    // draws two full-screen passes (vitaGL tests.c update_scissor_test). Set per command, the
    // menus of DEEP and GoF1 (150+ commands) spent 25-45 ms a frame in them on the Vita.
    bool sc_on = false;
    int sc[4] = {0, 0, -1, -1};
    auto clip = [&](int cx, int cy, int cw, int ch) {
        if (cx <= x && cy <= gy && cx + cw >= x + w && cy + ch >= gy + h) {
            if (sc_on) { glDisable(GL_SCISSOR_TEST); sc_on = false; }
            return;
        }
        if (cx != sc[0] || cy != sc[1] || cw != sc[2] || ch != sc[3]) {
            glScissor(cx, cy, cw, ch);
            sc[0] = cx; sc[1] = cy; sc[2] = cw; sc[3] = ch;
        }
        if (!sc_on) { glEnable(GL_SCISSOR_TEST); sc_on = true; }
    };
    glDisable(GL_SCISSOR_TEST);
    const Vertex* v = list.verts.data();

#if defined(FL_GL_SHADERS)
    fn.UseProgram(program_);
    fn.ActiveTexture(0x84C0 /*GL_TEXTURE0*/);
    fn.Uniform1i(u_tex_, 0);
    fn.EnableVertexAttribArray(0);
    fn.EnableVertexAttribArray(1);
    fn.EnableVertexAttribArray(2);
    fn.VertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), &v->x);
    fn.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), &v->u);
    fn.VertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), &v->rgba);
    const bool fog_ok = list.fog.on && list.fog.sky;
    if (fog_ok) {
        fn.ActiveTexture(0x84C1 /*GL_TEXTURE1*/);
        glBindTexture(GL_TEXTURE_2D, texture(*list.fog.sky));
        fn.ActiveTexture(0x84C0 /*GL_TEXTURE0*/);
        fn.Uniform1i(u_sky_, 1);
        fn.Uniform2f(u_fog_range_, list.fog.start, 1.0f / std::max(1.0f, list.fog.end - list.fog.start));
        fn.Uniform4f(u_view_, float(x), float(gy), 1.0f / float(w), 1.0f / float(h));
    }
    fn.Uniform1i(u_fog_, 0);
#else
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_LIGHTING);
    glShadeModel(GL_SMOOTH);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(4, GL_FLOAT, sizeof(Vertex), &v->x);
    glTexCoordPointer(2, GL_FLOAT, sizeof(Vertex), &v->u);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertex), &v->rgba);
    const bool fog_ok = list.fog.on;
    if (fog_ok) {
        glFogi(GL_FOG_MODE, GL_LINEAR);
        glFogf(GL_FOG_START, list.fog.zstart);
        glFogf(GL_FOG_END, list.fog.zend);
    }
    glDisable(GL_FOG);
#endif

    const float sx = float(w) / float(list.width), sy = float(h) / float(list.height);
    int fog_mode = 0;
    for (const Cmd& c : list.cmds) {
        if (c.count == 0) continue;
        int x0 = x + int(c.clip[0] * sx + 0.5f), x1 = x + int((c.clip[0] + c.clip[2]) * sx + 0.5f);
        int y0 = y + int(c.clip[1] * sy + 0.5f), y1 = y + int((c.clip[1] + c.clip[3]) * sy + 0.5f);
        if (c.clear_depth) {
            clip(x, gy, w, h);
            glDepthMask(GL_TRUE);
            glClear(GL_DEPTH_BUFFER_BIT);
        }
        clip(x0, window_h - y1, x1 - x0, y1 - y0);
        if (!apply_state(c)) continue;
        const Fold* fold = nullptr;
        if (c.tex) {
#if !defined(FL_GL_SHADERS)
            glEnable(GL_TEXTURE_2D);
#endif
            glBindTexture(GL_TEXTURE_2D, texture(*c.tex, &fold));
        }
#if defined(FL_GL_SHADERS)
        fn.Uniform1i(u_use_tex_, c.tex ? 1 : 0);
        fn.Uniform1i(u_alpha_test_, c.alpha_test ? 1 : 0);
        const int fm = fog_ok && c.fog ? (c.blend == Blend::Add || c.blend == Blend::Sub ? 2 : 1) : 0;
        if (fm != fog_mode) { fn.Uniform1i(u_fog_, fm); fog_mode = fm; }
#else
        if (!c.tex) glDisable(GL_TEXTURE_2D);
        if (c.alpha_test) { glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.5f); }
        else glDisable(GL_ALPHA_TEST);
        // glFog: one colour, the mean of the background; added / subtracted light fades to black.
        const int fm = fog_ok && c.fog ? (c.blend == Blend::Add || c.blend == Blend::Sub ? 2 : 1) : 0;
        if (fm != fog_mode) {
            if (fm == 0) glDisable(GL_FOG);
            else {
                uint32_t rgb = fm == 1 ? list.fog.rgb : 0;
                GLfloat col[4] = {float(rgb >> 16 & 255) / 255.0f, float(rgb >> 8 & 255) / 255.0f, float(rgb & 255) / 255.0f, 1.0f};
                glFogfv(GL_FOG_COLOR, col);
                glEnable(GL_FOG);
            }
            fog_mode = fm;
        }
#endif
        const GLenum prim = c.prim == Prim::Lines ? GL_LINES : GL_TRIANGLES;
        if (!fold) {
            glDrawArrays(prim, GLint(c.first), GLsizei(c.count));
            continue;
        }
        // Folded texture: each triangle (line) takes the row its leftmost texel falls in.
        const int g = c.prim == Prim::Lines ? 2 : 3;
        folded_.assign(v + c.first, v + c.first + c.count);
        for (size_t i = 0; i + size_t(g) <= folded_.size(); i += size_t(g)) {
            float umin = folded_[i].u;
            for (int k = 1; k < g; ++k) umin = std::min(umin, folded_[i + size_t(k)].u);
            const int row = std::min(std::max(int(std::floor(umin * float(fold->w) / float(fold->step))), 0), fold->rows - 1);
            for (int k = 0; k < g; ++k) {
                Vertex& q = folded_[i + size_t(k)];
                q.u = (q.u * float(fold->w) - float(row * fold->step)) / float(fold->row_w);
                q.v = (float(row * fold->pitch + 1) + q.v * float(fold->h)) / float(fold->rows * fold->pitch);
            }
        }
        const Vertex* f = folded_.data();
#if defined(FL_GL_SHADERS)
        fn.VertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), &f->x);
        fn.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), &f->u);
        fn.VertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), &f->rgba);
        glDrawArrays(prim, 0, GLsizei(folded_.size()));
        fn.VertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), &v->x);
        fn.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), &v->u);
        fn.VertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), &v->rgba);
#else
        glVertexPointer(4, GL_FLOAT, sizeof(Vertex), &f->x);
        glTexCoordPointer(2, GL_FLOAT, sizeof(Vertex), &f->u);
        glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertex), &f->rgba);
        glDrawArrays(prim, 0, GLsizei(folded_.size()));
        glVertexPointer(4, GL_FLOAT, sizeof(Vertex), &v->x);
        glTexCoordPointer(2, GL_FLOAT, sizeof(Vertex), &v->u);
        glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vertex), &v->rgba);
#endif
    }
    set_blend_equation(GL_FUNC_ADD);
    evict();
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
#if defined(FL_GL_SHADERS)
    fn.DisableVertexAttribArray(0);
    fn.DisableVertexAttribArray(1);
    fn.DisableVertexAttribArray(2);
#else
    glDisable(GL_FOG);
    glDisable(GL_ALPHA_TEST);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);
#endif
}

} // namespace gfx
