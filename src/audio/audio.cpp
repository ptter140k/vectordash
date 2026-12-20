#include "vectordash/audio.hpp"

#include <raylib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace vectordash {
namespace {

constexpr unsigned int kSampleRate = 22050;
constexpr float kPi = 3.14159265358979323846F;
constexpr float kReferenceBpm = 128.0F;
constexpr int kBarsPerLoop = 8;
constexpr int kBeatsPerBar = 4;
constexpr int kBeatsPerLoop = kBarsPerLoop * kBeatsPerBar;
constexpr std::size_t kLoopCrossfadeFrames = 128;
constexpr std::size_t kMusicTrackCount = 4;

struct RuntimeAudio {
    std::array<Music, kMusicTrackCount> music{};
    // raudio's WAV decoder retains its source pointer for streaming, so these
    // buffers must outlive the corresponding Music stream.
    std::array<std::vector<unsigned char>, kMusicTrackCount> musicData{};
    std::array<bool, kMusicTrackCount> musicReady{};
    std::array<Sound, 6> effects{};
    std::array<bool, 6> effectReady{};
    Sound beatTick{};
    bool beatTickReady{};
    bool deviceReady{};
    bool initialized{};
    int activeTrack{-1};
    long long lastBeat{-1};
    double lastBeatTime{};
    double stalledGameplayTime{};
    bool hasBeatTime{};
    bool musicPaused{};
    float musicVolume{0.55F};
    float effectsVolume{0.8F};
};

RuntimeAudio gAudio;

void pushU16(std::vector<unsigned char>& output, std::uint16_t value) {
    output.push_back(static_cast<unsigned char>(value & 0xffU));
    output.push_back(static_cast<unsigned char>((value >> 8U) & 0xffU));
}

void pushU32(std::vector<unsigned char>& output, std::uint32_t value) {
    output.push_back(static_cast<unsigned char>(value & 0xffU));
    output.push_back(static_cast<unsigned char>((value >> 8U) & 0xffU));
    output.push_back(static_cast<unsigned char>((value >> 16U) & 0xffU));
    output.push_back(static_cast<unsigned char>((value >> 24U) & 0xffU));
}

std::vector<unsigned char> encodeWave(const std::vector<std::int16_t>& samples) {
    const auto sampleBytes = static_cast<std::uint32_t>(samples.size() * sizeof(std::int16_t));
    std::vector<unsigned char> bytes;
    bytes.reserve(44U + sampleBytes);
    bytes.insert(bytes.end(), {'R', 'I', 'F', 'F'});
    pushU32(bytes, 36U + sampleBytes);
    bytes.insert(bytes.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '});
    pushU32(bytes, 16U);
    pushU16(bytes, 1U);
    pushU16(bytes, 1U);
    pushU32(bytes, kSampleRate);
    pushU32(bytes, kSampleRate * 2U);
    pushU16(bytes, 2U);
    pushU16(bytes, 16U);
    bytes.insert(bytes.end(), {'d', 'a', 't', 'a'});
    pushU32(bytes, sampleBytes);
    for (const std::int16_t sample : samples) {
        pushU16(bytes, static_cast<std::uint16_t>(sample));
    }
    return bytes;
}

std::int16_t toSample(float value) {
    value = std::clamp(value, -0.98F, 0.98F);
    return static_cast<std::int16_t>(value * 32767.0F);
}

float sine(float frequency, float time) {
    return std::sin(2.0F * kPi * frequency * time);
}

float sweptSine(float startFrequency, float endFrequency, float time, float duration) {
    const float sweepRate = (endFrequency - startFrequency) / duration;
    const float phaseCycles = startFrequency * time + 0.5F * sweepRate * time * time;
    return std::sin(2.0F * kPi * phaseCycles);
}

float noiseAt(std::uint32_t index) {
    index ^= index >> 16U;
    index *= 0x7feb352dU;
    index ^= index >> 15U;
    index *= 0x846ca68bU;
    index ^= index >> 16U;
    return static_cast<float>(index & 0x00ffffffU) / 8388607.5F - 1.0F;
}

std::vector<std::int16_t> makeCue(int cue) {
    float duration = 0.12F;
    switch (cue) {
    case 0: duration = 0.11F; break; // jump
    case 1: duration = 0.34F; break; // death
    case 2: duration = 0.68F; break; // completion
    case 3: duration = 0.17F; break; // collectible
    case 4: duration = 0.31F; break; // checkpoint
    default: duration = 0.075F; break; // button
    }

    const auto frameCount = static_cast<std::size_t>(duration * static_cast<float>(kSampleRate));
    std::vector<std::int16_t> result(frameCount);
    constexpr std::array<float, 5> victoryNotes{523.25F, 659.25F, 783.99F, 1046.5F, 1174.66F};

    for (std::size_t index = 0; index < frameCount; ++index) {
        const float time = static_cast<float>(index) / static_cast<float>(kSampleRate);
        float sample = 0.0F;
        if (cue == 0) {
            const float p = time / duration;
            const float env = std::min(time / 0.008F, 1.0F) * std::pow(1.0F - p, 0.8F);
            sample = (sweptSine(340.0F, 770.0F, time, duration) +
                      0.2F * sweptSine(680.0F, 1540.0F, time, duration)) * env * 0.38F;
        } else if (cue == 1) {
            const float p = time / duration;
            const float env = std::min(time / 0.012F, 1.0F) * std::pow(1.0F - p, 0.55F);
            sample = (sweptSine(530.0F, 92.0F, time, duration) +
                      0.28F * sweptSine(1060.0F, 184.0F, time, duration)) * env * 0.42F;
            sample += noiseAt(static_cast<std::uint32_t>(index) * 13U) * env * 0.055F;
        } else if (cue == 2) {
            const float noteLength = 0.132F;
            const int note = std::min(static_cast<int>(time / noteLength), 4);
            const float within = time - static_cast<float>(note) * noteLength;
            const float env = std::min(within / 0.008F, 1.0F) * std::exp(-within * 2.5F);
            const float noteFrequency = victoryNotes[static_cast<std::size_t>(note)];
            sample = (sine(noteFrequency, time) + 0.18F * sine(noteFrequency * 1.5F, time)) * env * 0.31F;
            if (time > 0.54F) {
                const float tail = (time - 0.54F) / 0.14F;
                sample += (sine(1567.98F, time) + 0.35F * sine(2093.0F, time)) * std::exp(-tail * 5.0F) * 0.1F;
            }
        } else if (cue == 3) {
            const float p = time / duration;
            const float env = std::min(time / 0.004F, 1.0F) * std::pow(1.0F - p, 1.15F);
            sample = (sweptSine(900.0F, 1570.0F, time, duration) +
                      0.28F * sweptSine(1800.0F, 3140.0F, time, duration)) * env * 0.31F;
        } else if (cue == 4) {
            const float noteLength = 0.14F;
            const int note = time < noteLength ? 0 : 1;
            const float within = note == 0 ? time : time - noteLength;
            const float freq = note == 0 ? 587.33F : 880.0F;
            const float env = std::min(within / 0.008F, 1.0F) * std::exp(-within * 5.0F);
            sample = (sine(freq, time) + 0.18F * sine(freq * 2.0F, time) +
                      0.08F * sine(freq * 3.0F, time)) * env * 0.33F;
        } else {
            const float p = time / duration;
            const float env = std::min(time / 0.004F, 1.0F) * (1.0F - p);
            sample = sweptSine(650.0F, 820.0F, time, duration) * env * 0.19F;
            sample += noiseAt(static_cast<std::uint32_t>(index) * 7U) * std::exp(-time * 90.0F) * 0.05F;
        }
        result[index] = toSample(sample);
    }
    return result;
}

std::vector<std::int16_t> makeBeatTick() {
    constexpr float duration = 0.024F;
    constexpr std::size_t frames = static_cast<std::size_t>(duration * static_cast<float>(kSampleRate));
    std::vector<std::int16_t> samples(frames);
    for (std::size_t index = 0; index < frames; ++index) {
        const float time = static_cast<float>(index) / static_cast<float>(kSampleRate);
        const float env = std::exp(-time * 118.0F);
        samples[index] = toSample((sine(1320.0F, time) + 0.22F * sine(2640.0F, time)) * env * 0.22F);
    }
    return samples;
}

std::vector<std::int16_t> makeMusic(int style) {
    constexpr float beatLength = 60.0F / kReferenceBpm;
    constexpr float duration = static_cast<float>(kBeatsPerLoop) * beatLength;
    const auto frameCount = static_cast<std::size_t>(duration * static_cast<float>(kSampleRate));
    std::vector<std::int16_t> raw(frameCount);
    const bool menu = style == 0;
    const int variant = std::clamp(style - 1, 0, 2);

    constexpr std::array<float, 4> menuRoots{73.42F, 87.31F, 98.0F, 65.41F};
    constexpr std::array<std::array<float, 4>, 3> levelRoots{{
        {73.42F, 87.31F, 98.0F, 65.41F},  // D minor: open and spacious
        {82.41F, 98.0F, 110.0F, 73.42F},  // E minor: brighter and busier
        {61.74F, 73.42F, 82.41F, 55.0F}   // B minor: lower and more tense
    }};
    constexpr std::array<std::array<float, 8>, 3> levelMelodies{{
        {293.66F, 349.23F, 440.0F, 392.0F, 523.25F, 440.0F, 392.0F, 349.23F},
        {329.63F, 392.0F, 493.88F, 440.0F, 587.33F, 493.88F, 659.25F, 587.33F},
        {246.94F, 293.66F, 370.0F, 329.63F, 440.0F, 370.0F, 493.88F, 440.0F}
    }};
    constexpr std::array<float, 8> menuMelody{587.33F, 523.25F, 440.0F, 392.0F,
                                               440.0F, 523.25F, 698.46F, 587.33F};

    for (std::size_t index = 0; index < frameCount; ++index) {
        const float time = static_cast<float>(index) / static_cast<float>(kSampleRate);
        const float beatPosition = time / beatLength;
        const int beatIndex = static_cast<int>(beatPosition);
        const int beatInBar = beatIndex % kBeatsPerBar;
        const int bar = (beatIndex / kBeatsPerBar) % kBarsPerLoop;
        const float withinBeat = beatPosition - static_cast<float>(beatIndex);
        const float beatTime = withinBeat * beatLength;
        const float root = menu ? menuRoots[static_cast<std::size_t>(bar % 4)]
                                : levelRoots[static_cast<std::size_t>(variant)][static_cast<std::size_t>(bar % 4)];

        const float bassPulse = std::exp(-withinBeat * (menu ? 1.5F : 2.8F));
        const bool accentedBeat = beatInBar == 0 || beatInBar == 2;
        float sidechain = 1.0F;
        if (!menu && accentedBeat) {
            sidechain -= 0.25F * std::exp(-beatTime * 18.0F);
        }
        float sample = 0.0F;
        const float bassRoot = menu ? root * 0.5F : root;
        sample += sine(bassRoot, time) * bassPulse * sidechain * (menu ? 0.17F : 0.2F);
        sample += sine(bassRoot * 2.0F, time) * bassPulse * sidechain * 0.045F;

        bool kick{};
        bool snare{};
        if (!menu) {
            const int eighthIndex = static_cast<int>(beatPosition * 2.0F) % 8;
            const float eighthPhase = beatPosition * 2.0F - std::floor(beatPosition * 2.0F);
            const bool offbeatKick = variant == 1 && (eighthIndex == 3 || eighthIndex == 7) && eighthPhase < 0.08F;
            const bool syncopatedKick = variant == 2 && eighthIndex == 5 && eighthPhase < 0.08F;
            kick = accentedBeat && withinBeat < 0.08F;
            kick = kick || offbeatKick || syncopatedKick;
            snare = beatInBar == 1 || beatInBar == 3;
        } else {
            snare = beatInBar == 3 && withinBeat < 0.04F;
        }

        if (kick) {
            const float kickEnv = std::exp(-beatTime * 19.0F);
            sample += sweptSine(76.0F, 42.0F, beatTime, 0.11F) * kickEnv * (variant == 2 ? 0.45F : 0.4F);
            sample += noiseAt(static_cast<std::uint32_t>(index) * 11U) * std::exp(-beatTime * 90.0F) * 0.045F;
        }
        if (snare) {
            const float snareEnv = std::exp(-beatTime * 25.0F);
            const float noise = noiseAt(static_cast<std::uint32_t>(index) * 5U + static_cast<std::uint32_t>(bar * 31 + beatInBar));
            sample += noise * snareEnv * (menu ? 0.045F : (variant == 2 ? 0.13F : 0.105F));
            sample += (sine(184.0F, time) + 0.25F * sine(290.0F, time)) * snareEnv * (menu ? 0.022F : 0.08F);
        }

        const float hatRate = menu ? 1.0F : (variant == 2 ? 4.0F : 2.0F);
        const float hatPosition = beatPosition * hatRate;
        const float hatPhase = hatPosition - std::floor(hatPosition);
        const bool hatHit = hatPhase < 0.055F && (menu ? beatInBar == 0 || beatInBar == 2 : true);
        if (hatHit) {
            const float hatTime = hatPhase * beatLength / hatRate;
            const float hatEnv = std::exp(-hatTime * 75.0F);
            const float rawNoise = noiseAt(static_cast<std::uint32_t>(index) * 17U + static_cast<std::uint32_t>(bar * 101));
            const float highPassNoise = rawNoise - 0.7F * noiseAt(static_cast<std::uint32_t>(index - (index > 0 ? 1U : 0U)) * 17U + static_cast<std::uint32_t>(bar * 101));
            const float hatLevel = menu ? 0.017F : (variant == 2 ? 0.025F : 0.034F);
            sample += (highPassNoise + 0.2F * sine(7600.0F, time)) * hatEnv * hatLevel;
        }

        const float stepBeats = menu ? 2.0F : (variant == 1 ? 1.0F : (variant == 2 ? 0.5F : 1.0F));
        const float stepPosition = beatPosition / stepBeats;
        const int noteIndex = static_cast<int>(stepPosition) % 8;
        const float noteTime = (stepPosition - std::floor(stepPosition)) * stepBeats * beatLength;
        const float lead = menu ? menuMelody[static_cast<std::size_t>(noteIndex)]
                                : levelMelodies[static_cast<std::size_t>(variant)][static_cast<std::size_t>(noteIndex)];
        const float leadEnv = std::exp(-noteTime * (menu ? 1.0F : (variant == 2 ? 3.1F : 2.1F)));
        const float leadOctave = variant == 2 ? 2.0F : 1.0F;
        sample += (sine(lead * leadOctave, time) + 0.16F * sine(lead * leadOctave * 2.0F, time) +
                   (menu ? 0.06F * sine(lead * 0.5F, time) : 0.0F)) * leadEnv * (menu ? 0.065F : 0.09F);

        if (menu) {
            const float padEnv = 0.72F + 0.28F * std::cos(2.0F * kPi * withinBeat * 0.25F);
            sample += (sine(root * 2.0F, time) + sine(root * 3.0F, time)) * padEnv * 0.026F;
        } else if (variant == 2 && beatInBar == 3 && withinBeat > 0.4F) {
            sample += sine(lead * 1.5F, time) * std::exp(-(withinBeat - 0.4F) * 4.0F) * 0.035F;
        }

        raw[index] = toSample(sample);
    }

    // Crossfade the loop tail into its opening frames, then start playback just
    // after that overlap. The resulting buffer begins and ends on adjacent
    // samples, avoiding both a click and the dead-air dip from a fade-to-zero.
    std::vector<std::int16_t> loop;
    loop.reserve(raw.size() - kLoopCrossfadeFrames);
    for (std::size_t index = kLoopCrossfadeFrames; index < raw.size() - kLoopCrossfadeFrames; ++index) {
        loop.push_back(raw[index]);
    }
    for (std::size_t index = 0; index < kLoopCrossfadeFrames; ++index) {
        const float blend = static_cast<float>(index) / static_cast<float>(kLoopCrossfadeFrames - 1U);
        const float tail = static_cast<float>(raw[raw.size() - kLoopCrossfadeFrames + index]);
        const float head = static_cast<float>(raw[index]);
        loop.push_back(toSample((1.0F - blend) * tail / 32767.0F + blend * head / 32767.0F));
    }
    return loop;
}

Sound soundFromSamples(const std::vector<std::int16_t>& samples) {
    Wave wave{};
    wave.frameCount = static_cast<unsigned int>(samples.size());
    wave.sampleRate = kSampleRate;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = const_cast<std::int16_t*>(samples.data());
    return LoadSoundFromWave(wave);
}

float musicPitchFor(float sourceDuration, float bpm);

void beginTrack(int track, float bpm) {
    if (track < 0 || track >= static_cast<int>(gAudio.music.size()) || !gAudio.musicReady[static_cast<std::size_t>(track)]) {
        return;
    }
    if (gAudio.activeTrack >= 0 && gAudio.activeTrack != track && gAudio.musicReady[static_cast<std::size_t>(gAudio.activeTrack)]) {
        StopMusicStream(gAudio.music[static_cast<std::size_t>(gAudio.activeTrack)]);
    }
    if (gAudio.activeTrack != track) {
        gAudio.activeTrack = track;
        gAudio.lastBeat = -1;
        gAudio.hasBeatTime = false;
        gAudio.stalledGameplayTime = 0.0;
        gAudio.musicPaused = false;
        gAudio.music[static_cast<std::size_t>(track)].looping = true;
        SetMusicVolume(gAudio.music[static_cast<std::size_t>(track)], gAudio.musicVolume);
        PlayMusicStream(gAudio.music[static_cast<std::size_t>(track)]);
    }
    const float sourceDuration = GetMusicTimeLength(gAudio.music[static_cast<std::size_t>(track)]);
    if (sourceDuration > 0.0F) {
        SetMusicPitch(gAudio.music[static_cast<std::size_t>(track)],
                      musicPitchFor(sourceDuration, bpm));
    }
}

float musicPitchFor(float sourceDuration, float bpm) {
    const float targetDuration = static_cast<float>(kBeatsPerLoop) * 60.0F / std::clamp(bpm, 40.0F, 300.0F);
    if (sourceDuration <= 0.0F || targetDuration <= 0.0F) return 1.0F;
    return std::clamp(sourceDuration / targetDuration, 0.6F, 1.6F);
}

int trackForLevel(float bpm) {
    if (bpm < 122.0F) return 1;
    if (bpm < 140.0F) return 2;
    return 3;
}

float expectedMusicPosition(int track, double beatTime, float bpm) {
    const Music music = gAudio.music[static_cast<std::size_t>(track)];
    const float sourceDuration = GetMusicTimeLength(music);
    if (sourceDuration <= 0.0F) return 0.0F;
    const float pitch = musicPitchFor(sourceDuration, bpm);
    const double position = std::fmod(std::max(beatTime, 0.0) * static_cast<double>(pitch),
                                      static_cast<double>(sourceDuration));
    return static_cast<float>(position);
}

float loopDistance(float first, float second, float duration) {
    if (duration <= 0.0F) return std::fabs(first - second);
    const float direct = std::fabs(first - second);
    return std::min(direct, duration - std::min(direct, duration));
}

} // namespace

bool AudioSystem::initialize() noexcept {
    if (gAudio.initialized) {
        ready_ = gAudio.deviceReady;
        return ready_;
    }
    gAudio.initialized = true;
    InitAudioDevice();
    gAudio.deviceReady = IsAudioDeviceReady();
    ready_ = gAudio.deviceReady;
    if (!ready_) {
        return false;
    }

    for (int track = 0; track < static_cast<int>(kMusicTrackCount); ++track) {
        const auto pcm = makeMusic(track);
        gAudio.musicData[static_cast<std::size_t>(track)] = encodeWave(pcm);
        const auto& encoded = gAudio.musicData[static_cast<std::size_t>(track)];
        gAudio.music[static_cast<std::size_t>(track)] = LoadMusicStreamFromMemory(
            ".wav", encoded.data(), static_cast<int>(encoded.size()));
        gAudio.musicReady[static_cast<std::size_t>(track)] = IsMusicValid(gAudio.music[static_cast<std::size_t>(track)]);
        if (gAudio.musicReady[static_cast<std::size_t>(track)]) {
            gAudio.music[static_cast<std::size_t>(track)].looping = true;
            SetMusicVolume(gAudio.music[static_cast<std::size_t>(track)], gAudio.musicVolume);
        }
    }

    constexpr int effectCount = 6;
    for (int cue = 0; cue < effectCount; ++cue) {
        const auto pcm = makeCue(cue);
        gAudio.effects[static_cast<std::size_t>(cue)] = soundFromSamples(pcm);
        gAudio.effectReady[static_cast<std::size_t>(cue)] = IsSoundValid(gAudio.effects[static_cast<std::size_t>(cue)]);
        if (gAudio.effectReady[static_cast<std::size_t>(cue)]) {
            SetSoundVolume(gAudio.effects[static_cast<std::size_t>(cue)], gAudio.effectsVolume);
        }
    }
    const auto tick = makeBeatTick();
    gAudio.beatTick = soundFromSamples(tick);
    gAudio.beatTickReady = IsSoundValid(gAudio.beatTick);
    if (gAudio.beatTickReady) {
        SetSoundVolume(gAudio.beatTick, gAudio.effectsVolume * 0.12F);
    }
    return ready_;
}

void AudioSystem::update(double beatTime, float bpm, bool menuMode) noexcept {
    if (!ready_ || !IsAudioDeviceReady()) {
        return;
    }
    const float safeBpm = menuMode ? kReferenceBpm : (bpm > 1.0F ? bpm : kReferenceBpm);
    const int track = menuMode ? 0 : trackForLevel(safeBpm);
    const bool trackChanged = track != gAudio.activeTrack;
    beginTrack(track, safeBpm);
    if (gAudio.activeTrack >= 0 && gAudio.musicReady[static_cast<std::size_t>(gAudio.activeTrack)]) {
        const int active = gAudio.activeTrack;
        Music music = gAudio.music[static_cast<std::size_t>(active)];
        if (trackChanged) {
            SeekMusicStream(music, expectedMusicPosition(active, beatTime, safeBpm));
            gAudio.lastBeatTime = beatTime;
            gAudio.hasBeatTime = true;
        }

        const bool timeWentBack = gAudio.hasBeatTime && beatTime + 0.0001 < gAudio.lastBeatTime;
        if (timeWentBack) {
            // Restarting a run resets its deterministic simulation clock.
            gAudio.lastBeat = -1;
            gAudio.stalledGameplayTime = 0.0;
            SeekMusicStream(music, expectedMusicPosition(active, beatTime, safeBpm));
            if (gAudio.musicPaused) {
                ResumeMusicStream(music);
                gAudio.musicPaused = false;
            }
        }

        const bool gameTimeAdvanced = !gAudio.hasBeatTime || beatTime > gAudio.lastBeatTime + 0.0001;
        if (!menuMode && !timeWentBack && !gameTimeAdvanced) {
            gAudio.stalledGameplayTime += std::max(0.0F, GetFrameTime());
            if (gAudio.stalledGameplayTime >= 0.12 && !gAudio.musicPaused) {
                PauseMusicStream(music);
                gAudio.musicPaused = true;
            }
        } else {
            gAudio.stalledGameplayTime = 0.0;
            if (gAudio.musicPaused) {
                SeekMusicStream(music, expectedMusicPosition(active, beatTime, safeBpm));
                ResumeMusicStream(music);
                gAudio.musicPaused = false;
            }
        }
        gAudio.lastBeatTime = beatTime;
        gAudio.hasBeatTime = true;

        if (!gAudio.musicPaused) {
            const float sourceDuration = GetMusicTimeLength(music);
            const float expected = expectedMusicPosition(active, beatTime, safeBpm);
            const float actual = GetMusicTimePlayed(music);
            if (loopDistance(actual, expected, sourceDuration) > 0.3F) {
                SeekMusicStream(music, expected);
            }
            UpdateMusicStream(music);
        }
    }

    const long long beat = static_cast<long long>(std::floor(beatTime * static_cast<double>(safeBpm) / 60.0));
    if (gAudio.lastBeat < 0) {
        gAudio.lastBeat = beat;
    } else if (beat > gAudio.lastBeat) {
        gAudio.lastBeat = beat;
        if (!menuMode && gAudio.beatTickReady) {
            PlaySound(gAudio.beatTick);
        }
    }
}

void AudioSystem::play(AudioCue cue) noexcept {
    if (!ready_ || !IsAudioDeviceReady()) {
        return;
    }
    if (cue == AudioCue::Menu) {
        beginTrack(0, kReferenceBpm);
        return;
    }
    const int index = static_cast<int>(cue) - static_cast<int>(AudioCue::Jump);
    if (index >= 0 && index < static_cast<int>(gAudio.effects.size()) && gAudio.effectReady[static_cast<std::size_t>(index)]) {
        PlaySound(gAudio.effects[static_cast<std::size_t>(index)]);
    }
}

void AudioSystem::setVolumes(float music, float effects) noexcept {
    gAudio.musicVolume = std::clamp(music, 0.0F, 1.0F);
    gAudio.effectsVolume = std::clamp(effects, 0.0F, 1.0F);
    if (!ready_ || !IsAudioDeviceReady()) {
        return;
    }
    for (std::size_t i = 0; i < gAudio.music.size(); ++i) {
        if (gAudio.musicReady[i]) {
            SetMusicVolume(gAudio.music[i], gAudio.musicVolume);
        }
    }
    for (std::size_t i = 0; i < gAudio.effects.size(); ++i) {
        if (gAudio.effectReady[i]) {
            SetSoundVolume(gAudio.effects[i], gAudio.effectsVolume);
        }
    }
    if (gAudio.beatTickReady) {
        SetSoundVolume(gAudio.beatTick, gAudio.effectsVolume * 0.12F);
    }
}

void AudioSystem::shutdown() noexcept {
    if (gAudio.deviceReady && IsAudioDeviceReady()) {
        for (std::size_t i = 0; i < gAudio.music.size(); ++i) {
            if (gAudio.musicReady[i]) {
                StopMusicStream(gAudio.music[i]);
                UnloadMusicStream(gAudio.music[i]);
            }
        }
        for (std::size_t i = 0; i < gAudio.effects.size(); ++i) {
            if (gAudio.effectReady[i]) {
                UnloadSound(gAudio.effects[i]);
            }
        }
        if (gAudio.beatTickReady) {
            UnloadSound(gAudio.beatTick);
        }
        CloseAudioDevice();
    }
    gAudio = RuntimeAudio{};
    ready_ = false;
}

bool AudioSystem::available() const noexcept {
    return ready_ && IsAudioDeviceReady();
}

} // namespace vectordash
