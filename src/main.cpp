#include "vectordash/audio.hpp"
#include "vectordash/levels.hpp"
#include "vectordash/physics.hpp"
#include "vectordash/rendering.hpp"
#include "vectordash/ui.hpp"
#include "vectordash/types.hpp"

#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace vectordash;

constexpr float kFloorY = 610.0F;
constexpr float kCeilingY = 110.0F;
constexpr float kFixedStep = 1.0F / 240.0F;

struct Session {
    GameSettings settings{};
    std::vector<LevelData> levels;
    std::vector<LevelProgress> progress;
    int selectedLevel{};
    GameScreen screen{GameScreen::Menu};
    PlayerState player{};
    AudioSystem audio{};
    float accumulator{};
    float simTime{};
    float uiTime{};
    bool jumpPressPending{};
    int runCollectibles{};
    bool practice{};
    bool runFailed{};
    bool completed{};
    bool quitRequested{};
};

std::filesystem::path userDataDirectory() {
#if defined(PLATFORM_ANDROID)
    // raylib routes relative file I/O to NativeActivity's private data directory.
    return std::filesystem::path(".");
#else
#if defined(_WIN32)
    if (const char* appData = std::getenv("APPDATA"); appData != nullptr && *appData != '\0') {
        return std::filesystem::path(appData) / "VectorDash";
    }
#endif
    if (const char* dataHome = std::getenv("XDG_DATA_HOME");
        dataHome != nullptr && *dataHome != '\0') {
        return std::filesystem::path(dataHome) / "vectordash";
    }
    if (const char* home = std::getenv("HOME"); home != nullptr && *home != '\0') {
        return std::filesystem::path(home) / ".local" / "share" / "vectordash";
    }
    return std::filesystem::current_path() / ".vectordash";
#endif
}

std::filesystem::path profilePath() {
    return userDataDirectory() / "profile.ini";
}

#if !defined(PLATFORM_ANDROID)
std::filesystem::path assetDirectory() {
    std::error_code ec;
    const std::filesystem::path besideExecutable =
        std::filesystem::path(GetApplicationDirectory()) / "assets";
    if (std::filesystem::is_directory(besideExecutable / "levels", ec)) {
        return besideExecutable;
    }
    return std::filesystem::current_path() / "assets";
}
#endif

#if defined(PLATFORM_ANDROID)
std::vector<LevelData> loadAndroidLevels(std::string* error) {
    if (error) error->clear();
    constexpr const char* files[] = {
        "levels/01-neon-awakening.vdl",
        "levels/02-circuit-breaker.vdl",
        "levels/03-event-horizon.vdl",
    };
    std::vector<LevelData> levels;
    for (const char* path : files) {
        char* text = LoadFileText(path);
        // Some raylib Android packaging setups retain the source assets/ prefix.
        if (text == nullptr) {
            const std::string alternate = std::string("assets/") + path;
            text = LoadFileText(alternate.c_str());
        }
        if (text == nullptr) {
            if (error) *error += std::string(path) + ": could not open Android asset\n";
            continue;
        }
        std::string parseError;
        auto level = LevelRepository::parseText(text, &parseError);
        UnloadFileText(text);
        if (!level) {
            if (error) *error += std::string(path) + ": " + parseError + "\n";
            continue;
        }
        levels.push_back(std::move(*level));
    }
    return levels;
}
#endif

int parseInt(const std::string& value, int fallback) {
    try {
        std::size_t parsed{};
        const int result = std::stoi(value, &parsed);
        return parsed == value.size() ? result : fallback;
    } catch (...) {
        return fallback;
    }
}

float parseFloat(const std::string& value, float fallback) {
    try {
        std::size_t parsed{};
        const float result = std::stof(value, &parsed);
        return parsed == value.size() && std::isfinite(result) ? result : fallback;
    } catch (...) {
        return fallback;
    }
}

bool parseBool(const std::string& value, bool fallback) {
    if (value == "1" || value == "true") return true;
    if (value == "0" || value == "false") return false;
    return fallback;
}

void loadProfile(Session& session) {
    session.progress.assign(session.levels.size(), {});
    std::istringstream input;
#if defined(PLATFORM_ANDROID)
    const std::string profileName = profilePath().string();
    char* profileText = LoadFileText(profileName.c_str());
    if (profileText == nullptr) return;
    input.str(profileText);
    UnloadFileText(profileText);
#else
    std::ifstream profileFile(profilePath());
    if (!profileFile) return;
    std::ostringstream profileContents;
    profileContents << profileFile.rdbuf();
    input.str(profileContents.str());
#endif

    std::string line;
    while (std::getline(input, line)) {
        const auto equals = line.find('=');
        if (equals == std::string::npos) continue;
        const std::string key = line.substr(0, equals);
        const std::string value = line.substr(equals + 1);
        if (key == "width") session.settings.width = parseInt(value, session.settings.width);
        else if (key == "height") session.settings.height = parseInt(value, session.settings.height);
        else if (key == "fps") session.settings.fpsLimit = parseInt(value, session.settings.fpsLimit);
        else if (key == "music") session.settings.musicVolume = parseFloat(value, session.settings.musicVolume);
        else if (key == "effects") session.settings.effectsVolume = parseFloat(value, session.settings.effectsVolume);
        else if (key == "fullscreen") session.settings.fullscreen = parseBool(value, session.settings.fullscreen);
        else if (key == "borderless") session.settings.borderless = parseBool(value, session.settings.borderless);
        else if (key == "vsync") session.settings.vsync = parseBool(value, session.settings.vsync);
        else if (key == "particles") session.settings.particles = parseBool(value, session.settings.particles);
        else if (key == "shake") session.settings.screenShake = parseBool(value, session.settings.screenShake);
        else if (key == "practice") session.settings.practiceDefault = parseBool(value, session.settings.practiceDefault);
        else if (key == "style") session.settings.characterStyle = parseInt(value, session.settings.characterStyle);
        else if (key.starts_with("progress.")) {
            const std::string id = key.substr(9);
            const auto level = std::find_if(session.levels.begin(), session.levels.end(),
                [&id](const LevelData& item) { return item.id == id; });
            if (level == session.levels.end()) continue;
            const auto index = static_cast<std::size_t>(level - session.levels.begin());
            std::istringstream fields(value);
            std::string attempts;
            std::string best;
            std::string collectibles;
            std::string complete;
            if (std::getline(fields, attempts, ',') && std::getline(fields, best, ',') &&
                std::getline(fields, collectibles, ',') && std::getline(fields, complete, ',')) {
                session.progress[index].attempts = std::max(0, parseInt(attempts, 0));
                session.progress[index].bestPercent = std::clamp(parseInt(best, 0), 0, 100);
                session.progress[index].collectibles = std::max(0, parseInt(collectibles, 0));
                session.progress[index].completed = parseBool(complete, false);
            }
        }
    }

    session.settings.width = std::clamp(session.settings.width, 800, 3840);
    session.settings.height = std::clamp(session.settings.height, 600, 2160);
    if (session.settings.fpsLimit != 0 && session.settings.fpsLimit < 30) {
        session.settings.fpsLimit = 60;
    }
    session.settings.musicVolume = std::clamp(session.settings.musicVolume, 0.0F, 1.0F);
    session.settings.effectsVolume = std::clamp(session.settings.effectsVolume, 0.0F, 1.0F);
    session.settings.characterStyle = std::clamp(session.settings.characterStyle, 0, 5);
}

void saveProfile(const Session& session) {
    std::ostringstream output;
    output << "width=" << session.settings.width << '\n'
           << "height=" << session.settings.height << '\n'
           << "fps=" << session.settings.fpsLimit << '\n'
           << "music=" << session.settings.musicVolume << '\n'
           << "effects=" << session.settings.effectsVolume << '\n'
           << "fullscreen=" << session.settings.fullscreen << '\n'
           << "borderless=" << session.settings.borderless << '\n'
           << "vsync=" << session.settings.vsync << '\n'
           << "particles=" << session.settings.particles << '\n'
           << "shake=" << session.settings.screenShake << '\n'
           << "practice=" << session.settings.practiceDefault << '\n'
           << "style=" << session.settings.characterStyle << '\n';
    for (std::size_t i = 0; i < session.levels.size() && i < session.progress.size(); ++i) {
        const auto& progress = session.progress[i];
        output << "progress." << session.levels[i].id << '=' << progress.attempts << ','
               << progress.bestPercent << ',' << progress.collectibles << ','
               << progress.completed << '\n';
    }
    std::string serialized = output.str();
#if defined(PLATFORM_ANDROID)
    const std::string profileName = profilePath().string();
    SaveFileText(profileName.c_str(), serialized.data());
#else
    std::error_code ec;
    const auto path = profilePath();
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec) return;
    const auto temporary = path.string() + ".tmp";
    std::ofstream outputFile(temporary, std::ios::trunc);
    if (!outputFile) return;
    outputFile << serialized;
    outputFile.close();
    if (!outputFile) {
        std::filesystem::remove(temporary, ec);
        return;
    }
    std::filesystem::rename(temporary, path, ec);
    if (ec) {
        std::filesystem::remove(path, ec);
        ec.clear();
        std::filesystem::rename(temporary, path, ec);
    }
#endif
}

void applyDisplayFlags(const GameSettings& settings) {
    unsigned int flags = FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT;
    if (settings.vsync) flags |= FLAG_VSYNC_HINT;
    if (settings.fullscreen) flags |= FLAG_FULLSCREEN_MODE;
    if (settings.borderless && !settings.fullscreen) flags |= FLAG_WINDOW_UNDECORATED;
    SetConfigFlags(flags);
}

void openWindow(const GameSettings& settings) {
    applyDisplayFlags(settings);
    InitWindow(settings.width, settings.height, "VECTOR DASH  |  FIND THE FLOW");
    SetExitKey(KEY_NULL);
    SetTargetFPS(settings.vsync ? 0 : settings.fpsLimit);
}

void restartWindow(const GameSettings& settings) {
    shutdownUi();
    CloseWindow();
    openWindow(settings);
}

float currentPercent(const Session& session) {
    if (session.selectedLevel < 0 ||
        session.selectedLevel >= static_cast<int>(session.levels.size())) return 0.0F;
    const float length = session.levels[static_cast<std::size_t>(session.selectedLevel)].length;
    if (length <= 0.0F) return 0.0F;
    return std::clamp(session.player.worldX / length * 100.0F, 0.0F, 100.0F);
}

void beginRun(Session& session) {
    if (session.levels.empty()) return;
    session.selectedLevel = std::clamp(session.selectedLevel, 0,
                                       static_cast<int>(session.levels.size()) - 1);
    ++session.progress[static_cast<std::size_t>(session.selectedLevel)].attempts;
    PlayerPhysics::reset(session.player, 150.0F, kFloorY);
    session.practice = session.settings.practiceDefault;
    session.accumulator = 0.0F;
    session.simTime = 0.0F;
    session.jumpPressPending = false;
    session.runCollectibles = 0;
    session.runFailed = false;
    session.completed = false;
    session.screen = GameScreen::Playing;
    saveProfile(session);
}

void finishRun(Session& session, bool completed) {
    const float percent = completed ? 100.0F : currentPercent(session);
    auto& progress = session.progress[static_cast<std::size_t>(session.selectedLevel)];
    progress.bestPercent = std::max(progress.bestPercent,
                                    static_cast<int>(std::lround(percent)));
    progress.collectibles += session.runCollectibles;
    progress.completed = progress.completed || completed;
    session.runFailed = !completed;
    session.completed = completed;
    session.jumpPressPending = false;
    session.screen = GameScreen::Results;
    saveProfile(session);
}

void handleUiCommand(Session& session, UiResult action) {
    switch (action.command) {
    case UiCommand::None: break;
    case UiCommand::StartSelected:
    case UiCommand::Restart:
        beginRun(session);
        break;
    case UiCommand::PreviousLevel:
        if (!session.levels.empty()) {
            const int count = static_cast<int>(session.levels.size());
            session.selectedLevel = (session.selectedLevel + count - 1) % count;
        }
        break;
    case UiCommand::NextLevel:
        if (!session.levels.empty()) {
            session.selectedLevel = (session.selectedLevel + 1) % static_cast<int>(session.levels.size());
        }
        break;
    case UiCommand::OpenLevels: session.screen = GameScreen::Levels; break;
    case UiCommand::OpenSettings: session.screen = GameScreen::Settings; break;
    case UiCommand::OpenCustomize: session.screen = GameScreen::Customize; break;
    case UiCommand::Back:
        if (session.screen == GameScreen::Results) session.screen = GameScreen::Levels;
        else if (session.screen == GameScreen::Paused) session.screen = GameScreen::Menu;
        else if (session.screen == GameScreen::Menu) session.quitRequested = true;
        else session.screen = GameScreen::Menu;
        break;
    case UiCommand::TogglePause:
        session.jumpPressPending = false;
        session.screen = session.screen == GameScreen::Paused
                             ? GameScreen::Playing : GameScreen::Paused;
        break;
    case UiCommand::TogglePractice:
        session.practice = !session.practice;
        break;
    case UiCommand::SetFpsLimit:
        session.settings.fpsLimit = action.value;
        SetTargetFPS(session.settings.vsync ? 0 : session.settings.fpsLimit);
        break;
    case UiCommand::SetResolution:
        if (action.value == 1) {
            session.settings.width = 1600;
            session.settings.height = 900;
        } else if (action.value == 2) {
            session.settings.width = 1920;
            session.settings.height = 1080;
        } else {
            session.settings.width = 1280;
            session.settings.height = 720;
        }
        restartWindow(session.settings);
        break;
    case UiCommand::ToggleVsync:
        session.settings.vsync = !session.settings.vsync;
        restartWindow(session.settings);
        break;
    case UiCommand::ToggleFullscreen:
        session.settings.fullscreen = !session.settings.fullscreen;
        session.settings.borderless = false;
        ToggleFullscreen();
        break;
    case UiCommand::CycleDisplayMode:
        if (session.settings.fullscreen) {
            session.settings.fullscreen = false;
            session.settings.borderless = false;
        } else if (session.settings.borderless) {
            session.settings.fullscreen = true;
            session.settings.borderless = false;
        } else {
            session.settings.borderless = true;
        }
        restartWindow(session.settings);
        break;
    case UiCommand::ChangeMusicVolume:
        session.settings.musicVolume = std::clamp(
            session.settings.musicVolume + static_cast<float>(action.value) / 100.0F,
            0.0F, 1.0F);
        session.audio.setVolumes(session.settings.musicVolume, session.settings.effectsVolume);
        break;
    case UiCommand::ChangeEffectsVolume:
        session.settings.effectsVolume = std::clamp(
            session.settings.effectsVolume + static_cast<float>(action.value) / 100.0F,
            0.0F, 1.0F);
        session.audio.setVolumes(session.settings.musicVolume, session.settings.effectsVolume);
        break;
    case UiCommand::ToggleParticles:
        session.settings.particles = !session.settings.particles;
        break;
    case UiCommand::ToggleShake:
        session.settings.screenShake = !session.settings.screenShake;
        break;
    case UiCommand::CycleCharacter:
        session.settings.characterStyle = (session.settings.characterStyle + action.value + 6) % 6;
        break;
    case UiCommand::Exit:
        session.quitRequested = true;
        break;
    case UiCommand::RetryRun:
    case UiCommand::ReturnToMenu:
        break;
    }
    saveProfile(session);
}

InputFrame readInput(GameScreen screen) {
    InputFrame input;
    bool pointerOverPause = false;
    if (screen == GameScreen::Playing) {
        const float windowWidth = static_cast<float>(GetScreenWidth());
        const float windowHeight = static_cast<float>(GetScreenHeight());
        const float scale = std::min(windowWidth / 1280.0F, windowHeight / 720.0F);
        const float left = (windowWidth - 1280.0F * scale) * 0.5F;
        const float top = (windowHeight - 720.0F * scale) * 0.5F;
        const Rectangle pauseButton{left + 1157.0F * scale, top + 24.0F * scale,
                                    76.0F * scale, 52.0F * scale};
        pointerOverPause = CheckCollisionPointRec(GetMousePosition(), pauseButton);
    }
    const bool pointerPressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !pointerOverPause;
    const bool pointerHeld = IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !pointerOverPause;
    input.jumpPressed = IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_UP) ||
                        IsKeyPressed(KEY_W) || pointerPressed;
    input.jumpHeld = IsKeyDown(KEY_SPACE) || IsKeyDown(KEY_UP) || IsKeyDown(KEY_W) ||
                     pointerHeld;
    input.restartPressed = IsKeyPressed(KEY_R);
    input.escapePressed = IsKeyPressed(KEY_ESCAPE);
#if defined(PLATFORM_ANDROID)
    input.escapePressed = input.escapePressed || IsKeyPressed(KEY_BACK);
#endif
    input.confirmPressed = IsKeyPressed(KEY_ENTER);
    input.practiceTogglePressed = IsKeyPressed(KEY_TAB);
    return input;
}

} // namespace

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    Session session;

#if defined(PLATFORM_ANDROID)
    // raylib initializes the NativeActivity asset manager and private storage
    // path as part of InitWindow. Profile reads must happen after this point.
    openWindow(session.settings);
#endif

    std::string levelError;
#if defined(PLATFORM_ANDROID)
    session.levels = loadAndroidLevels(&levelError);
#else
    session.levels = LevelRepository::load(assetDirectory() / "levels", &levelError);
#endif
    if (session.levels.empty()) {
        session.levels = LevelRepository::builtIn();
        if (!levelError.empty()) std::cerr << "Level files: " << levelError;
    }
    loadProfile(session);
#if !defined(PLATFORM_ANDROID)
    openWindow(session.settings);
#endif
    session.audio.initialize();
    session.audio.setVolumes(session.settings.musicVolume, session.settings.effectsVolume);

#if defined(PLATFORM_ANDROID)
    bool wasFocused = IsWindowFocused();
#endif
    while (!WindowShouldClose() && !session.quitRequested) {
        const float rawFrameDelta = GetFrameTime();
#if defined(PLATFORM_ANDROID)
        const bool focused = IsWindowFocused();
        const bool focusChanged = focused != wasFocused;
        if (!focused || focusChanged) {
            session.accumulator = 0.0F;
            session.jumpPressPending = false;
            if (!focused && session.screen == GameScreen::Playing) {
                session.screen = GameScreen::Paused;
            }
        }
        wasFocused = focused;
#endif
#if defined(PLATFORM_ANDROID)
        const float renderDelta = focused && !focusChanged
            ? std::clamp(rawFrameDelta, 0.0F, 0.25F) : 0.0F;
#else
        const float renderDelta = std::clamp(rawFrameDelta, 0.0F, 0.25F);
#endif
        session.uiTime += renderDelta;
        const InputFrame input = readInput(session.screen);

        if (session.screen == GameScreen::Playing) {
            if (input.restartPressed) {
                beginRun(session);
            } else if (input.escapePressed) {
                session.jumpPressPending = false;
                session.screen = GameScreen::Paused;
            } else {
                session.accumulator += renderDelta;
                session.jumpPressPending = session.jumpPressPending || input.jumpPressed;
                const LevelData& level = session.levels[static_cast<std::size_t>(session.selectedLevel)];
                while (session.accumulator >= kFixedStep && session.screen == GameScreen::Playing) {
                    InputFrame stepInput;
                    stepInput.jumpPressed = session.jumpPressPending;
                    stepInput.jumpHeld = input.jumpHeld;
                    session.jumpPressPending = false;
                    const PhysicsEvents events = PlayerPhysics::step(
                        session.player, level, stepInput, kFloorY, kCeilingY,
                        kFixedStep, session.simTime, session.practice);
                    session.accumulator -= kFixedStep;
                    session.simTime += kFixedStep;
                    if (events.jumped) session.audio.play(AudioCue::Jump);
                    if (events.gravityChanged) session.audio.play(AudioCue::Button);
                    if (events.checkpointReached) session.audio.play(AudioCue::Checkpoint);
                    if (events.collectibles > 0) {
                        session.runCollectibles += events.collectibles;
                        session.audio.play(AudioCue::Collectible);
                    }
                    if (events.died) {
                        session.audio.play(AudioCue::Death);
                        finishRun(session, false);
                    }
                    if (events.completed) {
                        session.audio.play(AudioCue::Complete);
                        finishRun(session, true);
                    }
                }
            }
        }
#if defined(PLATFORM_ANDROID)
        else if (input.escapePressed) {
            handleUiCommand(session, {UiCommand::Back, 0});
        }
#endif

        const float percent = currentPercent(session);
        const LevelData* currentLevel = session.selectedLevel >= 0 &&
                session.selectedLevel < static_cast<int>(session.levels.size())
            ? &session.levels[static_cast<std::size_t>(session.selectedLevel)] : nullptr;
        const int bestPercent = session.selectedLevel >= 0 &&
                session.selectedLevel < static_cast<int>(session.progress.size())
            ? session.progress[static_cast<std::size_t>(session.selectedLevel)].bestPercent : 0;
        const int attempts = session.selectedLevel >= 0 &&
                session.selectedLevel < static_cast<int>(session.progress.size())
            ? session.progress[static_cast<std::size_t>(session.selectedLevel)].attempts : 0;
        const bool beatFlash = currentLevel != nullptr && session.settings.beatFlash &&
            std::fmod(session.simTime * currentLevel->bpm / 60.0F, 1.0F) < 0.10F;

        RenderFrame renderFrame;
        renderFrame.screen = session.screen;
        renderFrame.level = currentLevel;
        renderFrame.player = session.player;
        renderFrame.cameraX = session.screen == GameScreen::Playing ||
                              session.screen == GameScreen::Paused ||
                              session.screen == GameScreen::Results
                                  ? std::max(0.0F, session.player.worldX - 350.0F) : 0.0F;
        renderFrame.elapsed = session.screen == GameScreen::Menu ? session.uiTime : session.simTime;
        renderFrame.progress = percent;
        renderFrame.attempts = attempts;
        renderFrame.collectibles = session.runCollectibles;
        renderFrame.practice = session.practice;
        renderFrame.beatFlash = beatFlash;

        session.audio.update(session.screen == GameScreen::Menu
                                 ? session.uiTime : session.simTime,
                             currentLevel != nullptr ? currentLevel->bpm : 128.0F,
                             session.screen != GameScreen::Playing &&
                             session.screen != GameScreen::Paused);

        BeginDrawing();
        ClearBackground(Color{8, 10, 28, 255});
        drawWorld(renderFrame, GetScreenWidth(), GetScreenHeight(), session.settings);

        UiModel uiModel;
        uiModel.screen = session.screen;
        uiModel.levels = &session.levels;
        uiModel.progress = &session.progress;
        uiModel.settings = &session.settings;
        uiModel.selectedLevel = session.selectedLevel;
        uiModel.attempts = attempts;
        uiModel.bestPercent = bestPercent;
        uiModel.collectibleCount = session.runCollectibles;
        uiModel.runPercent = percent;
        uiModel.time = session.uiTime;
        uiModel.practice = session.practice;
        uiModel.audioAvailable = session.audio.available();
        uiModel.runFailed = session.runFailed;
        uiModel.completed = session.completed;
        uiModel.characterStyle = session.settings.characterStyle;
        const UiResult action = drawUi(uiModel, GetScreenWidth(), GetScreenHeight());
        EndDrawing();
        if (action.command != UiCommand::None) {
            session.audio.play(AudioCue::Button);
        }
        handleUiCommand(session, action);
    }

    saveProfile(session);
    session.audio.shutdown();
    shutdownUi();
    CloseWindow();
    return EXIT_SUCCESS;
}
