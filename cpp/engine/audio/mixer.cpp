#include "audio/mixer.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

#define TSF_IMPLEMENTATION
#include "tsf.h"

#include <zlib.h>

extern "C" {
#include "interf_dec.h"
}

namespace audio {
namespace {
uint32_t be32(const uint8_t* b) { return uint32_t(b[0]) << 24 | uint32_t(b[1]) << 16 | uint32_t(b[2]) << 8 | b[3]; }
uint32_t le32(const uint8_t* b) { return uint32_t(b[0]) | uint32_t(b[1]) << 8 | uint32_t(b[2]) << 16 | uint32_t(b[3]) << 24; }
uint16_t le16(const uint8_t* b) { return uint16_t(b[0] | b[1] << 8); }
constexpr uint32_t kDefaultTempo = 500000;  // 120 bpm until a tempo event
}

// ---------------------------------------------------------------- MIDI (from Heroes Lore cpp/src/audio.cpp)
bool parse_midi(const uint8_t* b, size_t size, MidiSong& song, std::string& error) {
    if (size < 14 || std::memcmp(b, "MThd", 4) != 0) { error = "not a MIDI file"; return false; }
    const size_t header = 8 + be32(b + 4);
    const int tracks = b[10] << 8 | b[11];
    song = MidiSong();
    song.division = uint16_t(b[12] << 8 | b[13]);
    if (song.division == 0 || (song.division & 0x8000)) song.division = 96;  // SMPTE timing: not in these games
    size_t p = header;
    for (int t = 0; t < tracks && p + 8 <= size; ++t) {
        const size_t length = be32(b + p + 4), end = std::min(size, p + 8 + length);
        size_t q = p + 8;
        p = end;
        uint32_t tick = 0;
        uint8_t running = 0;
        auto varlen = [&]() {
            uint32_t v = 0;
            for (int i = 0; i < 4 && q < end; ++i) { const uint8_t c = b[q++]; v = v << 7 | (c & 0x7f); if (!(c & 0x80)) break; }
            return v;
        };
        while (q < end) {
            tick += varlen();
            if (q >= end) break;
            uint8_t status = b[q];
            if (status & 0x80) ++q; else status = running;
            if (status == 0xff) {
                if (q >= end) break;
                const uint8_t type = b[q++];
                const uint32_t n = varlen();
                if (type == 0x51 && n == 3 && q + 3 <= end)
                    song.events.push_back({tick, 0xff, 0, 0, uint32_t(b[q] << 16 | b[q + 1] << 8 | b[q + 2])});
                if (type == 0x2f) { q = end; break; }
                q += n;
            } else if (status == 0xf0 || status == 0xf7) {
                q += varlen();
            } else if (status >= 0x80) {
                running = status;
                const int kind = status & 0xf0;
                const uint8_t d1 = q < end ? b[q++] : 0;
                uint8_t d2 = 0;
                if (kind != 0xc0 && kind != 0xd0) d2 = q < end ? b[q++] : 0;
                song.events.push_back({tick, status, d1, d2, 0});
            } else break;
        }
        song.length_ticks = std::max(song.length_ticks, tick);
    }
    std::stable_sort(song.events.begin(), song.events.end(), [](const MidiEvent& x, const MidiEvent& y) { return x.tick < y.tick; });
    // Duration through the tempo map.
    double us = 0, tempo = kDefaultTempo;
    uint32_t at = 0;
    for (const auto& e : song.events) {
        us += double(e.tick - at) * tempo / song.division;
        at = e.tick;
        if (e.status == 0xff) tempo = std::max<uint32_t>(1, e.tempo);
    }
    us += double(song.length_ticks - at) * tempo / song.division;
    song.duration_us = int64_t(us);
    return true;
}

// ---------------------------------------------------------------- AMR-NB (opencore-amrnb)
bool decode_amr(const uint8_t* b, size_t size, Clip& clip, std::string& error) {
    static const uint8_t kFrameBytes[16] = {12, 13, 15, 17, 19, 20, 26, 31, 5, 6, 5, 5, 0, 0, 0, 0};
    if (size < 6 || std::memcmp(b, "#!AMR\n", 6) != 0) { error = "not an AMR-NB file"; return false; }
    void* dec = Decoder_Interface_init();
    if (!dec) { error = "AMR decoder init"; return false; }
    clip = Clip();
    clip.rate = 8000;
    short frame[160];
    for (size_t p = 6; p < size;) {
        const size_t n = kFrameBytes[(b[p] >> 3) & 0x0f];
        if (p + 1 + n > size) break;
        Decoder_Interface_Decode(dec, b + p, frame, 0);
        clip.pcm.insert(clip.pcm.end(), frame, frame + 160);
        p += 1 + n;
    }
    Decoder_Interface_exit(dec);
    return true;
}

// ---------------------------------------------------------------- WAV
bool decode_wav(const uint8_t* b, size_t size, Clip& clip, std::string& error) {
    if (size < 12 || std::memcmp(b, "RIFF", 4) != 0 || std::memcmp(b + 8, "WAVE", 4) != 0) { error = "not a WAV file"; return false; }
    clip = Clip();
    int format = 0, bits = 0;
    for (size_t p = 12; p + 8 <= size;) {
        const uint32_t n = le32(b + p + 4);
        const size_t body = p + 8, end = std::min<size_t>(size, body + n);
        if (std::memcmp(b + p, "fmt ", 4) == 0 && end - body >= 16) {
            format = le16(b + body);
            clip.channels = std::max(1, std::min(2, int(le16(b + body + 2))));
            clip.rate = int(le32(b + body + 4));
            bits = le16(b + body + 14);
        } else if (std::memcmp(b + p, "data", 4) == 0) {
            if (format != 1 || (bits != 8 && bits != 16)) { error = "WAV: only 8/16-bit PCM"; return false; }
            const size_t step = size_t(bits / 8);
            for (size_t q = body; q + step <= end; q += step)
                clip.pcm.push_back(bits == 8 ? int16_t((int(b[q]) - 128) << 8) : int16_t(le16(b + q)));
            if (clip.channels == 2 && (clip.pcm.size() & 1)) clip.pcm.pop_back();
        }
        p = body + n + (n & 1);
    }
    if (clip.rate <= 0) clip.rate = 8000;
    if (clip.pcm.empty()) { error = "WAV: no data"; return false; }
    return true;
}

// ---------------------------------------------------------------- SoundFont
namespace {
struct Inflater {
    z_stream z{};
    bool failed = false, finished = false;
    static int read(void* user, void* data, unsigned int count) {
        auto& self = *static_cast<Inflater*>(user);
        self.z.next_out = static_cast<Bytef*>(data);
        self.z.avail_out = count;
        while (self.z.avail_out && !self.finished && !self.failed) {
            const auto before = self.z.total_out;
            const int r = inflate(&self.z, Z_NO_FLUSH);
            if (r == Z_STREAM_END) self.finished = true;
            else if (r != Z_OK || before == self.z.total_out) self.failed = true;
        }
        return int(count - self.z.avail_out);
    }
    static int skip(void* user, unsigned int count) {
        unsigned char scratch[4096];
        while (count) {
            const unsigned n = std::min(count, unsigned(sizeof(scratch)));
            if (read(user, scratch, n) != int(n)) return 0;
            count -= n;
        }
        return 1;
    }
};
}

Mixer& Mixer::get() {
    static Mixer* m = new Mixer();  // never destroyed: the audio thread may outlive static destructors
    return *m;
}
Mixer::~Mixer() {
    for (auto& kv : voices_) if (kv.second.synth) tsf_close(kv.second.synth);
    if (font_) tsf_close(font_);
}
bool Mixer::attach(tsf* font) {
    if (!font) return false;
    tsf_set_output(font, TSF_STEREO_INTERLEAVED, kRate, -3.0f);
    std::lock_guard<std::mutex> lock(mutex_);
    if (font_) { tsf_close(font); return true; }
    font_ = font;
    return true;
}
bool Mixer::load_soundfont_file(const std::string& path) { return attach(tsf_load_filename(path.c_str())); }
bool Mixer::load_soundfont_compressed(const void* data, size_t size) {
    if (!data || size > std::numeric_limits<uInt>::max()) return false;
    Inflater in;
    in.z.next_in = const_cast<Bytef*>(static_cast<const Bytef*>(data));
    in.z.avail_in = uInt(size);
    if (inflateInit(&in.z) != Z_OK) return false;
    tsf_stream stream{&in, Inflater::read, Inflater::skip};
    tsf* font = tsf_load(&stream);
    unsigned char scratch[4096];
    while (!in.finished && !in.failed) Inflater::read(&in, scratch, sizeof(scratch));
    const bool ok = font && !in.failed && in.finished;
    inflateEnd(&in.z);
    if (!ok) { if (font) tsf_close(font); return false; }
    return attach(font);
}
bool Mixer::has_soundfont() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return font_ != nullptr;
}

// ---------------------------------------------------------------- voices
Mixer::Voice* Mixer::find(int id) {
    auto it = voices_.find(id);
    return it == voices_.end() ? nullptr : &it->second;
}
int Mixer::add_midi(std::shared_ptr<const MidiSong> song) {
    std::lock_guard<std::mutex> lock(mutex_);
    const int id = next_id_++;
    Voice& v = voices_[id];
    v.song = std::move(song);
    v.ticks_per_sample = v.song->division * 1e6 / kDefaultTempo / kRate;
    return id;
}
int Mixer::add_clip(std::shared_ptr<const Clip> clip) {
    std::lock_guard<std::mutex> lock(mutex_);
    const int id = next_id_++;
    voices_[id].clip = std::move(clip);
    return id;
}
void Mixer::replace_clip(const Clip* from, std::shared_ptr<const Clip> to) {
    if (!from || !to) return;
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto& kv : voices_) {
        Voice& v = kv.second;
        if (v.clip.get() != from) continue;
        v.clip = to;
        if (v.pos >= double(to->frames())) { v.pos = 0; v.playing = false; }
    }
}
void Mixer::remove(int id) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = voices_.find(id);
    if (it == voices_.end()) return;
    if (it->second.synth) tsf_close(it->second.synth);
    voices_.erase(it);
    ended_.erase(std::remove_if(ended_.begin(), ended_.end(), [id](const Ended& e) { return e.id == id; }), ended_.end());
}
bool Mixer::ensure_synth(Voice& v) {
    if (v.synth) return true;
    if (!font_) return false;
    v.synth = tsf_copy(font_);
    if (!v.synth) return false;
    tsf_set_max_voices(v.synth, kSynthVoices);  // allocated here, not in the audio callback
    const int64_t at = v.frames;
    midi_seek(v, at * 1000000 / kRate);  // channel state up to the kept media time
    return true;
}
void Mixer::midi_rewind(Voice& v) {
    v.next = 0;
    v.tick = 0;
    v.frames = 0;
    v.ticks_per_sample = v.song->division * 1e6 / kDefaultTempo / kRate;
    if (v.synth) {
        tsf_reset(v.synth);
        for (int ch = 0; ch < 16; ++ch) tsf_channel_set_presetnumber(v.synth, ch, 0, ch == 9);
    }
}
void Mixer::midi_event(Voice& v, const MidiEvent& e, bool notes) {
    if (e.status == 0xff) { v.ticks_per_sample = v.song->division * 1e6 / std::max<uint32_t>(1, e.tempo) / kRate; return; }
    tsf* f = v.synth;
    if (!f) return;
    const int ch = e.status & 0x0f, kind = e.status & 0xf0;
    if (kind == 0x90 && e.data2 > 0) { if (notes) tsf_channel_note_on(f, ch, e.data1, e.data2 / 127.0f); }
    else if (kind == 0x80 || kind == 0x90) tsf_channel_note_off(f, ch, e.data1);
    else if (kind == 0xc0) tsf_channel_set_presetnumber(f, ch, e.data1, ch == 9);
    else if (kind == 0xb0) tsf_channel_midi_control(f, ch, e.data1, e.data2);
    else if (kind == 0xe0) tsf_channel_set_pitchwheel(f, ch, e.data1 | e.data2 << 7);
}
// Replays the controller / program / tempo events up to `us` without sounding notes.
void Mixer::midi_seek(Voice& v, int64_t us) {
    midi_rewind(v);
    const double target = double(std::max<int64_t>(0, us)) * kRate / 1e6;  // output frames
    double at = 0;
    const auto& ev = v.song->events;
    while (v.next < ev.size()) {
        const double gap = (ev[v.next].tick - v.tick) / std::max(1e-9, v.ticks_per_sample);
        if (at + gap > target) break;
        at += gap;
        v.tick = ev[v.next].tick;
        midi_event(v, ev[v.next++], false);
    }
    v.tick += (target - at) * v.ticks_per_sample;
    v.frames = int64_t(target);
}
void Mixer::start(int id) {
    std::lock_guard<std::mutex> lock(mutex_);
    Voice* v = find(id);
    if (!v || v->playing) return;
    if (v->song) {
        if (!ensure_synth(*v)) return;  // no SoundFont: the MIDI stays silent
        if (v->next >= v->song->events.size() && v->tick >= v->song->length_ticks) midi_rewind(*v);
    } else if (v->clip && v->pos + 1 >= double(v->clip->frames())) {
        v->pos = 0;
    }
    v->tail = false;
    v->playing = true;
}
void Mixer::stop(int id) {
    std::lock_guard<std::mutex> lock(mutex_);
    Voice* v = find(id);
    if (!v || !v->playing) return;
    v->playing = false;
    if (v->synth) { tsf_note_off_all(v->synth); v->tail = true; }
}
void Mixer::release(int id) {
    std::lock_guard<std::mutex> lock(mutex_);
    Voice* v = find(id);
    if (!v) return;
    v->playing = v->tail = false;
    if (v->synth) { tsf_close(v->synth); v->synth = nullptr; }
}
void Mixer::set_loops(int id, int count) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (Voice* v = find(id)) v->loops = v->plays_left = count;
}
void Mixer::set_gain(int id, float gain) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (Voice* v = find(id)) v->gain = gain;
}
int64_t Mixer::media_time(int id) {
    std::lock_guard<std::mutex> lock(mutex_);
    Voice* v = find(id);
    if (!v) return 0;
    if (v->song) return v->frames * 1000000 / kRate;
    return int64_t(v->pos * 1e6 / v->clip->rate);
}
int64_t Mixer::set_media_time(int id, int64_t us) {
    std::lock_guard<std::mutex> lock(mutex_);
    Voice* v = find(id);
    if (!v) return 0;
    if (v->song) {
        us = std::max<int64_t>(0, std::min(us, v->song->duration_us));
        if (v->synth) tsf_note_off_all(v->synth);
        midi_seek(*v, us);
        return v->frames * 1000000 / kRate;
    }
    const double frames = double(v->clip->frames());
    v->pos = std::max(0.0, std::min(frames, double(us) * v->clip->rate / 1e6));
    return int64_t(v->pos * 1e6 / v->clip->rate);
}
int64_t Mixer::duration(int id) {
    std::lock_guard<std::mutex> lock(mutex_);
    Voice* v = find(id);
    if (!v) return -1;
    return v->song ? v->song->duration_us : v->clip->frames() * 1000000 / v->clip->rate;
}
std::vector<Ended> Mixer::take_ended() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<Ended> out;
    out.swap(ended_);
    return out;
}

// ---------------------------------------------------------------- rendering
void Mixer::render_midi(Voice& v, int id, float* out, int frames) {
    const auto& ev = v.song->events;
    for (int done = 0; done < frames;) {
        if (v.playing) {
            while (v.next < ev.size() && ev[v.next].tick <= v.tick) midi_event(v, ev[v.next++], true);
            if (v.next >= ev.size() && v.tick >= v.song->length_ticks) {
                const int64_t end_us = v.frames * 1000000 / kRate;
                if (v.song->length_ticks > 0 && (v.loops < 0 || --v.plays_left > 0)) {  // loop: END_OF_MEDIA each pass
                    ended_.push_back({id, end_us, false});
                    tsf_note_off_all(v.synth);
                    v.next = 0;
                    v.tick = 0;
                    v.frames = 0;
                    continue;
                }
                ended_.push_back({id, end_us, true});
                v.playing = false;
                v.tail = true;
                v.plays_left = v.loops;
            }
        }
        if (!v.playing && (!v.tail || !tsf_active_voice_count(v.synth))) { v.tail = false; return; }
        int block = std::min(frames - done, 64);
        if (v.playing && v.next < ev.size()) {
            const double until = (ev[v.next].tick - v.tick) / std::max(1e-9, v.ticks_per_sample);
            block = std::max(1, std::min(block, int(std::ceil(until))));
        }
        tsf_render_float(v.synth, scratch_.data(), block, 0);
        for (int i = 0; i < block * 2; ++i) out[size_t(done) * 2 + i] += scratch_[size_t(i)] * v.gain * music_gain_;
        if (v.playing) {
            v.tick += block * v.ticks_per_sample;
            v.frames += block;
        }
        done += block;
    }
}
void Mixer::render_clip(Voice& v, int id, float* out, int frames) {
    const Clip& c = *v.clip;
    const double step = double(c.rate) / kRate;
    const float alpha = std::min(1.0f, float(c.rate) / kRate * 2.7f);  // soften the 8 kHz steps
    const double last = double(c.frames() - 1);
    const float scale = v.gain * effects_gain_ / 32768.0f;
    for (int i = 0; i < frames; ++i) {
        if (v.pos >= last) {
            if (last > 0 && (v.loops < 0 || --v.plays_left > 0)) {
                ended_.push_back({id, c.frames() * 1000000 / c.rate, false});
                v.pos = 0;
            } else {
                ended_.push_back({id, c.frames() * 1000000 / c.rate, true});
                v.pos = double(c.frames());
                v.playing = false;
                v.plays_left = v.loops;
                return;
            }
        }
        const auto at = size_t(v.pos);
        const float f = float(v.pos - double(at));
        for (int ch = 0; ch < 2; ++ch) {
            const int src = c.channels == 2 ? ch : 0;
            const float a = c.pcm[at * size_t(c.channels) + size_t(src)];
            const float b = c.pcm[(at + 1) * size_t(c.channels) + size_t(src)];
            v.smooth[ch] += (a + (b - a) * f - v.smooth[ch]) * alpha;
            out[size_t(i) * 2 + size_t(ch)] += v.smooth[ch] * scale;
        }
        v.pos += step;
    }
}
void Mixer::render(float* out, int frames) {
    std::fill(out, out + size_t(frames) * 2, 0.0f);
    std::lock_guard<std::mutex> lock(mutex_);
    if (scratch_.size() < 64 * 2) scratch_.resize(64 * 2);
    for (auto& kv : voices_) {
        Voice& v = kv.second;
        if (v.song && v.synth && (v.playing || v.tail)) render_midi(v, kv.first, out, frames);
        else if (v.clip && v.playing) render_clip(v, kv.first, out, frames);
    }
    for (int i = 0; i < frames * 2; ++i) out[i] = std::max(-1.0f, std::min(1.0f, out[i]));
}

}  // namespace audio
