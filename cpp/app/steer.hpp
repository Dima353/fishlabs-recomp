// Analog steering (docs/CONTROLS.md): the stick's deflection and the mouse's movement scale the
// turn rate of the games' flight, which the originals only know as on / off phone keys.
//
// The stick still presses the direction keys (so the games run their own steering code), but in
// flight it does so past a small dead zone and also reports how far it is pushed. The games' hooks
// (deep / gof1 / gof2 *_steer.cpp) scale the turn a held direction key gives by steer_axis(): 1 for
// the keyboard, the d-pad, scripted keys and the Digital setting, less for a partly pushed stick.
// Menus keep the d-pad logic (press past half, with hysteresis).
#pragma once

namespace app {

// ---- game thread (the steering hooks)
// The share (0..1] of the turn rate the held key gives: 1 unless only analog inputs hold it.
float steer_scale(int phone_key);
// Of an axis's two keys (up / down, left / right): the held one's; both or neither held: the
// smaller.
float steer_axis(int key_a, int key_b);
// The flight's steering update ran (the player's ship / sub): flight is on screen.
void steer_flight_tick();
// The bank angle a turn tilts the ship to grows to 384 in the originals: with a partly pushed stick
// it stops at that share of it, and comes back towards it by dt / 5 as the originals level out.
int steer_bank(int bank, int sign, float scale, long long dt);
// DEEP / GoF2 turn by (int)(aF * (float)((dir * dt) / 3)): a few units a tick, the fraction cut
// off. Run with aF / 1000, this gives the direction value (dir * 1..1000) whose turn is `share` of
// the original's plus what earlier ticks lost to the cut (`carry`, per axis, kept up to date), so
// the mean turn is the share also where it is under one unit a tick.
int steer_units(float share, int dir, int dt, float af, float& carry);
// FL_STEER_TRACE=1 (checks): prints the yaw share and the yaw an update turned, every 10th turning
// update.
void steer_trace(float yaw_share, int yaw, int dt);

// ---- main thread (main.cpp)
// Pad inputs that are a stick's direction (PAD_LS_*, PAD_RS_*).
bool steer_analog_input(int pad_input);
// Bindings: the share each phone key gives now (1: a digital input holds it), and whether it is
// held; a key let go keeps the share it was let go with (the game's next tick still reads it).
void steer_set_scale(int phone_key, float scale, bool held);
// Flight is on screen: the steering update ran in the last moments and no menu is drawn over it.
bool steer_in_flight();
// The Stick / mouse option: 0 Digital (the original on / off feel, no mouse steering), 1 Low,
// 2 Normal, 3 High.
int steer_mode();
// A stick's deflection (0..1 on one axis) in flight -> its share of the turn rate: 0 inside the dead
// zone, then a curve that leaves fine control near the centre and reaches 1 before the rim.
float steer_stick(float deflection);
bool steer_stick_on(float deflection, bool was_on);  // past the dead zone (with hysteresis)
// Mouse movement in px/s that turns at the full rate.
float steer_mouse_full();

// The Controls section's option (port_options.cpp).
void register_steer_option();

// Main thread: the sticks of every pad (and the mouse, as one more stick) -> stick direction
// inputs (PAD_LS_* / PAD_RS_*) going down / up, and how far each is pushed. In flight a direction
// goes down past the dead zone; elsewhere past half, with hysteresis, as the d-pad.
class SteerSticks {
public:
    static constexpr int MOUSE = -2;  // the mouse's "pad" (SDL instance IDs are >= 0)
    struct Out {
        virtual void press(int who, int pad_input, bool down) = 0;
        virtual void analog(int pad_input, float share) = 0;  // share 0..1 of the turn rate
    };
    // SDL_CONTROLLER_AXIS_LEFTX .. RIGHTY (0..3), value -32768..32767.
    void axis(int who, int a, int value);
    void pad_gone(int who, Out& out);
    // Relative mouse movement (pixels), taken in flight only.
    void mouse_move(int dx, int dy);
    // Once a frame and after stick events: `flight` from steer_in_flight() (and the option);
    // `look`: flight on screen whatever the option (the right stick turns the camera, orbit_*).
    void update(long long now_ms, bool flight, bool look, Out& out);

private:
    struct Src { float raw[4] = {}; int state[4] = {}; };
    struct Entry { int who; Src s; };
    Src& src(int who);
    Entry src_[9] = {};  // up to 8 pads and the mouse; who -1 = free
    int used_ = 0;
    float mouse_acc_[2] = {}, mouse_v_[2] = {};
    long long mouse_ms_ = 0;
    float sent_[8] = {};  // analog share sent per stick input (PAD_LS_UP ..)
    bool flight_ = false, look_ = false;
    long long look_ms_ = 0;
};

// ---- Orbit camera (port feature, docs/CONTROLS.md)
// In flight the right stick turns the chase camera about the point it looks at (the ship / sub):
// yaw all the way round, pitch up to ORBIT_PITCH_MAX. Let go, it swings back behind the ship. The
// games' chase cameras (DEEP ce.a(), GoF1 cb.a(long), GoF2 d.c()) run the original and then turn
// what it set up by orbit_rotation(); nothing else (aim, HUD, steering) reads the change.
constexpr float ORBIT_PITCH_MAX = 1.31f;  // 75 degrees
// Main thread: the right stick (-1..1, y down), `dt` in ms; off flight the camera is put back.
void orbit_update(float x, float y, float dt_ms, bool look);
// Game thread: the rotation to apply now about the pivot. `fwd` / `up`: the camera's look direction
// and up as the original set them (any length); `right_sign`: +1 when fwd x up points right on
// screen in that game, -1 when left. False (and no rotation) while the camera is behind the ship.
bool orbit_rotation(const double fwd[3], const double up[3], int right_sign, double q[3][3]);
inline void orbit_apply(const double q[3][3], double v[3]) {
    const double x = v[0], y = v[1], z = v[2];
    for (int i = 0; i < 3; ++i) v[i] = q[i][0] * x + q[i][1] * y + q[i][2] * z;
}

} // namespace app
