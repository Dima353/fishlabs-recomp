// Audio output: SDL device for audio::Mixer (after SDL_Init), SoundFont lookup in `dirs`.
#pragma once
#include <string>
#include <vector>

namespace app {
void audio_open(const std::vector<std::string>& dirs);  // folders end with '/' (or are empty)
void audio_pump();   // once per frame: feeds the FL_AUDIO_WAV recorder
void audio_close();
void audio_pause(bool paused);  // the port menu: the output stops, voices keep their place
}  // namespace app
