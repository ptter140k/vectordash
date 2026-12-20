#pragma once

#include "vectordash/types.hpp"

namespace vectordash {

enum class UiCommand : std::uint8_t {
    None,
    StartSelected,
    PreviousLevel,
    NextLevel,
    OpenLevels,
    OpenSettings,
    OpenCustomize,
    Back,
    TogglePause,
    Restart,
    TogglePractice,
    RetryRun,
    ReturnToMenu,
    SetFpsLimit,
    SetResolution,
    ToggleVsync,
    ToggleFullscreen,
    CycleDisplayMode,
    ChangeMusicVolume,
    ChangeEffectsVolume,
    ToggleParticles,
    ToggleShake,
    CycleCharacter,
    Exit
};

struct UiResult {
    UiCommand command{UiCommand::None};
    int value{};
};

UiResult drawUi(const UiModel& model, int width, int height);
void shutdownUi() noexcept;

} // namespace vectordash
