// DEEP entry point. Until the game classes are ported this runs an engine preview from the
// player's JAR: the title logo over the submarines and a station, with their animations.
// Left / right: turn, up / down: tilt, FIRE: next model, SOFT_RIGHT (B / Esc): quit.
#include "app/app.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

// cv.a(String): every data/ resource is wrapped except the MIDlet icon (see docs/FORMATS.md).
bool resource(const deep::Jar& jar, const std::string& name, deep::Bytes& out) {
    return deep::read_resource(jar, name, out);
}

struct Model {
    const char* mbac;
    const char* mtra;  // may be null
};
const Model MODELS[] = {
    {"data/v3d/u3", "data/v3d/u3"}, {"data/v3d/u7", "data/v3d/u7"}, {"data/v3d/station_hangar_de", "data/v3d/station_hangar_de"},
    {"data/v3d/whale_01", nullptr}, {"data/v3d/manta", nullptr}, {"data/v3d/station_habitat_ve", "data/v3d/station_habitat_ve"},
};

class DeepPreview : public app::Game {
public:
    bool init(const deep::Jar& jar, std::string& error) override {
        jar_ = &jar;
        deep::Bytes b;
        if (!resource(jar, "data/textures/deep.bmp", b) || !tex_.load(b.data(), b.size(), true)) {
            error = "data/textures/deep.bmp missing: is this a Sony Ericsson (Mascot Capsule) DEEP JAR?";
            return false;
        }
        if (resource(jar, "data/interface/logo.png", b)) logo_ = midp::Image::createImage(b.data(), b.size());
        light_ = m3d::Light(m3d::Vector3D(1134, 3929, 0), 4096, 1024);  // dg's light
        effect_ = m3d::Effect3D(&light_, 0, true, nullptr);
        return load(0, error);
    }

    void tick(long long now) override {
        if (last_ == 0) last_ = now;
        long long dt = now - last_;
        last_ = now;
        yaw_ += float(turn_) * 0.0025f * float(dt);
        pitch_ += float(tilt_) * 0.0020f * float(dt);
        if (has_act_) {
            int nf = act_.getNumFrames(0);
            frame_ = nf > 0 ? int((frame_ + dt * 65536 / 100) % nf) : 0;  // ten key frames per second
            fig_.setPosture(&act_, 0, frame_);
        }
        if (turn_ == 0 && tilt_ == 0) yaw_ += 0.0004f * float(dt);
    }

    void paint(midp::Graphics& g, m3d::Graphics3D& g3d) override {
        const int W = g.width(), H = g.height();
        g.setColor(0x06223A);
        g.fillRect(0, 0, W, H);
        // ag.g(fov, near, far): near-plane height 8192 * near * tan(fov / 2), width by aspect.
        const int fov = 1024, znear = 50, zfar = 32000;
        int h = int(8192.0 * znear * std::tan(fov / 2.0 / 4096.0 * 6.283185307179586));
        layout_.setPerspective(znear, zfar, int((long long)h * W / H), h);
        layout_.setCenter(W / 2, H / 2 + 16);
        float cy = std::cos(yaw_), sy = std::sin(yaw_), cp = std::cos(pitch_), sp = std::sin(pitch_);
        float r[9] = {cy, 0, sy, sp * sy, cp, -sp * cy, -cp * sy, sp, cp * cy};
        int a[12];
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) a[i * 4 + j] = int(std::lround(r[i * 3 + j] * 4096));
        a[3] = 0; a[7] = 0; a[11] = int(radius_ * 1.1f);
        m3d::AffineTrans at;
        at.set(a);
        layout_.setAffineTrans(at);
        g3d.bind(&g);
        g3d.renderFigure(&fig_, 0, 0, layout_, effect_);
        g3d.flush();
        g3d.release(&g);
        if (logo_) g.drawImage(logo_.get(), W / 2, 8, midp::HCENTER | midp::TOP);
        g.setColor(0x7FB8E0);
        g.drawRect(2, 2, W - 5, H - 5);
    }

    void keyPressed(int k) override {
        if (k == app::KEY_LEFT) turn_ = -1;
        if (k == app::KEY_RIGHT) turn_ = 1;
        if (k == app::KEY_UP) tilt_ = -1;
        if (k == app::KEY_DOWN) tilt_ = 1;
        if (k == app::KEY_FIRE) { std::string e; load((index_ + 1) % int(sizeof MODELS / sizeof MODELS[0]), e); }
        if (k == app::KEY_SOFT_RIGHT) quit_ = true;
    }
    void keyReleased(int k) override {
        if (k == app::KEY_LEFT || k == app::KEY_RIGHT) turn_ = 0;
        if (k == app::KEY_UP || k == app::KEY_DOWN) tilt_ = 0;
    }
    bool wants_quit() const override { return quit_; }

private:
    bool load(int i, std::string& error) {
        deep::Bytes b;
        const Model& m = MODELS[i];
        if (!resource(*jar_, std::string(m.mbac) + ".mbac", b) || !fig_.load(b.data(), b.size())) {
            error = std::string(m.mbac) + ".mbac missing";
            return false;
        }
        index_ = i;
        fig_.setTexture(&tex_);
        has_act_ = m.mtra && resource(*jar_, std::string(m.mtra) + ".mtra", b) && act_.load(b.data(), b.size());
        frame_ = 0;
        radius_ = 1;
        for (float v : fig_.xyz()) radius_ = std::max(radius_, std::fabs(v));
        return true;
    }

    const deep::Jar* jar_ = nullptr;
    m3d::TextureM tex_;
    m3d::FigureM fig_;
    m3d::ActionTableM act_;
    bool has_act_ = false;
    m3d::Light light_;
    m3d::Effect3D effect_;
    m3d::FigureLayout layout_;
    midp::ImagePtr logo_;
    int index_ = 0, frame_ = 0, turn_ = 0, tilt_ = 0;
    float yaw_ = 0.6f, pitch_ = 0.3f, radius_ = 1;
    long long last_ = 0;
    bool quit_ = false;
};

} // namespace

namespace app {
extern const Controls DEEP_CONTROLS;  // deep_controls.cpp
const GameInfo& game_info() {
    static const GameInfo info = [] {
        GameInfo i{"deep", "Deep 3D Submarine Odyssey", "DeepMIDlet", 480, 272, &DEEP_CONTROLS};
        i.jar_name = "deep_submarine_odyssey.jar";
        return i;
    }();
    return info;
}
std::unique_ptr<Game> create_game() { return std::make_unique<DeepPreview>(); }
} // namespace app
