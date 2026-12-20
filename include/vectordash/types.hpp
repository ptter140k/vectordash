#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace vectordash {

struct Vec2 {
    float x{};
    float y{};
};

struct Color4 {
    std::uint8_t r{};
    std::uint8_t g{};
    std::uint8_t b{};
    std::uint8_t a{255};
};

struct Theme {
    Color4 skyTop{12, 14, 42, 255};
    Color4 skyBottom{37, 17, 91, 255};
    Color4 accent{46, 235, 220, 255};
    Color4 accentAlt{183, 81, 255, 255};
    Color4 highlight{229, 255, 105, 255};
    Color4 floor{24, 23, 56, 255};
};

enum class GameScreen : std::uint8_t {
    Menu,
    Levels,
    Playing,
    Paused,
    Settings,
    Customize,
    Results
};

enum class ObjectKind : std::uint8_t {
    Solid,
    Spike,
    MovingBlock,
    GravityReverse,
    JumpPad,
    AirJumpOrb,
    SpeedBoost,
    SpeedBrake,
    Collectible,
    Checkpoint,
    FinishLine
};

struct LevelObject {
    ObjectKind kind{ObjectKind::Solid};
    float x{};
    float y{};
    float width{};
    float height{};
    float amplitude{};
    float phase{};
    float value{};
};

struct LevelData {
    std::string id;
    std::string title;
    std::string subtitle;
    float bpm{128.0F};
    float length{9000.0F};
    float scrollSpeed{320.0F};
    Theme theme{};
    std::vector<LevelObject> objects;
};

struct PlayerState {
    float worldX{150.0F};
    float y{0.0F};
    float verticalVelocity{};
    float size{38.0F};
    float rotation{};
    float jumpBuffer{};
    float coyoteTime{};
    float heldJumpTime{};
    float speedMultiplier{1.0F};
    int gravityDirection{1};
    int checkpointIndex{-1};
    float checkpointX{150.0F};
    bool grounded{true};
    bool alive{true};
    bool complete{};
    bool usedAirJump{};
};

struct InputFrame {
    bool jumpPressed{};
    bool jumpHeld{};
    bool restartPressed{};
    bool escapePressed{};
    bool confirmPressed{};
    bool practiceTogglePressed{};
    float horizontal{};
    float vertical{};
};

struct GameSettings {
    int width{1280};
    int height{720};
    int fpsLimit{144};
    float musicVolume{0.55F};
    float effectsVolume{0.8F};
    bool fullscreen{};
    bool borderless{};
    bool vsync{};
    bool particles{true};
    bool screenShake{true};
    bool beatFlash{true};
    bool practiceDefault{};
    int characterStyle{};
};

struct LevelProgress {
    int attempts{};
    int bestPercent{};
    int collectibles{};
    bool completed{};
};

struct RenderFrame {
    GameScreen screen{GameScreen::Menu};
    const LevelData* level{};
    PlayerState player{};
    float cameraX{};
    float elapsed{};
    float progress{};
    int attempts{};
    int collectibles{};
    bool practice{};
    bool beatFlash{};
};

struct UiModel {
    GameScreen screen{GameScreen::Menu};
    const std::vector<LevelData>* levels{};
    const std::vector<LevelProgress>* progress{};
    const GameSettings* settings{};
    int selectedLevel{};
    int attempts{};
    int bestPercent{};
    int collectibleCount{};
    float runPercent{};
    float time{};
    bool practice{};
    bool audioAvailable{};
    bool runFailed{};
    bool completed{};
    int characterStyle{};
};

} // namespace vectordash
