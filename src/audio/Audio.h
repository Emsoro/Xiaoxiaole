// SPDX-License-Identifier: MIT
// AnimalPop audio layer: XAudio2 mixing for embedded WAV resources.
// Music and sound effects have independent on/off switches. If no audio device
// is available every method degrades to a silent no-op.
#pragma once

#include <memory>

namespace audio {

class Audio {
public:
    Audio();
    ~Audio();
    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;

    // Initialise COM/XAudio2 and upload all embedded effects + looping BGM.
    // Returns false when audio is unavailable (the app keeps running silently).
    bool init();
    void shutdown();
    bool available() const;

    // Play one embedded SFX by resource id (see resources/resource.h).
    void play(int resourceId);

    void setMusicOn(bool on);
    void setSfxOn(bool on);
    bool musicOn() const;
    bool sfxOn() const;

    // Restart the loop from the beginning (used when a fresh track is desired).
    void restartMusic();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace audio
