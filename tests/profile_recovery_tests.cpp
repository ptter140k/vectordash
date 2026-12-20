// Compile this test with function sections and linker garbage collection so
// the private profile helpers in main.cpp can be exercised without opening a
// window or linking the full application.
#define main vectordash_gui_entry_point
#include "../src/main.cpp"
#undef main

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>

namespace {

int checks = 0;
int failures = 0;

void check(bool condition, const char* message) {
    ++checks;
    if (!condition) {
        ++failures;
        std::cerr << "FAIL: " << message << '\n';
    }
}

bool near(float a, float b, float epsilon = 0.0001F) {
    return std::abs(a - b) <= epsilon;
}

} // namespace

int main() {
    using namespace vectordash;
    const auto unique = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto sandbox = std::filesystem::temp_directory_path() /
                         ("vectordash-profile-test-" + std::to_string(unique));
    std::error_code ec;
    std::filesystem::create_directories(sandbox, ec);
    check(!ec, "temporary profile sandbox is created");
    if (ec) return EXIT_FAILURE;

    const char* oldXdg = std::getenv("XDG_DATA_HOME");
    const std::string savedXdg = oldXdg == nullptr ? std::string{} : oldXdg;
    const bool hadXdg = oldXdg != nullptr;
    setenv("XDG_DATA_HOME", sandbox.c_str(), 1);

    Session empty;
    empty.levels = LevelRepository::builtIn();
    loadProfile(empty);
    check(empty.progress.size() == empty.levels.size(),
          "missing profile initializes progress defaults");
    check(empty.settings.width == 1280 && empty.settings.height == 720 &&
          empty.settings.fpsLimit == 144,
          "missing profile keeps default display settings");

    empty.settings.width = 1600;
    empty.settings.height = 900;
    empty.settings.fpsLimit = 120;
    empty.settings.musicVolume = 0.31F;
    empty.settings.effectsVolume = 0.67F;
    empty.settings.fullscreen = true;
    empty.settings.borderless = false;
    empty.settings.vsync = true;
    empty.settings.particles = false;
    empty.settings.screenShake = false;
    empty.settings.practiceDefault = true;
    empty.settings.characterStyle = 4;
    empty.progress[0] = {5, 73, 4, true};
    empty.progress[1] = {2, 41, 1, false};
    saveProfile(empty);

    const auto path = profilePath();
    check(std::filesystem::is_regular_file(path), "profile save creates profile.ini");
    check(!std::filesystem::exists(path.string() + ".tmp"),
          "completed profile save removes its temporary file");
    Session loaded;
    loaded.levels = LevelRepository::builtIn();
    loadProfile(loaded);
    check(loaded.settings.width == 1600 && loaded.settings.height == 900 &&
          loaded.settings.fpsLimit == 120,
          "profile round-trip restores display settings");
    check(near(loaded.settings.musicVolume, 0.31F) &&
          near(loaded.settings.effectsVolume, 0.67F) &&
          loaded.settings.fullscreen && loaded.settings.vsync &&
          !loaded.settings.particles && !loaded.settings.screenShake &&
          loaded.settings.practiceDefault && loaded.settings.characterStyle == 4,
          "profile round-trip restores toggles, volumes, and character style");
    check(loaded.progress[0].attempts == 5 && loaded.progress[0].bestPercent == 73 &&
          loaded.progress[0].collectibles == 4 && loaded.progress[0].completed,
          "profile round-trip restores level progress");

    {
        std::ofstream corrupt(path, std::ios::trunc);
        corrupt << "width=-4\nheight=9999\nfps=10\nmusic=nan\neffects=1.5\n"
                   "fullscreen=maybe\nborderless=true\nstyle=99\n"
                   "progress.neon_awakening=-4,120,-9,maybe\n"
                   "progress.circuit_breaker=bad,word,7,true\n"
                   "progress.unknown_level=9,99,9,true\n"
                   "not-a-key-value-record\n";
    }
    Session recovered;
    recovered.levels = LevelRepository::builtIn();
    loadProfile(recovered);
    check(recovered.settings.width == 800 && recovered.settings.height == 2160 &&
          recovered.settings.fpsLimit == 60,
          "corrupted display values are clamped or replaced");
    check(near(recovered.settings.musicVolume, 0.55F) &&
          near(recovered.settings.effectsVolume, 1.0F) &&
          !recovered.settings.fullscreen && recovered.settings.borderless &&
          recovered.settings.characterStyle == 5,
          "corrupted toggles and numeric settings recover safely");
    check(recovered.progress[0].attempts == 0 &&
          recovered.progress[0].bestPercent == 100 &&
          recovered.progress[0].collectibles == 0 && !recovered.progress[0].completed,
          "corrupted progress fields are normalized independently");
    check(recovered.progress[1].attempts == 0 && recovered.progress[1].bestPercent == 0 &&
          recovered.progress[1].collectibles == 7 && recovered.progress[1].completed,
          "malformed progress fields fall back while valid fields survive");
    saveProfile(recovered);
    Session repaired;
    repaired.levels = LevelRepository::builtIn();
    loadProfile(repaired);
    check(repaired.settings.width == 800 && repaired.settings.height == 2160 &&
          repaired.progress[0].bestPercent == 100 && repaired.progress[1].collectibles == 7,
          "recovered profile can be saved and loaded again");

    if (hadXdg) setenv("XDG_DATA_HOME", savedXdg.c_str(), 1);
    else unsetenv("XDG_DATA_HOME");
    std::filesystem::remove_all(sandbox, ec);
    if (failures != 0) {
        std::cerr << failures << " of " << checks << " profile checks failed\n";
        return EXIT_FAILURE;
    }
    std::cout << "Vector Dash profile QA passed (" << checks << " checks).\n";
    return EXIT_SUCCESS;
}
