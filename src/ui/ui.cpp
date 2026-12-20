#include "vectordash/ui.hpp"

#include <raylib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace vectordash {
namespace {

constexpr float kDesignWidth = 1280.0F;
constexpr float kDesignHeight = 720.0F;

#if defined(PLATFORM_ANDROID)
constexpr bool kDesktopDisplayControls = false;
#else
constexpr bool kDesktopDisplayControls = true;
#endif

struct UiSpace {
    float scale{1.0F};
    float left{};
    float top{};
    Vector2 mouse{};

    Rectangle rect(float x, float y, float width, float height) const {
        return {left + x * scale, top + y * scale,
                width * scale, height * scale};
    }

    float px(float value) const { return value * scale; }
    Vector2 point(float x, float y) const {
        return {left + x * scale, top + y * scale};
    }
};

constexpr Color kInk{13, 15, 40, 255};
constexpr Color kPanel{19, 24, 62, 244};
constexpr Color kPanelLight{36, 44, 99, 250};
constexpr Color kMint{47, 247, 221, 255};
constexpr Color kViolet{196, 99, 255, 255};
constexpr Color kLime{225, 255, 74, 255};
constexpr Color kWhite{250, 253, 255, 255};
constexpr Color kMuted{181, 199, 236, 255};
constexpr Color kPink{255, 91, 155, 255};

Color withAlpha(Color color, unsigned char alpha) {
    color.a = alpha;
    return color;
}

struct UiFontCache {
    Font font{};
    bool checked{};
    bool loaded{};
};

UiFontCache& fontCache() {
    static UiFontCache cache;
    return cache;
}

Font uiFont() {
    UiFontCache& cache = fontCache();
    if (!cache.checked) {
        cache.checked = true;
        const std::string fileName = "Silkscreen-Bold.ttf";
        std::vector<std::string> candidates;
#if defined(PLATFORM_ANDROID)
        // Android Gradle packages the repository's assets directory as the
        // APK asset root, so this is the normal packaged path.
        candidates.emplace_back("fonts/" + fileName);
        candidates.emplace_back("assets/fonts/" + fileName);
#else
        const std::filesystem::path besideExecutable =
            std::filesystem::path(GetApplicationDirectory()) / "assets" / "fonts" / fileName;
        const std::filesystem::path fromWorkingDirectory =
            std::filesystem::current_path() / "assets" / "fonts" / fileName;
        candidates.push_back(besideExecutable.string());
        candidates.push_back(fromWorkingDirectory.string());
        candidates.push_back((std::filesystem::path("assets") / "fonts" / fileName).string());
#endif
        for (const std::string& path : candidates) {
#if !defined(PLATFORM_ANDROID)
            std::error_code error;
            if (!std::filesystem::is_regular_file(path, error)) continue;
#endif
            cache.font = LoadFontEx(path.c_str(), 64, nullptr, 0);
            if (cache.font.texture.id != 0 && cache.font.glyphCount > 0) {
                SetTextureFilter(cache.font.texture, TEXTURE_FILTER_POINT);
                cache.loaded = true;
                break;
            }
            if (cache.font.texture.id != 0) UnloadFont(cache.font);
            cache.font = Font{};
        }
    }
    return cache.loaded ? cache.font : GetFontDefault();
}

bool pressed(const UiSpace& space, Rectangle box) {
    return CheckCollisionPointRec(space.mouse, box) &&
           IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

bool hovered(const UiSpace& space, Rectangle box) {
    return CheckCollisionPointRec(space.mouse, box);
}

void rounded(Rectangle box, Color color, float radius = 0.22F,
             int segments = 10) {
    DrawRectangleRounded(box, radius, segments, color);
}

void roundedOutline(Rectangle box, Color color, float radius = 0.22F,
                    int segments = 10, float thickness = 1.5F) {
    DrawRectangleRoundedLinesEx(box, radius, segments, thickness, color);
}

void textAt(const UiSpace& space, std::string_view value, float centerX,
            float y, float size, Color color, bool shadow = false,
            float spacing = 1.0F) {
    const std::string str(value);
    const Font font = uiFont();
    const Vector2 measured = MeasureTextEx(font, str.c_str(), space.px(size),
                                           space.px(spacing));
    const Vector2 at{space.left + centerX * space.scale - measured.x * 0.5F,
                     space.top + y * space.scale};
    if (shadow) {
        const Color edge = withAlpha(kInk, 240);
        constexpr std::array<Vector2, 8> offsets{{
            {-1.0F, -1.0F}, {0.0F, -1.0F}, {1.0F, -1.0F},
            {-1.0F, 0.0F}, {1.0F, 0.0F},
            {-1.0F, 1.0F}, {0.0F, 1.0F}, {1.0F, 1.0F},
        }};
        for (const Vector2 offset : offsets) {
            DrawTextEx(font, str.c_str(),
                       Vector2{at.x + space.px(offset.x), at.y + space.px(offset.y)},
                       space.px(size), space.px(spacing), edge);
        }
        DrawTextEx(font, str.c_str(),
                   Vector2{at.x + space.px(2.0F), at.y + space.px(3.0F)},
                   space.px(size), space.px(spacing), withAlpha(kInk, 185));
    }
    DrawTextEx(font, str.c_str(), at, space.px(size), space.px(spacing), color);
}

void leftText(const UiSpace& space, std::string_view value, float x,
              float y, float size, Color color, float spacing = 1.0F) {
    const std::string str(value);
    DrawTextEx(uiFont(), str.c_str(), space.point(x, y),
               space.px(size), space.px(spacing), color);
}

bool button(const UiSpace& space, Rectangle logical, std::string_view label,
            Color accent, float fontSize = 23.0F, bool primary = false) {
    const Rectangle box = space.rect(logical.x, logical.y, logical.width,
                                     logical.height);
    const bool over = hovered(space, box);
    if (primary) {
        constexpr float radius = 0.08F;
        rounded({box.x + space.px(3), box.y + space.px(7), box.width,
                 box.height}, withAlpha(kInk, 225), radius, 5);
        rounded(box, over ? kLime : accent, radius, 5);
        const Rectangle face = space.rect(logical.x + 7, logical.y + 7,
                                          logical.width - 14, logical.height - 14);
        DrawRectangleGradientV(static_cast<int>(face.x), static_cast<int>(face.y),
                               static_cast<int>(face.width), static_cast<int>(face.height),
                               over ? kWhite : Color{248, 255, 170, 255}, accent);
        roundedOutline(box, kInk, radius, 5, space.px(5.0F));
        roundedOutline(box, withAlpha(kWhite, over ? 255 : 220), radius, 5,
                       space.px(2.0F));
        rounded(space.rect(logical.x + 8, logical.y + 7, logical.width - 16,
                           7), withAlpha(kWhite, over ? 235 : 180), 0.04F, 4);
        DrawRectangle(static_cast<int>(box.x + space.px(9)),
                      static_cast<int>(box.y + box.height - space.px(11)),
                      static_cast<int>(box.width - space.px(18)),
                      static_cast<int>(space.px(3)), withAlpha(kInk, 70));
        textAt(space, label, logical.x + logical.width * 0.5F,
               logical.y + logical.height * 0.5F - fontSize * 0.43F,
               fontSize, kInk, false, 1.2F);
    } else {
        constexpr float radius = 0.07F;
        rounded({box.x + space.px(3), box.y + space.px(6), box.width,
                 box.height}, withAlpha(kInk, 225), radius, 5);
        rounded(box, over ? kPanelLight : kPanel, radius, 5);
        roundedOutline(box, kInk, radius, 5, space.px(4.0F));
        roundedOutline(box, withAlpha(accent, over ? 255 : 205), radius,
                       5, space.px(over ? 2.6F : 2.0F));
        rounded(space.rect(logical.x + 5, logical.y + 4, logical.width - 10,
                           5), withAlpha(accent, over ? 220 : 125), 0.04F, 4);
        textAt(space, label, logical.x + logical.width * 0.5F,
               logical.y + logical.height * 0.5F - fontSize * 0.43F,
               fontSize, over ? kWhite : accent, true, 1.0F);
    }
    return pressed(space, box);
}

void panel(const UiSpace& space, Rectangle logical, Color accent) {
    const Rectangle box = space.rect(logical.x, logical.y, logical.width,
                                     logical.height);
    rounded({box.x + space.px(5), box.y + space.px(9), box.width, box.height},
            withAlpha(kInk, 220), 0.055F, 5);
    rounded(box, kPanel, 0.055F, 5);
    roundedOutline(box, kInk, 0.055F, 5, space.px(5.0F));
    roundedOutline(box, withAlpha(accent, 235), 0.055F, 5, space.px(2.2F));
    DrawRectangle(static_cast<int>(box.x + space.px(18)),
                  static_cast<int>(box.y + space.px(1)),
                  static_cast<int>(box.width - space.px(36)),
                  static_cast<int>(space.px(3)), withAlpha(accent, 205));
}

void title(const UiSpace& space, std::string_view heading,
           std::string_view kicker = {}) {
    if (!kicker.empty()) {
        textAt(space, kicker, kDesignWidth * 0.5F, 74, 14, kMint, false, 2.0F);
    }
    textAt(space, heading, kDesignWidth * 0.5F, 101, 48, kWhite, true, 1.1F);
}

std::string safeLevelName(const UiModel& model, int index) {
    if (model.levels == nullptr || model.levels->empty()) return "NO LEVELS FOUND";
    const int count = static_cast<int>(model.levels->size());
    const int clamped = ((index % count) + count) % count;
    const std::string& value = (*model.levels)[static_cast<std::size_t>(clamped)].title;
    return value.empty() ? "UNTITLED SEQUENCE" : value;
}

std::string safeSubtitle(const UiModel& model, int index) {
    if (model.levels == nullptr || model.levels->empty()) return "Check the level files and restart the game.";
    const int count = static_cast<int>(model.levels->size());
    const int clamped = ((index % count) + count) % count;
    const std::string& value = (*model.levels)[static_cast<std::size_t>(clamped)].subtitle;
    return value.empty() ? "A new route through the signal." : value;
}

int safeBest(const UiModel& model, int index) {
    if (model.progress == nullptr || index < 0 ||
        index >= static_cast<int>(model.progress->size())) return 0;
    return std::clamp((*model.progress)[static_cast<std::size_t>(index)].bestPercent,
                      0, 100);
}

int levelCount(const UiModel& model) {
    return model.levels == nullptr ? 0 : static_cast<int>(model.levels->size());
}

void progressBar(const UiSpace& space, float x, float y, float width,
                 float height, float value, Color accent) {
    const Rectangle back = space.rect(x, y, width, height);
    rounded(back, withAlpha(kInk, 255), 0.5F);
    const float amount = std::clamp(value, 0.0F, 100.0F) * 0.01F;
    if (amount > 0.0F) {
        rounded(space.rect(x + 2, y + 2, std::max(0.0F, (width - 4) * amount),
                           std::max(0.0F, height - 4)), accent, 0.5F);
    }
}

UiResult command(UiCommand value, int number = 0) {
    return UiResult{value, number};
}

UiResult drawMenu(const UiSpace& space, const UiModel& model) {
    UiResult result{};

    // Symmetric framed tiles and a large center action borrow the punchy
    // composition of classic rhythm platformers, with new Vector Dash art.
    for (int i = 0; i < 4; ++i) {
        const float offset = static_cast<float>(i) * 235.0F;
        const Rectangle tile = space.rect(80.0F + offset,
            242.0F + std::sin(model.time * 1.2F + static_cast<float>(i)) * 4.0F,
            104.0F, 72.0F);
        rounded(tile, withAlpha(i % 2 == 0 ? kMint : kViolet, 16), 0.035F, 4);
        roundedOutline(tile, withAlpha(i % 2 == 0 ? kMint : kViolet, 70),
                       0.035F, 4, space.px(1.5F));
    }

    // Offset highlight + lime face + ink outline create a chunky beveled
    // wordmark while keeping VECTOR DASH on one wide, readable line.
    textAt(space, "VECTOR DASH", 640, 62, 72, Color{255, 255, 182, 255},
           false, 2.4F);
    textAt(space, "VECTOR DASH", 640, 69, 72, kLime, true, 2.4F);
    DrawRectangle(static_cast<int>(space.left + 332.0F * space.scale),
                  static_cast<int>(space.top + 151.0F * space.scale),
                  static_cast<int>(616.0F * space.scale),
                  static_cast<int>(4.0F * space.scale), kMint);
    textAt(space, "A PRECISION PLATFORMER IN FULL COLOR", 640, 189,
           13, kWhite, false, 1.7F);

    if (button(space, {253, 294, 190, 132}, "", kViolet, 20, false) &&
        result.command == UiCommand::None) {
        result = command(UiCommand::OpenLevels);
    }
    // Three bright track marks form the original route-select icon.
    for (int i = 0; i < 3; ++i) {
        const float y = 328.0F + static_cast<float>(i) * 13.0F;
        const float x = 307.0F + static_cast<float>(i) * 8.0F;
        rounded(space.rect(x, y, 56.0F - static_cast<float>(i) * 13.0F, 5),
                i == 1 ? kLime : kMint, 0.25F, 4);
    }
    textAt(space, "LEVELS", 348, 386, 19, kWhite, true, 1.2F);

    const float playBob = std::sin(model.time * 2.0F) * 2.0F;
    if (button(space, {482, 274 + playBob, 316, 181}, "", kMint, 28, true) &&
        result.command == UiCommand::None) {
        result = command(UiCommand::StartSelected);
    }
    const Vector2 p1 = space.point(604, 309 + playBob);
    const Vector2 p2 = space.point(604, 386 + playBob);
    const Vector2 p3 = space.point(681, 347.5F + playBob);
    DrawTriangle(space.point(596, 301 + playBob),
                 space.point(596, 394 + playBob),
                 space.point(692, 347.5F + playBob), withAlpha(kInk, 225));
    DrawTriangle(p1, p2, p3, kInk);
    DrawTriangle(space.point(610, 318 + playBob),
                 space.point(610, 377 + playBob),
                 space.point(672, 347.5F + playBob), kLime);
    textAt(space, "PLAY", 644, 397 + playBob, 23, kInk, false, 2.0F);

    if (button(space, {837, 294, 190, 132}, "", kLime, 20, false) &&
        result.command == UiCommand::None) {
        result = command(UiCommand::OpenCustomize);
    }
    // Two nested offset squares make a simple cube mark in the garage tile.
    const Rectangle cubeBack = space.rect(895, 315, 61, 43);
    DrawRectangleLinesEx(cubeBack, space.px(3), kMint);
    DrawRectangleLinesEx(space.rect(906, 324, 61, 43), space.px(3), kLime);
    DrawLineEx(space.point(895, 315), space.point(906, 324), space.px(3), kWhite);
    DrawLineEx(space.point(956, 315), space.point(967, 324), space.px(3), kWhite);
    textAt(space, "GARAGE", 932, 386, 19, kWhite, true, 1.2F);

    if (button(space, {520, 485, 240, 67}, "SETTINGS", kMint, 18, false) &&
        result.command == UiCommand::None) {
        result = command(UiCommand::OpenSettings);
    }
    if (button(space, {1091, 38, 145, 54}, "EXIT", kPink, 17, false) &&
        result.command == UiCommand::None) {
        result = command(UiCommand::Exit);
    }

    int cleared = 0;
    const int count = levelCount(model);
    if (model.progress != nullptr) {
        for (const LevelProgress& progress : *model.progress) {
            if (progress.completed) ++cleared;
        }
    }
    textAt(space, "ROUTES CLEARED  " + std::to_string(cleared) + " / " +
                    std::to_string(count), 640, 600, 13, kLime, true, 1.4F);
    const std::string hint = model.audioAvailable
        ? "SPACE / ENTER  PLAY     /     L  LEVELS     /     S  SETTINGS     /     ESC  EXIT"
        : "SPACE / ENTER  PLAY     /     SOUND DEVICE UNAVAILABLE";
    textAt(space, hint, 640, 644, 11, kWhite, false, 0.8F);
    textAt(space, "VECTOR DASH  /  BUILD 01", 640, 681, 10,
           withAlpha(kMuted, 190), false, 1.5F);

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
        result = command(UiCommand::StartSelected);
    } else if (IsKeyPressed(KEY_L)) {
        result = command(UiCommand::OpenLevels);
    } else if (IsKeyPressed(KEY_S)) {
        result = command(UiCommand::OpenSettings);
    } else if (IsKeyPressed(KEY_C)) {
        result = command(UiCommand::OpenCustomize);
    } else if (IsKeyPressed(KEY_ESCAPE)) {
        result = command(UiCommand::Exit);
    }
    return result;
}

UiResult drawLevels(const UiSpace& space, const UiModel& model) {
    UiResult result{};
    title(space, "CHOOSE YOUR ROUTE", "SELECT A LEVEL  /  SET YOUR BEST");

    if (levelCount(model) == 0) {
        panel(space, {230, 251, 820, 220}, kPink);
        textAt(space, "No playable routes are available.", 640, 327, 22, kWhite);
        textAt(space, "Return to the menu or check the level data folder.",
               640, 374, 15, kMuted);
        if (button(space, {520, 522, 240, 56}, "BACK", kViolet, 17) ||
            IsKeyPressed(KEY_ESCAPE)) return command(UiCommand::Back);
        return result;
    }

    const int count = levelCount(model);
    const int index = ((model.selectedLevel % count) + count) % count;
    const int best = safeBest(model, index);
    const std::string bestText = "PERSONAL BEST  " + std::to_string(best) + "%";
    panel(space, {220, 207, 840, 351}, kMint);
    const LevelData& selected = (*model.levels)[static_cast<std::size_t>(index)];
    const float nudge = std::sin(model.time * 2.1F) * 2.0F;

    if (button(space, {254, 335, 84, 88}, "<", kMint, 40) &&
        result.command == UiCommand::None) result = command(UiCommand::PreviousLevel);
    if (button(space, {942, 335, 84, 88}, ">", kMint, 40) &&
        result.command == UiCommand::None) result = command(UiCommand::NextLevel);

    const std::string routeNumber = "ROUTE  " + std::to_string(index + 1) +
                                    "  /  " + std::to_string(count);
    textAt(space, routeNumber, 640, 235, 13, kMint, false, 1.8F);
    textAt(space, safeLevelName(model, index), 640, 271 + nudge, 38,
           kWhite, true, 1.0F);
    textAt(space, safeSubtitle(model, index), 640, 326, 16, kMuted);

    const int routeAttempts = model.progress != nullptr && index >= 0 &&
                              index < static_cast<int>(model.progress->size())
        ? (*model.progress)[static_cast<std::size_t>(index)].attempts : 0;
    const int routeCollectibles = model.progress != nullptr && index >= 0 &&
                                  index < static_cast<int>(model.progress->size())
        ? (*model.progress)[static_cast<std::size_t>(index)].collectibles : 0;
    textAt(space, "BEST RUN", 430, 378, 12, kMuted, false, 1.6F);
    textAt(space, std::to_string(best) + "%", 850, 375, 18, kLime, true, 1.0F);
    progressBar(space, 366, 408, 548, 19, static_cast<float>(best), kLime);
    textAt(space, "ATTEMPTS  " + std::to_string(routeAttempts) +
                    "     /     SIGNALS  " + std::to_string(routeCollectibles),
           640, 449, 12, kWhite, false, 1.2F);

    const std::string rhythm = std::to_string(static_cast<int>(selected.bpm)) + " BPM";
    rounded(space.rect(566, 478, 148, 31), withAlpha(kViolet, 225), 0.06F, 4);
    roundedOutline(space.rect(566, 478, 148, 31), kWhite, 0.06F, 4, space.px(1.3F));
    textAt(space, rhythm, 640, 485, 12, kWhite, false, 1.4F);

    const int dotCount = std::min(count, 7);
    const float dotStart = 640.0F - static_cast<float>(std::max(0, dotCount - 1)) * 11.0F;
    for (int i = 0; i < dotCount; ++i) {
        const int offset = i - dotCount / 2;
        const Color dot = offset == 0 ? kLime : withAlpha(kMuted, 125);
        DrawCircleV(space.point(dotStart + static_cast<float>(i) * 22.0F,
                                526.0F), space.px(offset == 0 ? 6.0F : 4.0F), dot);
    }

    if (button(space, {435, 578, 410, 75}, "PLAY THIS ROUTE", kMint, 24, true) &&
        result.command == UiCommand::None) result = command(UiCommand::StartSelected);
    if (button(space, {45, 48, 150, 58}, "BACK", kViolet, 16) &&
        result.command == UiCommand::None) result = command(UiCommand::Back);

    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A) || IsKeyPressed(KEY_UP)) {
        result = command(UiCommand::PreviousLevel);
    } else if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D) || IsKeyPressed(KEY_DOWN)) {
        result = command(UiCommand::NextLevel);
    } else if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
        result = command(UiCommand::StartSelected);
    } else if (IsKeyPressed(KEY_ESCAPE)) {
        result = command(UiCommand::Back);
    }
    return result;
}

UiResult drawSettings(const UiSpace& space, const UiModel& model) {
    UiResult result{};
    title(space, "TUNE THE SIGNAL", "YOUR SESSION, YOUR RULES");
    const GameSettings fallback{};
    const GameSettings& settings = model.settings != nullptr ? *model.settings : fallback;

    panel(space, {272, 180, 736, 458}, kViolet);
    constexpr float rowTop = 196.0F;
    const float rowStep = kDesktopDisplayControls ? 49.0F : 58.0F;
    constexpr std::array<int, 5> androidFocusableRows{2, 4, 5, 6, 7};
    static int focusedRow = kDesktopDisplayControls ? 0 : 2;
    if (kDesktopDisplayControls) {
        focusedRow = std::clamp(focusedRow, 0, 7);
    } else if (std::find(androidFocusableRows.begin(), androidFocusableRows.end(),
                         focusedRow) == androidFocusableRows.end()) {
        focusedRow = androidFocusableRows.front();
    }
    const auto row = [&](int i, int visualIndex, std::string_view label,
                         std::string_view value, Color tint,
                         std::string_view hint, bool enabled = true) {
        const float y = rowTop + static_cast<float>(visualIndex) * rowStep;
        const Rectangle hit = space.rect(310, y - 9, 660, 44);
        const bool over = enabled && hovered(space, hit);
        if (over) focusedRow = i;
        const bool focused = focusedRow == i;
        rounded(hit, !enabled ? withAlpha(kInk, 115)
                              : over ? kPanelLight : withAlpha(kInk, 150),
                0.06F, 4);
        if (focused) {
            roundedOutline(hit, over ? kLime : withAlpha(kMint, 220),
                           0.06F, 4, space.px(over ? 2.4F : 1.8F));
        }
        leftText(space, label, 318, y, 16, enabled ? kWhite : kMuted);
        textAt(space, value, 720, y, 16, enabled ? tint : kMuted,
               enabled, 1.0F);
        leftText(space, hint, 815, y + 2, 10,
                 enabled ? kMuted : withAlpha(kMuted, 165));
        return hit;
    };

    int resolutionIndex = 0;
    std::string resolution;
    if (settings.width == 1280 && settings.height == 720) {
        resolution = "1280 x 720";
    } else if (settings.width == 1600 && settings.height == 900) {
        resolutionIndex = 1;
        resolution = "1600 x 900";
    } else if (settings.width == 1920 && settings.height == 1080) {
        resolutionIndex = 2;
        resolution = "1920 x 1080";
    } else {
        // Existing profiles may contain a custom size from an older build.
        // Show the saved dimensions accurately while cycling from the nearest
        // supported preset on the next click or R press.
        resolution = std::to_string(settings.width) + " x " +
                     std::to_string(settings.height);
        if (settings.width >= 1850 || settings.height >= 1040) {
            resolutionIndex = 2;
        } else if (settings.width >= 1500 || settings.height >= 850) {
            resolutionIndex = 1;
        }
    }
    constexpr std::array<int, 3> resolutionChoices{0, 1, 2};
    const std::string displayMode = !kDesktopDisplayControls ? "NATIVE FULLSCREEN"
        : settings.fullscreen ? "FULLSCREEN"
        : settings.borderless ? "BORDERLESS" : "WINDOWED";
    const auto nextFps = [&](int direction) {
        constexpr std::array<int, 6> options{60, 120, 144, 165, 240, 0};
        std::size_t current = 0;
        for (std::size_t i = 0; i < options.size(); ++i) {
            if (options[i] == settings.fpsLimit) {
                current = i;
                break;
            }
        }
        const int count = static_cast<int>(options.size());
        const int next = (static_cast<int>(current) + direction + count) % count;
        return command(UiCommand::SetFpsLimit, options[static_cast<std::size_t>(next)]);
    };
    const auto selectAction = [&](int selection, int direction) {
        switch (selection) {
        case 0:
            if (!kDesktopDisplayControls) return UiResult{};
            return command(UiCommand::SetResolution,
                resolutionChoices[static_cast<std::size_t>(
                    (resolutionIndex + direction + 3) % 3)]);
        case 1:
            return kDesktopDisplayControls ? command(UiCommand::CycleDisplayMode)
                                           : UiResult{};
        case 2: return nextFps(direction);
        case 3:
            return kDesktopDisplayControls ? command(UiCommand::ToggleVsync)
                                           : UiResult{};
        case 4: return command(UiCommand::ChangeMusicVolume, direction * 10);
        case 5: return command(UiCommand::ChangeEffectsVolume, direction * 10);
        case 6: return command(UiCommand::ToggleParticles);
        case 7: return command(UiCommand::ToggleShake);
        default: return UiResult{};
        }
    };
    if (pressed(space, row(0, 0, "RESOLUTION",
                           kDesktopDisplayControls ? resolution : "NATIVE",
                           kMint, kDesktopDisplayControls ? "R cycle" : "managed by Android",
                           kDesktopDisplayControls))) {
        result = selectAction(0, IsKeyDown(KEY_LEFT_SHIFT) ? -1 : 1);
    }
    if (pressed(space, row(1, 1, "DISPLAY MODE", displayMode, kMint,
                           kDesktopDisplayControls ? "F cycle" : "system managed",
                           kDesktopDisplayControls))) {
        result = selectAction(1, 1);
    }

    const std::string fps = settings.fpsLimit <= 0
        ? "UNLIMITED" : std::to_string(settings.fpsLimit) + " FPS";
    if (pressed(space, row(2, 2, "FRAME LIMIT", fps, kMint,
                           "click or press C to cycle"))) {
        result = selectAction(2, IsKeyDown(KEY_LEFT_SHIFT) ? -1 : 1);
    }

    if (kDesktopDisplayControls &&
        pressed(space, row(3, 3, "VERTICAL SYNC", settings.vsync ? "ON" : "OFF",
                           kMint, "V"))) {
        result = selectAction(3, 1);
    }

    const auto volumeValue = [](float volume) {
        const int percent = static_cast<int>(std::lround(
            std::clamp(volume, 0.0F, 1.0F) * 100.0F));
        return std::to_string(percent) + "%";
    };
    const int visualOffset = kDesktopDisplayControls ? 0 : -1;
    if (pressed(space, row(4, 4 + visualOffset, "MUSIC", volumeValue(settings.musicVolume),
                           kViolet, "click to raise / shift-click to lower"))) {
        result = selectAction(4, IsKeyDown(KEY_LEFT_SHIFT) ? -1 : 1);
    }
    if (pressed(space, row(5, 5 + visualOffset, "SOUND EFFECTS", volumeValue(settings.effectsVolume),
                           kViolet, "click to raise / shift-click to lower"))) {
        result = selectAction(5, IsKeyDown(KEY_LEFT_SHIFT) ? -1 : 1);
    }
    if (pressed(space, row(6, 6 + visualOffset, "PARTICLES", settings.particles ? "ON" : "OFF",
                           kLime, "visual quality"))) {
        result = selectAction(6, 1);
    }
    if (pressed(space, row(7, 7 + visualOffset, "SCREEN SHAKE",
                           settings.screenShake ? "ON" : "OFF",
                           kLime, "impact feedback"))) {
        result = selectAction(7, 1);
    }

    textAt(space, "UP / DOWN  NAVIGATE     /     LEFT / RIGHT  CHANGE     /     ENTER  APPLY",
           640, 622, 10, kMuted, false, 0.7F);

    if (button(space, {527, 652, 226, 49}, "BACK", kViolet, 15) ||
        IsKeyPressed(KEY_ESCAPE)) {
        return command(UiCommand::Back);
    }

    // Focus navigation mirrors the visible row layout for keyboard-only play.
    const auto stepFocus = [&](int direction) {
        if (kDesktopDisplayControls) {
            focusedRow = (focusedRow + direction + 8) % 8;
            return;
        }
        const auto current = std::find(androidFocusableRows.begin(),
                                       androidFocusableRows.end(), focusedRow);
        const std::size_t index = static_cast<std::size_t>(current - androidFocusableRows.begin());
        const std::size_t count = androidFocusableRows.size();
        const std::size_t next = direction < 0
            ? (index + count - 1) % count : (index + 1) % count;
        focusedRow = androidFocusableRows[next];
    };
    if (IsKeyPressed(KEY_UP)) {
        stepFocus(-1);
    } else if (IsKeyPressed(KEY_DOWN)) {
        stepFocus(1);
    } else if (IsKeyPressed(KEY_LEFT)) {
        result = selectAction(focusedRow, -1);
    } else if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_ENTER)) {
        result = selectAction(focusedRow, 1);
    } else if (IsKeyPressed(KEY_C)) {
        result = selectAction(2, 1);
    } else if (kDesktopDisplayControls && IsKeyPressed(KEY_R)) {
        result = selectAction(0, 1);
    } else if (kDesktopDisplayControls && IsKeyPressed(KEY_F)) {
        result = selectAction(1, 1);
    } else if (kDesktopDisplayControls && IsKeyPressed(KEY_V)) {
        result = selectAction(3, 1);
    } else if (IsKeyPressed(KEY_M)) {
        result = selectAction(4, IsKeyDown(KEY_LEFT_SHIFT) ? -1 : 1);
    } else if (IsKeyPressed(KEY_E)) {
        result = selectAction(5, IsKeyDown(KEY_LEFT_SHIFT) ? -1 : 1);
    } else if (IsKeyPressed(KEY_P)) {
        result = selectAction(6, 1);
    } else if (IsKeyPressed(KEY_H)) {
        result = selectAction(7, 1);
    }
    return result;
}

UiResult drawCustomize(const UiSpace& space, const UiModel& model) {
    UiResult result{};
    title(space, "MAKE IT YOURS", "SAME TIMING. YOUR SIGNATURE.");
    panel(space, {314, 220, 652, 347}, kMint);

    constexpr std::array<Color, 6> palette{
        Color{71, 240, 219, 255}, Color{188, 106, 255, 255},
        Color{224, 255, 112, 255}, Color{255, 166, 82, 255},
        Color{82, 169, 255, 255}, Color{255, 106, 171, 255},
    };
    constexpr std::array<std::string_view, 6> styleNames{
        "THE PULSE", "NIGHT SHIFT", "LIME LIGHT", "SUNSPARK",
        "BLUE HOUR", "AFTERGLOW",
    };
    constexpr int styleCount = static_cast<int>(palette.size());
    const int styleIndex = ((model.characterStyle % styleCount) + styleCount) % styleCount;
    const Color runnerColor = palette[static_cast<std::size_t>(styleIndex)];

    const float bob = std::sin(model.time * 2.3F) * 8.0F;
    const Vector2 center = space.point(640, 346 + bob);
    const float side = space.px(118);
    const Rectangle shadow{center.x - side * 0.5F + space.px(9),
                           center.y - side * 0.5F + space.px(12), side, side};
    rounded(shadow, withAlpha(kInk, 220), 0.12F);
    Rectangle chip{center.x - side * 0.5F, center.y - side * 0.5F, side, side};
    DrawRectanglePro(chip, Vector2{side * 0.5F, side * 0.5F},
                     std::sin(model.time * 0.6F) * 8.0F,
                     runnerColor);
    DrawRectanglePro(Rectangle{chip.x + side * 0.21F, chip.y + side * 0.21F,
                               side * 0.58F, side * 0.58F},
                     Vector2{side * 0.29F, side * 0.29F},
                     -std::sin(model.time * 0.6F) * 8.0F,
                     Color{21, 33, 72, 255});
    const Color runnerFace = styleIndex == 2 ? kInk : kLime;
    DrawCircleV(space.point(613, 338 + bob), space.px(5), runnerFace);
    DrawCircleV(space.point(667, 338 + bob), space.px(5), runnerFace);
    DrawLineEx(space.point(613, 370 + bob), space.point(667, 370 + bob),
               space.px(5), kLime);
    textAt(space, "SIGNAL RUNNER", 640, 436, 18, kWhite, false, 1.5F);
    textAt(space, "STYLE " + std::to_string(styleIndex + 1) + "   /   " +
                    std::string(styleNames[static_cast<std::size_t>(styleIndex)]),
           640, 471, 11, runnerColor,
           false, 1.2F);

    if (button(space, {372, 316, 58, 60}, "<", kViolet, 31)) {
        result = command(UiCommand::CycleCharacter, -1);
    }
    if (button(space, {850, 316, 58, 60}, ">", kViolet, 31)) {
        result = command(UiCommand::CycleCharacter, 1);
    }
    if (button(space, {493, 523, 294, 58}, "BACK TO MENU", kViolet, 16) ||
        IsKeyPressed(KEY_ESCAPE)) {
        return command(UiCommand::Back);
    }
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) {
        result = command(UiCommand::CycleCharacter, -1);
    } else if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
        result = command(UiCommand::CycleCharacter, 1);
    }
    return result;
}

UiResult drawHud(const UiSpace& space, const UiModel& model) {
    UiResult result{};
    const int count = levelCount(model);
    textAt(space, "RUN " + std::to_string(std::max(1, model.attempts)),
           116.0F, 34.0F, 15.0F, kWhite, true, 1.2F);
    if (count > 0) {
        textAt(space, safeLevelName(model, model.selectedLevel),
               640.0F, 31.0F, 14.0F, kMint, true, 1.0F);
    }
    if (button(space, {1157, 24, 76, 52}, "II", kMint, 25)) {
        result = command(UiCommand::TogglePause);
    }

    const float percent = std::clamp(model.runPercent, 0.0F, 100.0F);
    textAt(space, std::to_string(static_cast<int>(percent)) + "%", 640, 72,
           13.0F, kWhite, true);
    progressBar(space, 282, 98, 716, 9, percent, model.practice ? kViolet : kMint);
    if (model.practice) {
        rounded(space.rect(28, 94, 146, 29), withAlpha(kViolet, 220), 0.4F);
        textAt(space, "PRACTICE", 101, 99, 11, kInk, false, 1.2F);
    }
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P)) {
        result = command(UiCommand::TogglePause);
    } else if (IsKeyPressed(KEY_R)) {
        result = command(UiCommand::Restart);
    } else if (IsKeyPressed(KEY_TAB)) {
        result = command(UiCommand::TogglePractice);
    }
    return result;
}

UiResult drawPaused(const UiSpace& space, const UiModel& model) {
    UiResult result{};
    const Rectangle shade = space.rect(0, 0, kDesignWidth, kDesignHeight);
    DrawRectangleRec(shade, withAlpha(kInk, 174));
    panel(space, {365, 175, 550, 418}, kMint);
    textAt(space, "PAUSED", 640, 210, 43, kWhite, true, 1.8F);
    textAt(space, "TAKE A BREATH. FIND THE BEAT.", 640, 266, 12, kMuted,
           false, 1.3F);

    if (button(space, {455, 308, 370, 66}, "RESUME RUN", kMint, 21, true)) {
        result = command(UiCommand::TogglePause);
    }
    if (button(space, {455, 390, 370, 57}, "RESTART THIS ROUTE", kViolet, 17)) {
        result = command(UiCommand::Restart);
    }
    const std::string practiceLabel = model.practice ? "PRACTICE MODE  /  ON" : "PRACTICE MODE  /  OFF";
    if (button(space, {455, 462, 370, 52}, practiceLabel,
               model.practice ? kLime : kMuted, 14)) {
        result = command(UiCommand::TogglePractice);
    }
    if (button(space, {455, 522, 370, 51}, "RETURN TO MENU", kPink, 15)) {
        result = command(UiCommand::Back);
    }
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P) ||
        IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
        result = command(UiCommand::TogglePause);
    } else if (IsKeyPressed(KEY_R)) {
        result = command(UiCommand::Restart);
    } else if (IsKeyPressed(KEY_TAB)) {
        result = command(UiCommand::TogglePractice);
    }
    return result;
}

UiResult drawResults(const UiSpace& space, const UiModel& model) {
    UiResult result{};
    const bool failed = model.runFailed;
    const bool completed = model.completed;
    const Rectangle shade = space.rect(0, 0, kDesignWidth, kDesignHeight);
    DrawRectangleRec(shade, withAlpha(kInk, 135));
    const Color resultAccent = failed ? kPink : kLime;
    const std::string_view heading = failed ? "SIGNAL LOST"
        : completed ? "ROUTE COMPLETE" : "RUN SUMMARY";
    const std::string_view tagline = failed ? "THE NEXT BEAT IS YOURS TO CLAIM"
        : completed ? "YOU FOUND THE FLOW" : "YOUR RUN IS READY";
    const std::string_view retryLabel = failed ? "TRY AGAIN" : "RUN IT AGAIN";
    panel(space, {330, 159, 620, 458}, resultAccent);
    textAt(space, heading, 640, 198, 38, resultAccent, true, 1.2F);
    textAt(space, tagline, 640, 256, 14, kMuted, false, 1.5F);
    textAt(space, std::to_string(std::clamp(static_cast<int>(model.runPercent), 0, 100)) + "%",
           640, 305, 51, kWhite, true, 1.0F);
    progressBar(space, 432, 372, 416, 15, model.runPercent,
                failed ? kPink : kMint);
    textAt(space, "BEST  " + std::to_string(model.bestPercent) + "%   /   RUN " +
                    std::to_string(std::max(1, model.attempts)),
           640, 412, 14, kWhite, false, 1.0F);
    textAt(space, "COLLECTED SIGNALS  " + std::to_string(model.collectibleCount),
           640, 447, 13, kLime, false, 1.0F);
    if (button(space, {435, 489, 370, 61}, retryLabel, failed ? kPink : kMint,
               19, true)) {
        result = command(UiCommand::StartSelected);
    }
    if (button(space, {485, 561, 270, 50}, "BACK TO ROUTES", kViolet, 14)) {
        result = command(UiCommand::Back);
    }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_R)) {
        result = command(UiCommand::StartSelected);
    } else if (IsKeyPressed(KEY_ESCAPE)) {
        result = command(UiCommand::Back);
    }
    return result;
}

} // namespace

UiResult drawUi(const UiModel& model, int width, int height) {
    if (width <= 0 || height <= 0) return {};
    const float scale = std::min(static_cast<float>(width) / kDesignWidth,
                                 static_cast<float>(height) / kDesignHeight);
    const float left = (static_cast<float>(width) - kDesignWidth * scale) * 0.5F;
    const float top = (static_cast<float>(height) - kDesignHeight * scale) * 0.5F;
    const Vector2 mouseScreen = GetMousePosition();
    // rect() returns physical screen coordinates, so keep the pointer in the
    // same space for hit testing (including letterboxed non-16:9 windows).
    const UiSpace space{scale, left, top, mouseScreen};

    switch (model.screen) {
    case GameScreen::Menu: return drawMenu(space, model);
    case GameScreen::Levels: return drawLevels(space, model);
    case GameScreen::Settings: return drawSettings(space, model);
    case GameScreen::Customize: return drawCustomize(space, model);
    case GameScreen::Playing: return drawHud(space, model);
    case GameScreen::Paused: return drawPaused(space, model);
    case GameScreen::Results: return drawResults(space, model);
    }
    return {};
}

void shutdownUi() noexcept {
    UiFontCache& cache = fontCache();
    if (cache.loaded && IsWindowReady()) UnloadFont(cache.font);
    cache.font = Font{};
    cache.loaded = false;
    cache.checked = false;
}

} // namespace vectordash
