// SDL audio output for audio::Mixer, the SoundFont lookup, and an offline WAV recorder
// (FL_AUDIO_WAV=<file>: no device; the main loop renders real time into the file, for checks).
#include "app/audio_device.hpp"

#include "audio/mixer.hpp"

#include <SDL.h>
#if defined(__psp__)
#include <pspsdk.h>
#endif

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#if defined(FL_EMBEDDED_SOUNDFONT) && defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif defined(FL_EMBEDDED_SOUNDFONT)
extern "C" const unsigned char fl_sf2_start[], fl_sf2_end[];  // cmake/embedded_soundfont.S.in
#endif

namespace app {
namespace {

// The compressed SoundFont subset built into the program (tools/build_soundfont.py, cmake FL_SOUNDFONT_ZLIB).
bool embedded_soundfont(const void** data, size_t* size) {
#if defined(FL_EMBEDDED_SOUNDFONT) && defined(_WIN32)
    HRSRC res = FindResourceW(nullptr, L"FL_SF2", MAKEINTRESOURCEW(10));  // RT_RCDATA (cmake/embedded_soundfont.rc.in)
    HGLOBAL loaded = res ? LoadResource(nullptr, res) : nullptr;
    *data = loaded ? LockResource(loaded) : nullptr;
    *size = res ? SizeofResource(nullptr, res) : 0;
    return *data && *size;
#elif defined(FL_EMBEDDED_SOUNDFONT)
    *data = fl_sf2_start;
    *size = size_t(fl_sf2_end - fl_sf2_start);
    return *size > 0;
#else
    (void)data; (void)size;
    return false;
#endif
}

SDL_AudioDeviceID device = 0;
FILE* wav = nullptr;
uint32_t wav_frames = 0, wav_start = 0;

void callback(void*, Uint8* stream, int len) {
#if defined(__psp__)
    static thread_local bool fpu = false;  // SDL's audio thread: Java float semantics as elsewhere
    if (!fpu) { pspSdkDisableFPUExceptions(); fpu = true; }
#endif
    audio::Mixer::get().render(reinterpret_cast<float*>(stream), len / int(sizeof(float) * 2));
}

void put32(FILE* f, uint32_t v) { uint8_t b[4] = {uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)}; std::fwrite(b, 1, 4, f); }
void put16(FILE* f, uint16_t v) { uint8_t b[2] = {uint8_t(v), uint8_t(v >> 8)}; std::fwrite(b, 1, 2, f); }
void wav_header(FILE* f, uint32_t frames) {
    const uint32_t rate = audio::Mixer::kRate, bytes = frames * 4;
    std::fwrite("RIFF", 1, 4, f); put32(f, 36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f);
    put32(f, 16); put16(f, 1); put16(f, 2); put32(f, rate); put32(f, rate * 4); put16(f, 4); put16(f, 16);
    std::fwrite("data", 1, 4, f); put32(f, bytes);
}

}  // namespace

void audio_open(const std::vector<std::string>& dirs) {
    audio::Mixer& mixer = audio::Mixer::get();
    // A full SoundFont next to the game wins over the built-in subset.
    std::string font;
    for (const auto& d : dirs) {
        for (const char* name : {"soundfont.sf2", "GeneralUser-GS.sf2"}) {
            std::string path = d + name;
            if (FILE* f = std::fopen(path.c_str(), "rb")) { std::fclose(f); if (font.empty()) font = path; }
        }
    }
    const void* data = nullptr;
    size_t size = 0;
    if (!font.empty() && mixer.load_soundfont_file(font)) std::printf("audio: SoundFont %s\n", font.c_str());
    else if (embedded_soundfont(&data, &size) && mixer.load_soundfont_compressed(data, size))
        std::printf("audio: built-in SoundFont (%u KB)\n", unsigned(size / 1024));
    else std::printf("audio: no SoundFont, MIDI is silent\n");

    SDL_InitSubSystem(SDL_INIT_AUDIO);
    if (const char* path = std::getenv("FL_AUDIO_WAV")) {
        wav = std::fopen(path, "wb");
        if (wav) { wav_header(wav, 0); wav_start = SDL_GetTicks(); std::printf("audio: recording %s\n", path); }
        return;
    }
    SDL_AudioSpec want{}, have{};
    want.freq = audio::Mixer::kRate;
    want.format = AUDIO_F32SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = callback;
    device = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (!device) { std::printf("audio: %s\n", SDL_GetError()); return; }
    std::printf("audio: %s, %d Hz\n", SDL_GetCurrentAudioDriver(), have.freq);
    SDL_PauseAudioDevice(device, 0);
}

void audio_pause(bool paused) {
    if (device) SDL_PauseAudioDevice(device, paused ? 1 : 0);
}

void audio_pump() {
    if (!wav) return;
    const uint32_t want = uint32_t(uint64_t(SDL_GetTicks() - wav_start) * audio::Mixer::kRate / 1000);
    static std::vector<float> buf;
    static std::vector<int16_t> pcm;
    while (wav_frames < want) {
        const int n = int(std::min<uint32_t>(want - wav_frames, 1024));
        buf.resize(size_t(n) * 2);
        pcm.resize(size_t(n) * 2);
        audio::Mixer::get().render(buf.data(), n);
        for (size_t i = 0; i < buf.size(); ++i) pcm[i] = int16_t(buf[i] * 32767.0f);
        std::fwrite(pcm.data(), sizeof(int16_t), pcm.size(), wav);
        wav_frames += uint32_t(n);
    }
}

void audio_close() {
    if (device) { SDL_CloseAudioDevice(device); device = 0; }
    if (wav) {
        std::fseek(wav, 0, SEEK_SET);
        wav_header(wav, wav_frames);
        std::fclose(wav);
        wav = nullptr;
    }
}

}  // namespace app
