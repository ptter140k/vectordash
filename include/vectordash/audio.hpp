#pragma once

#include <cstdint>

namespace vectordash {

enum class AudioCue : std::uint8_t {
    Menu,
    Jump,
    Death,
    Complete,
    Collectible,
    Checkpoint,
    Button
};

class AudioSystem {
public:
    bool initialize() noexcept;
    void update(double beatTime, float bpm, bool menuMode) noexcept;
    void play(AudioCue cue) noexcept;
    void setVolumes(float music, float effects) noexcept;
    void shutdown() noexcept;
    bool available() const noexcept;

private:
    bool ready_{};
};

} // namespace vectordash
