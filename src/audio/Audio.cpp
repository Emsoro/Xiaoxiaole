// SPDX-License-Identifier: MIT
#include "audio/Audio.h"

#include <xaudio2.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <unordered_map>
#include <vector>

#include "resource.h"

namespace audio {

namespace {

using Microsoft::WRL::ComPtr;

struct WavData {
    WAVEFORMATEX format{};
    std::vector<uint8_t> samples;
    bool valid() const { return format.nChannels > 0 && format.nSamplesPerSec > 0 && !samples.empty(); }
};

uint32_t readU32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

uint16_t readU16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0] | (p[1] << 8));
}

bool loadResourceBytes(int resId, std::vector<uint8_t>& out) {
    HMODULE mod = GetModuleHandleW(nullptr);
    HRSRC res = FindResourceW(mod, MAKEINTRESOURCEW(resId), RT_RCDATA);
    if (!res) return false;
    DWORD size = SizeofResource(mod, res);
    HGLOBAL handle = LoadResource(mod, res);
    if (!handle || size == 0) return false;
    const void* data = LockResource(handle);
    if (!data) return false;
    out.assign(static_cast<const uint8_t*>(data), static_cast<const uint8_t*>(data) + size);
    return true;
}

// Minimal RIFF/WAVE reader for the embedded PCM16 files.
bool parseWav(std::vector<uint8_t>&& bytes, WavData& out) {
    if (bytes.size() < 44) return false;
    if (std::memcmp(bytes.data(), "RIFF", 4) != 0 || std::memcmp(bytes.data() + 8, "WAVE", 4) != 0) return false;
    bool haveFmt = false, haveData = false;
    size_t pos = 12;
    while (pos + 8 <= bytes.size()) {
        const uint8_t* p = bytes.data() + pos;
        const uint32_t size = readU32(p + 4);
        const size_t body = pos + 8;
        if (body + size > bytes.size()) break;
        if (std::memcmp(p, "fmt ", 4) == 0 && size >= 16) {
            const uint8_t* f = bytes.data() + body;
            WAVEFORMATEX w{};
            w.wFormatTag = readU16(f + 0);
            w.nChannels = readU16(f + 2);
            w.nSamplesPerSec = readU32(f + 4);
            w.nAvgBytesPerSec = readU32(f + 8);
            w.nBlockAlign = readU16(f + 12);
            w.wBitsPerSample = readU16(f + 14);
            w.cbSize = (size >= 18) ? readU16(f + 16) : 0;
            out.format = w;
            haveFmt = true;
        } else if (std::memcmp(p, "data", 4) == 0) {
            out.samples.assign(bytes.begin() + static_cast<std::ptrdiff_t>(body),
                               bytes.begin() + static_cast<std::ptrdiff_t>(body + size));
            haveData = true;
        }
        pos = body + size + (size & 1u);
    }
    return haveFmt && haveData && out.valid();
}

constexpr int kSfxResources[] = {
    IDR_SFX_CLICK, IDR_SFX_SELECT, IDR_SFX_SWAP, IDR_SFX_INVALID,
    IDR_SFX_MATCH1, IDR_SFX_MATCH2, IDR_SFX_MATCH3, IDR_SFX_MATCH4,
    IDR_SFX_SPECIAL, IDR_SFX_ROCKET, IDR_SFX_BOMB, IDR_SFX_RAINBOW,
    IDR_SFX_LIGHTNING, IDR_SFX_CRATE, IDR_SFX_COMBO, IDR_SFX_SHUFFLE,
    IDR_SFX_STAR, IDR_SFX_WIN, IDR_SFX_LOSE,
};

float sfxGain(int resId) {
    switch (resId) {
    case IDR_SFX_CLICK: return 0.55f;
    case IDR_SFX_SELECT: return 0.45f;
    case IDR_SFX_INVALID: return 0.60f;
    case IDR_SFX_MATCH1: case IDR_SFX_MATCH2: case IDR_SFX_MATCH3: case IDR_SFX_MATCH4: return 0.70f;
    case IDR_SFX_COMBO: return 0.80f;
    case IDR_SFX_SPECIAL: return 0.75f;
    case IDR_SFX_ROCKET: return 0.72f;
    case IDR_SFX_BOMB: return 0.85f;
    case IDR_SFX_RAINBOW: return 0.85f;
    case IDR_SFX_LIGHTNING: return 0.80f;
    case IDR_SFX_CRATE: return 0.60f;
    case IDR_SFX_WIN: return 0.85f;
    case IDR_SFX_LOSE: return 0.75f;
    default: return 0.65f;
    }
}

} // namespace

struct Audio::Impl {
    ComPtr<IXAudio2> xaudio;
    IXAudio2MasteringVoice* master = nullptr;
    IXAudio2SourceVoice* bgm = nullptr;
    std::unordered_map<int, IXAudio2SourceVoice*> sfx;
    std::unordered_map<int, WavData*> voiceData;
    std::vector<std::unique_ptr<WavData>> sfxStorage;
    WavData bgmData;
    bool ready = false;
    bool musicOn = true;
    bool sfxOn = true;

    void applyBgmVolume() {
        if (bgm && ready) bgm->SetVolume(musicOn ? 0.42f : 0.0f);
    }
};

Audio::Audio() : impl_(std::make_unique<Impl>()) {}
Audio::~Audio() { shutdown(); }

bool Audio::init() {
    shutdown();
    Impl& d = *impl_;
    if (FAILED(XAudio2Create(&d.xaudio, 0, XAUDIO2_DEFAULT_PROCESSOR))) return false;
    if (FAILED(d.xaudio->CreateMasteringVoice(&d.master, XAUDIO2_DEFAULT_CHANNELS, XAUDIO2_DEFAULT_SAMPLERATE, 0))) {
        d.xaudio.Reset();
        d.master = nullptr;
        return false;
    }

    for (int resId : kSfxResources) {
        std::vector<uint8_t> bytes;
        if (!loadResourceBytes(resId, bytes)) continue;
        auto wav = std::make_unique<WavData>();
        if (!parseWav(std::move(bytes), *wav)) continue;
        IXAudio2SourceVoice* voice = nullptr;
        if (FAILED(d.xaudio->CreateSourceVoice(&voice, &wav->format, 0, XAUDIO2_DEFAULT_FREQ_RATIO, nullptr, nullptr, nullptr)))
            continue;
        voice->SetVolume(d.sfxOn ? sfxGain(resId) : 0.0f);
        WavData* raw = wav.get();
        d.sfxStorage.push_back(std::move(wav));
        d.voiceData[resId] = raw;
        d.sfx[resId] = voice;
    }

    {
        std::vector<uint8_t> bytes;
        if (loadResourceBytes(IDR_BGM, bytes) && parseWav(std::move(bytes), d.bgmData)) {
            if (SUCCEEDED(d.xaudio->CreateSourceVoice(&d.bgm, &d.bgmData.format, 0, XAUDIO2_DEFAULT_FREQ_RATIO, nullptr, nullptr, nullptr))) {
                XAUDIO2_BUFFER buf{};
                buf.Flags = XAUDIO2_END_OF_STREAM;
                buf.AudioBytes = static_cast<UINT32>(d.bgmData.samples.size());
                buf.pAudioData = d.bgmData.samples.data();
                buf.LoopBegin = 0;
                buf.LoopLength = static_cast<UINT32>(d.bgmData.samples.size() / std::max<uint16_t>(1, d.bgmData.format.nBlockAlign));
                buf.LoopCount = XAUDIO2_LOOP_INFINITE;
                if (SUCCEEDED(d.bgm->SubmitSourceBuffer(&buf))) d.bgm->Start(0);
            }
        }
    }

    d.ready = d.master != nullptr;
    d.applyBgmVolume();
    return d.ready;
}

void Audio::shutdown() {
    Impl& d = *impl_;
    d.ready = false;
    if (d.bgm) {
        d.bgm->Stop(0);
        d.bgm->FlushSourceBuffers();
        d.bgm->DestroyVoice();
        d.bgm = nullptr;
    }
    for (auto& [id, voice] : d.sfx) {
        (void)id;
        voice->Stop(0);
        voice->FlushSourceBuffers();
        voice->DestroyVoice();
    }
    d.sfx.clear();
    d.voiceData.clear();
    d.sfxStorage.clear();
    if (d.master) {
        d.master->DestroyVoice();
        d.master = nullptr;
    }
    d.xaudio.Reset();
    d.bgmData = WavData{};
}

bool Audio::available() const { return impl_->ready; }

void Audio::play(int resourceId) {
    Impl& d = *impl_;
    if (!d.ready || !d.sfxOn) return;
    auto vit = d.sfx.find(resourceId);
    auto dit = d.voiceData.find(resourceId);
    if (vit == d.sfx.end() || dit == d.voiceData.end() || !vit->second) return;
    WavData* wav = dit->second;
    IXAudio2SourceVoice* voice = vit->second;
    voice->Stop(0);
    voice->FlushSourceBuffers();
    XAUDIO2_BUFFER buf{};
    buf.Flags = XAUDIO2_END_OF_STREAM;
    buf.AudioBytes = static_cast<UINT32>(wav->samples.size());
    buf.pAudioData = wav->samples.data();
    if (SUCCEEDED(voice->SubmitSourceBuffer(&buf))) voice->Start(0);
}

void Audio::setMusicOn(bool on) {
    impl_->musicOn = on;
    impl_->applyBgmVolume();
}

void Audio::setSfxOn(bool on) {
    impl_->sfxOn = on;
    for (auto& [id, voice] : impl_->sfx) {
        if (voice) voice->SetVolume(on ? sfxGain(id) : 0.0f);
    }
}

bool Audio::musicOn() const { return impl_->musicOn; }
bool Audio::sfxOn() const { return impl_->sfxOn; }

void Audio::restartMusic() {
    Impl& d = *impl_;
    if (!d.ready || !d.bgm) return;
    d.bgm->Stop(0);
    d.bgm->FlushSourceBuffers();
    XAUDIO2_BUFFER buf{};
    buf.Flags = XAUDIO2_END_OF_STREAM;
    buf.AudioBytes = static_cast<UINT32>(d.bgmData.samples.size());
    buf.pAudioData = d.bgmData.samples.data();
    buf.LoopBegin = 0;
    buf.LoopLength = static_cast<UINT32>(d.bgmData.samples.size() / std::max<uint16_t>(1, d.bgmData.format.nBlockAlign));
    buf.LoopCount = XAUDIO2_LOOP_INFINITE;
    if (SUCCEEDED(d.bgm->SubmitSourceBuffer(&buf))) d.bgm->Start(0);
    d.applyBgmVolume();
}

} // namespace audio
