// Software mixer behind the MMAPI Player of jrt: MIDI through TinySoundFont, PCM clips (AMR-NB, WAV).
// Thread model: the game calls in under the jrt lock, the audio callback calls render(); one mutex
// guards the voices. End-of-media is queued here and delivered to Java on the main thread (take_ended).
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

struct tsf;  // TinySoundFont (third_party/tsf.h)

namespace audio {

struct MidiEvent { uint32_t tick = 0; uint8_t status = 0, data1 = 0, data2 = 0; uint32_t tempo = 0; };
struct MidiSong {
    uint16_t division = 96;
    std::vector<MidiEvent> events;  // merged tracks; status 0xff is a tempo change (tempo field, us per beat)
    uint32_t length_ticks = 0;
    int64_t duration_us = 0;
};
struct Clip {
    int rate = 8000, channels = 1;
    std::vector<int16_t> pcm;  // interleaved when stereo
    int64_t frames() const { return int64_t(pcm.size()) / channels; }
};

// Decoders; false with a reason when the data is not understood.
bool parse_midi(const uint8_t* data, size_t size, MidiSong& out, std::string& error);
bool decode_amr(const uint8_t* data, size_t size, Clip& out, std::string& error);  // AMR-NB, "#!AMR\n" storage format
bool decode_wav(const uint8_t* data, size_t size, Clip& out, std::string& error);  // PCM 8/16-bit, mono/stereo

struct Ended { int id; int64_t media_us; bool final; };  // final: no loops left, the voice stopped

class Mixer {
public:
    // FL_LOW_POWER (PSP, 3DS): 22 kHz and a small synth voice pool.
#if defined(FL_LOW_POWER)
    static constexpr int kRate = 22050;
    static constexpr int kSynthVoices = 24;
#else
    static constexpr int kRate = 48000;
    static constexpr int kSynthVoices = 64;
#endif
    static Mixer& get();
    ~Mixer();

    bool load_soundfont_file(const std::string& path);
    bool load_soundfont_compressed(const void* data, size_t size);  // zlib stream (tools/build_soundfont.py)
    bool has_soundfont() const;

    int add_midi(std::shared_ptr<const MidiSong> song);  // voice id (> 0)
    int add_clip(std::shared_ptr<const Clip> clip);
    // Every voice playing `from` plays `to` from now on (a sound pack switched while the game
    // runs: its players keep their voices); a voice past the new clip's end stops.
    void replace_clip(const Clip* from, std::shared_ptr<const Clip> to);
    void remove(int id);
    void start(int id);                  // resumes at the current media time
    void stop(int id);                   // pauses, keeps the media time
    void release(int id);                // drops the synth copy (deallocate); kept time, rebuilt on start
    void set_loops(int id, int count);   // -1: forever
    void set_gain(int id, float gain);
    // Port settings: master volume of the music (MIDI voices) and of the effects (PCM clips), 0..1.
    void set_music_gain(float g) { music_gain_ = g; }
    void set_effects_gain(float g) { effects_gain_ = g; }
    int64_t media_time(int id);          // microseconds
    int64_t set_media_time(int id, int64_t us);
    int64_t duration(int id);
    std::vector<Ended> take_ended();

    // Interleaved stereo float frames at kRate; from the audio callback (or an offline recorder).
    void render(float* out, int frames);

private:
    struct Voice {
        std::shared_ptr<const MidiSong> song;
        std::shared_ptr<const Clip> clip;
        tsf* synth = nullptr;
        bool playing = false;
        bool tail = false;  // stopped MIDI: let the released notes ring out
        int loops = 1, plays_left = 1;
        float gain = 1.0f;
        // MIDI position
        size_t next = 0;
        double tick = 0, ticks_per_sample = 0;
        int64_t frames = 0;  // output frames since media time 0
        // clip position (source frames) and smoothing
        double pos = 0;
        float smooth[2] = {0, 0};
    };
    Voice* find(int id);
    bool ensure_synth(Voice& v);
    void midi_rewind(Voice& v);
    void midi_event(Voice& v, const MidiEvent& e, bool notes);
    void midi_seek(Voice& v, int64_t us);
    void render_midi(Voice& v, int id, float* out, int frames);
    void render_clip(Voice& v, int id, float* out, int frames);
    bool attach(tsf* font);

    mutable std::mutex mutex_;
    std::unordered_map<int, Voice> voices_;
    std::vector<Ended> ended_;
    std::vector<float> scratch_;
    tsf* font_ = nullptr;
    int next_id_ = 1;
    float music_gain_ = 1.0f, effects_gain_ = 1.0f;  // read by the audio thread; a torn float is harmless
};

}  // namespace audio
