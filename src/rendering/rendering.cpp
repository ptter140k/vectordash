#include "vectordash/rendering.hpp"

#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace vectordash {
namespace {

constexpr float kReferenceWidth = 1280.0F;
constexpr float kReferenceHeight = 720.0F;
constexpr float kFloorY = 610.0F;

Color color(Color4 c, float alpha = 1.0F) {
    const auto a = static_cast<unsigned char>(std::clamp(
        static_cast<int>(std::lround(static_cast<float>(c.a) * alpha)), 0, 255));
    return Color{c.r, c.g, c.b, a};
}

Color withAlpha(Color c, float alpha) {
    c.a = static_cast<unsigned char>(std::clamp(
        static_cast<int>(std::lround(static_cast<float>(c.a) * alpha)), 0, 255));
    return c;
}

Color mix(Color a, Color b, float t) {
    t = std::clamp(t, 0.0F, 1.0F);
    return Color{
        static_cast<unsigned char>(std::lround(a.r + (b.r - a.r) * t)),
        static_cast<unsigned char>(std::lround(a.g + (b.g - a.g) * t)),
        static_cast<unsigned char>(std::lround(a.b + (b.b - a.b) * t)),
        static_cast<unsigned char>(std::lround(a.a + (b.a - a.a) * t))};
}

void glowCircle(Vector2 center, float radius, Color tint, float strength) {
    DrawCircleV(center, radius * 2.8F, withAlpha(tint, 0.035F * strength));
    DrawCircleV(center, radius * 1.9F, withAlpha(tint, 0.075F * strength));
    DrawCircleV(center, radius * 1.25F, withAlpha(tint, 0.12F * strength));
}

void glowEllipse(float centerX, float centerY, float radiusX, float radiusY,
                 Color tint, float strength) {
    for (int i = 4; i >= 1; --i) {
        const float fraction = static_cast<float>(i) / 4.0F;
        const float alpha = (1.0F - fraction * 0.72F) * 0.055F * strength;
        DrawEllipse(static_cast<int>(centerX), static_cast<int>(centerY),
                    radiusX * fraction, radiusY * fraction, withAlpha(tint, alpha));
    }
}

void drawBackground(const Theme& theme, float time, float cameraX, bool beatFlash,
                    bool particles, bool menuMode) {
    const Color top = color(theme.skyTop);
    const Color bottom = color(theme.skyBottom);
    DrawRectangleGradientV(0, 0, 1280, 720, top, bottom);
    if (!menuMode) {
        // Let each level's authored accent colors shape the open sky, not just
        // the edge details. The low-opacity wash keeps the player and hazards crisp.
        DrawRectangleGradientV(0, 0, 1280, 610,
                               color(theme.accentAlt, 0.11F),
                               color(theme.accent, 0.055F));
    }

    // Broad color blooms sit behind the tiled wall and keep each stage distinct.
    const float bloomShift = std::sin(time * 0.31F) * 45.0F;
    glowEllipse(260.0F + bloomShift, 285.0F, 410.0F, 220.0F,
                color(theme.accentAlt), menuMode ? 1.25F : 2.15F);
    glowEllipse(1010.0F - bloomShift, 340.0F, 380.0F, 245.0F,
                color(theme.accent), menuMode ? 0.9F : 1.55F);

    // A deep, staggered wall of beveled panels gives the background the chunky
    // geometry of an arcade platformer while moving at two different parallax rates.
    struct Panel {
        float x;
        float y;
        float w;
        float h;
        int tint;
    };
    constexpr Panel panels[] = {
        {0.0F, 74.0F, 246.0F, 168.0F, 0}, {278.0F, 24.0F, 308.0F, 190.0F, 1},
        {627.0F, 97.0F, 228.0F, 151.0F, 0}, {896.0F, 42.0F, 323.0F, 205.0F, 1},
        {1238.0F, 95.0F, 235.0F, 156.0F, 0}, {66.0F, 273.0F, 214.0F, 144.0F, 1},
        {322.0F, 251.0F, 280.0F, 196.0F, 0}, {651.0F, 278.0F, 249.0F, 153.0F, 1},
        {946.0F, 269.0F, 282.0F, 178.0F, 0}, {1250.0F, 272.0F, 215.0F, 153.0F, 1},
        {-24.0F, 438.0F, 238.0F, 148.0F, 1}, {270.0F, 459.0F, 261.0F, 127.0F, 0},
        {575.0F, 435.0F, 281.0F, 151.0F, 1}, {900.0F, 457.0F, 250.0F, 129.0F, 0},
        {1193.0F, 433.0F, 246.0F, 153.0F, 1}};
    const float farDrift = std::fmod(cameraX * 0.065F + time * 3.5F, 360.0F);
    const float nearDrift = std::fmod(cameraX * 0.14F + time * 7.0F, 360.0F);
    for (const Panel& source : panels) {
        const float drift = source.tint == 0 ? farDrift : nearDrift;
        const float x = source.x - drift;
        const Rectangle panel{x, source.y, source.w, source.h};
        const Color panelColor = color(source.tint == 0 ? theme.accentAlt : theme.accent,
                                       menuMode ? (source.tint == 0 ? 0.37F : 0.27F)
                                                : (source.tint == 0 ? 0.28F : 0.22F));
        const Color edge = color(source.tint == 0 ? theme.highlight : theme.accent,
                                 menuMode ? (source.tint == 0 ? 0.92F : 0.82F)
                                          : (source.tint == 0 ? 0.76F : 0.67F));
        const float frameWidth = menuMode ? 4.2F : 3.0F;
        DrawRectangleRounded(Rectangle{x + 7.0F, source.y + 9.0F,
                                       source.w, source.h}, 0.025F, 4,
                             menuMode ? Color{82, 25, 4, 145} : Color{4, 6, 18, 105});
        if (menuMode) {
            DrawRectangleRounded(Rectangle{x - 3.0F, source.y - 3.0F,
                                           source.w + 6.0F, source.h + 6.0F},
                                 0.025F, 4, color(theme.accentAlt, 0.34F));
        }
        DrawRectangleRounded(panel, 0.025F, 4, panelColor);
        DrawRectangleRoundedLinesEx(panel, 0.025F, 4, frameWidth, edge);
        DrawRectangleRoundedLinesEx(Rectangle{x + 7.0F, source.y + 7.0F,
                                              source.w - 14.0F, source.h - 14.0F},
                                    0.025F, 4, menuMode ? 1.8F : 1.4F,
                                    color(theme.accent, menuMode ? 0.66F : 0.43F));
        DrawRectangleRounded(Rectangle{x + 17.0F, source.y + 16.0F,
                                       source.w - 34.0F, 5.0F}, 0.8F, 4,
                             color(theme.highlight, menuMode ? 0.85F : 0.55F));
        DrawRectangleRounded(Rectangle{x + 17.0F, source.y + 28.0F,
                                       source.w * 0.36F, 3.0F}, 0.8F, 4,
                             color(theme.accent, menuMode ? 0.66F : 0.48F));
        DrawLineEx(Vector2{x + 13.0F, source.y + source.h - 14.0F},
                   Vector2{x + source.w - 13.0F, source.y + source.h - 14.0F},
                   menuMode ? 2.0F : 1.0F,
                   color(theme.accentAlt, menuMode ? 0.58F : 0.42F));
        if (menuMode) {
            DrawLineEx(Vector2{x + 1.5F, source.y + 13.0F},
                       Vector2{x + 1.5F, source.y + source.h - 13.0F},
                       3.0F, color(theme.highlight, 0.58F));
            DrawLineEx(Vector2{x + source.w - 2.0F, source.y + 13.0F},
                       Vector2{x + source.w - 2.0F, source.y + source.h - 13.0F},
                       2.5F, color(theme.accentAlt, 0.62F));
        }
    }

    // Small luminous diamond joints make the panel field feel assembled from
    // designed pieces rather than repeated boxes.
    for (int i = 0; i < 7; ++i) {
        const float x = std::fmod(static_cast<float>(i) * 211.0F - farDrift * 0.55F + 1440.0F,
                                  1440.0F) - 70.0F;
        const float y = 237.0F + static_cast<float>((i * 47) % 125);
        const float pulse = 0.55F + 0.45F * std::sin(time * 1.8F + static_cast<float>(i));
        DrawPoly(Vector2{x, y}, 4, 5.0F + pulse * 2.0F, 45.0F,
                 color(theme.highlight, 0.45F + pulse * 0.35F));
    }

    // Horizon lattice converges slightly, adding depth without obscuring gameplay.
    const float gridOffset = std::fmod(cameraX * 0.31F, 78.0F);
    for (int i = -1; i <= 18; ++i) {
        const float x = static_cast<float>(i) * 78.0F - gridOffset;
        const float lean = (x - 640.0F) * 0.10F;
        DrawLineEx(Vector2{x, 385.0F}, Vector2{x + lean, 608.0F}, 1.2F,
                   color(theme.accent, 0.12F));
    }
    for (int i = 0; i < 6; ++i) {
        const float y = 409.0F + static_cast<float>(i) * 34.0F;
        const float alpha = 0.045F + static_cast<float>(i) * 0.012F;
        DrawLineEx(Vector2{0.0F, y}, Vector2{1280.0F, y}, 1.0F,
                   color(theme.accentAlt, alpha));
    }

    // Floating motes and tiny streaks add motion while staying allocation-free.
    if (particles) {
        for (int i = 0; i < 38; ++i) {
            const float seed = static_cast<float>(i) * 91.73F;
            const float x = std::fmod(seed * 4.1F +
                                          time * (11.0F + static_cast<float>(i % 4)) +
                                          cameraX * (0.045F + static_cast<float>(i % 3) * 0.02F),
                                      1360.0F) - 40.0F;
            const float y = 70.0F + std::fmod(seed * 2.63F + std::sin(time * 0.7F + seed) * 36.0F,
                                              450.0F);
            const float pulse = 0.45F + 0.55F * std::sin(time * 1.7F + seed);
            const Color tint = (i % 3 == 0) ? color(theme.highlight) : color(theme.accent);
            const float radius = 1.5F + static_cast<float>(i % 3);
            if (i % 5 == 0) {
                DrawLineEx(Vector2{x - 12.0F, y}, Vector2{x + 12.0F, y}, 1.0F,
                           withAlpha(tint, 0.19F + pulse * 0.18F));
            }
            DrawCircleV(Vector2{x, y}, radius,
                        withAlpha(tint, 0.28F + pulse * 0.42F));
        }
    }

    if (beatFlash) {
        const float pulse = 0.5F + 0.5F * std::sin(time * 18.0F);
        DrawRectangle(0, 0, 1280, 610, color(theme.accent, 0.025F + pulse * 0.025F));
        glowEllipse(640.0F, 320.0F, 570.0F, 300.0F, color(theme.highlight), 0.5F);
    }
}

void drawFloor(const Theme& theme, float cameraX) {
    DrawRectangleGradientV(0, 588, 1280, 132, color(theme.accentAlt, 0.10F),
                           color(theme.floor));
    DrawRectangle(0, static_cast<int>(kFloorY + 10.0F), 1280, 100,
                  color(theme.floor, 0.82F));
    DrawRectangleGradientV(0, 610, 1280, 33, color(theme.floor, 0.18F),
                           color(theme.accentAlt, 0.075F));
    DrawLineEx(Vector2{0.0F, kFloorY - 5.0F}, Vector2{1280.0F, kFloorY - 5.0F},
               13.0F, color(theme.accent, 0.08F));
    DrawLineEx(Vector2{0.0F, kFloorY}, Vector2{1280.0F, kFloorY}, 4.0F,
               color(theme.accent));
    DrawLineEx(Vector2{0.0F, kFloorY + 5.0F}, Vector2{1280.0F, kFloorY + 5.0F},
               1.4F, color(theme.highlight, 0.70F));

    const float offset = std::fmod(cameraX, 72.0F);
    for (int i = -1; i < 20; ++i) {
        const float x = static_cast<float>(i) * 72.0F - offset;
        const float lean = (x - 640.0F) * 0.08F;
        DrawLineEx(Vector2{x, kFloorY + 13.0F}, Vector2{x + lean, 719.0F}, 1.2F,
                   color(theme.accent, 0.14F));
        DrawRectangleRounded(Rectangle{x + 11.0F, 638.0F, 30.0F, 4.0F}, 0.8F, 4,
                             color(theme.accentAlt, 0.34F));
        DrawRectangleRounded(Rectangle{x + 18.0F, 650.0F, 15.0F, 3.0F}, 0.8F, 4,
                             color(theme.highlight, 0.28F));
    }

    for (int i = -1; i < 7; ++i) {
        const float x = static_cast<float>(i) * 218.0F - std::fmod(cameraX * 0.48F, 218.0F);
        const float inset = 13.0F + static_cast<float>((i + 2) % 3) * 10.0F;
        DrawRectangleRounded(Rectangle{x + inset, 682.0F, 168.0F - inset, 10.0F},
                             0.7F, 4, color(theme.accentAlt, 0.18F));
    }
}

void drawRouteSigil(const Theme& theme, float time) {
    const Vector2 center{640.0F, 355.0F};
    const float spin = static_cast<float>(std::fmod(time * 10.0F, 360.0F));
    glowEllipse(center.x, center.y, 285.0F, 235.0F, color(theme.accentAlt), 0.65F);
    DrawCircleLines(static_cast<int>(center.x), static_cast<int>(center.y), 198.0F,
                    color(theme.accent, 0.19F));
    DrawCircleLines(static_cast<int>(center.x), static_cast<int>(center.y), 212.0F,
                    color(theme.accentAlt, 0.24F));
    DrawCircleLines(static_cast<int>(center.x), static_cast<int>(center.y), 184.0F,
                    color(theme.highlight, 0.13F));
    for (int i = 0; i < 8; ++i) {
        const float angle = (spin + static_cast<float>(i) * 45.0F) * DEG2RAD;
        const float inner = 168.0F;
        const float outer = (i % 2 == 0) ? 213.0F : 198.0F;
        const Vector2 a{center.x + std::cos(angle) * inner,
                        center.y + std::sin(angle) * inner};
        const Vector2 b{center.x + std::cos(angle) * outer,
                        center.y + std::sin(angle) * outer};
        DrawLineEx(a, b, i % 2 == 0 ? 2.4F : 1.4F,
                   i % 2 == 0 ? color(theme.highlight, 0.40F)
                              : color(theme.accent, 0.28F));
        DrawPoly(b, 4, i % 2 == 0 ? 5.0F : 3.2F,
                 spin + static_cast<float>(i) * 45.0F,
                 color(theme.accentAlt, i % 2 == 0 ? 0.65F : 0.38F));
    }
}

void drawBlock(float x, float y, float w, float h, const Theme& theme, bool moving) {
    const Color core = moving ? color(theme.accentAlt) : color(theme.accent);
    const Color edge = color(theme.highlight);
    const Rectangle body{x, y, w, h};
    DrawRectangleRounded(Rectangle{x - 8.0F, y - 8.0F, w + 16.0F, h + 16.0F},
                         0.04F, 4, withAlpha(core, 0.12F));
    DrawRectangleRoundedLinesEx(Rectangle{x - 3.0F, y - 3.0F, w + 6.0F, h + 6.0F},
                                0.04F, 4, 2.0F, withAlpha(core, 0.72F));
    DrawRectangleRec(Rectangle{x + 5.0F, y + 6.0F, w, h}, Color{4, 6, 20, 230});
    // Keep obstacle faces in deep ink so the newly saturated stage backdrops
    // never swallow their collision silhouette.
    DrawRectangleRec(body, Color{8, 8, 31, 250});
    DrawRectangleRec(Rectangle{x + 4.0F, y + 4.0F, std::max(3.0F, w - 8.0F),
                               std::max(3.0F, h - 8.0F)},
                     withAlpha(core, 0.18F));
    DrawRectangleLinesEx(body, 3.0F, edge);
    DrawRectangleRec(Rectangle{x + 7.0F, y + 7.0F, std::max(3.0F, w - 14.0F), 4.0F},
                     withAlpha(edge, 0.98F));
    DrawRectangleRec(Rectangle{x + 7.0F, y + 14.0F, std::max(3.0F, w * 0.34F), 2.0F},
                     withAlpha(core, 0.76F));
    if (w > 36.0F && h > 36.0F) {
        DrawLineEx(Vector2{x + w * 0.2F, y + h * 0.34F},
                   Vector2{x + w * 0.8F, y + h * 0.34F}, 2.0F,
                   withAlpha(edge, 0.6F));
        DrawLineEx(Vector2{x + w * 0.2F, y + h * 0.69F},
                   Vector2{x + w * 0.8F, y + h * 0.69F}, 2.0F,
                   withAlpha(core, 0.7F));
    }
}

void drawSpike(float x, float y, float w, float h, const Theme& theme) {
    const Vector2 a{x, y + h};
    const Vector2 b{x + w * 0.5F, y};
    const Vector2 c{x + w, y + h};
    DrawTriangle(Vector2{x - 5.0F, y + h + 3.0F}, Vector2{x + w * 0.5F, y - 7.0F},
                 Vector2{x + w + 5.0F, y + h + 3.0F}, color(theme.accentAlt, 0.22F));
    DrawTriangle(a, b, c, Color{8, 7, 30, 255});
    DrawTriangle(Vector2{x + w * 0.18F, y + h * 0.88F},
                 Vector2{x + w * 0.5F, y + h * 0.14F},
                 Vector2{x + w * 0.82F, y + h * 0.88F},
                 color(theme.accentAlt, 0.38F));
    DrawTriangle(Vector2{x + w * 0.28F, y + h * 0.77F},
                 Vector2{x + w * 0.5F, y + h * 0.25F},
                 Vector2{x + w * 0.72F, y + h * 0.77F}, Color{34, 19, 69, 220});
    DrawLineEx(a, b, 3.2F, color(theme.highlight));
    DrawLineEx(b, c, 3.2F, color(theme.accent));
    DrawLineEx(c, a, 2.0F, color(theme.accentAlt, 0.95F));
    DrawLineEx(Vector2{x + w * 0.18F, y + h * 0.87F},
               Vector2{x + w * 0.5F, y + h * 0.18F}, 1.2F,
               color(theme.highlight, 0.8F));
}

void drawObject(const LevelObject& object, float cameraX, float time, const Theme& theme) {
    const float x = object.x - cameraX;
    float y = object.y;
    if (object.kind == ObjectKind::MovingBlock) {
        y += std::sin(time * (object.value == 0.0F ? 1.5F : object.value) + object.phase) *
             object.amplitude;
    }
    const float w = std::max(12.0F, object.width);
    const float h = std::max(12.0F, object.height);

    switch (object.kind) {
        case ObjectKind::Solid:
            drawBlock(x, y, w, h, theme, false);
            break;
        case ObjectKind::MovingBlock:
            drawBlock(x, y, w, h, theme, true);
            break;
        case ObjectKind::Spike: {
            const int count = std::max(1, static_cast<int>(std::floor(w / 40.0F)));
            const float spikeW = w / static_cast<float>(count);
            for (int i = 0; i < count; ++i) {
                drawSpike(x + static_cast<float>(i) * spikeW, y, spikeW, h, theme);
            }
            break;
        }
        case ObjectKind::GravityReverse: {
            const Vector2 center{x + w * 0.5F, y + h * 0.5F};
            const float r = std::min(w, h) * 0.42F;
            glowCircle(center, r, color(theme.accentAlt), 1.0F);
            DrawCircleLines(static_cast<int>(center.x), static_cast<int>(center.y), r,
                            color(theme.accentAlt));
            DrawCircleLines(static_cast<int>(center.x), static_cast<int>(center.y), r * 0.62F,
                            color(theme.accent, 0.85F));
            DrawPoly(center, 3, r * 0.25F, static_cast<float>(std::fmod(time * 75.0F, 360.0F)),
                     color(theme.highlight));
            break;
        }
        case ObjectKind::JumpPad: {
            const Rectangle pad{x, y, w, h};
            DrawRectangleRounded(Rectangle{x - 5.0F, y - 6.0F, w + 10.0F, h + 12.0F},
                                 0.3F, 4, color(theme.accent, 0.16F));
            DrawRectangleRounded(pad, 0.3F, 4, color(theme.accentAlt));
            DrawRectangleRoundedLinesEx(pad, 0.3F, 4, 2.0F, color(theme.highlight));
            DrawLineEx(Vector2{x + w * 0.2F, y + h * 0.3F},
                       Vector2{x + w * 0.5F, y - h * 0.65F}, 3.0F,
                       color(theme.highlight));
            DrawLineEx(Vector2{x + w * 0.5F, y - h * 0.65F},
                       Vector2{x + w * 0.8F, y + h * 0.3F}, 3.0F,
                       color(theme.highlight));
            break;
        }
        case ObjectKind::AirJumpOrb: {
            const Vector2 center{x + w * 0.5F, y + h * 0.5F};
            const float radius = std::min(w, h) * 0.38F;
            glowCircle(center, radius, color(theme.highlight), 1.1F);
            DrawCircleV(center, radius, color(theme.skyTop));
            DrawCircleLines(static_cast<int>(center.x), static_cast<int>(center.y), radius,
                            color(theme.highlight));
            DrawCircleLines(static_cast<int>(center.x), static_cast<int>(center.y), radius * 0.68F,
                            color(theme.accent));
            DrawLineEx(Vector2{center.x - radius * 0.38F, center.y},
                       Vector2{center.x + radius * 0.38F, center.y}, 2.5F,
                       color(theme.highlight));
            DrawLineEx(Vector2{center.x, center.y - radius * 0.38F},
                       Vector2{center.x, center.y + radius * 0.38F}, 2.5F,
                       color(theme.highlight));
            break;
        }
        case ObjectKind::SpeedBoost:
        case ObjectKind::SpeedBrake: {
            const Color c = object.kind == ObjectKind::SpeedBoost ? color(theme.highlight)
                                                                  : color(theme.accentAlt);
            for (int i = 0; i < 3; ++i) {
                const float cx = x + w * 0.25F + static_cast<float>(i) * w * 0.23F;
                const float cy = y + h * 0.5F;
                const float dir = object.kind == ObjectKind::SpeedBoost ? 1.0F : -1.0F;
                DrawTriangle(Vector2{cx - dir * 9.0F, cy - 13.0F},
                             Vector2{cx + dir * 9.0F, cy},
                             Vector2{cx - dir * 9.0F, cy + 13.0F}, withAlpha(c, 0.75F));
            }
            DrawRectangleLinesEx(Rectangle{x, y, w, h}, 2.0F, withAlpha(c, 0.8F));
            break;
        }
        case ObjectKind::Collectible: {
            const Vector2 center{x + w * 0.5F, y + h * 0.5F};
            const float radius = std::min(w, h) * (0.34F + 0.04F * std::sin(time * 3.0F));
            glowCircle(center, radius, color(theme.highlight), 1.0F);
            DrawPoly(center, 4, radius, 45.0F, color(theme.highlight));
            DrawPoly(center, 4, radius * 0.58F, 45.0F, color(theme.accentAlt));
            DrawCircleV(center, 2.2F, color(theme.skyTop));
            break;
        }
        case ObjectKind::Checkpoint: {
            const float cx = x + w * 0.5F;
            DrawLineEx(Vector2{cx, y + h}, Vector2{cx, y}, 2.0F,
                       color(theme.accent, 0.8F));
            DrawCircleV(Vector2{cx, y + 8.0F}, 9.0F, color(theme.accent));
            DrawCircleV(Vector2{cx, y + 8.0F}, 4.0F, color(theme.skyTop));
            DrawRectangleRounded(Rectangle{cx + 4.0F, y + 6.0F, 35.0F, 17.0F}, 0.25F, 4,
                                 color(theme.accent, 0.86F));
            break;
        }
        case ObjectKind::FinishLine: {
            const float cx = x + w * 0.5F;
            DrawRectangle(static_cast<int>(std::lround(x)), 0,
                          static_cast<int>(std::lround(w)), 610,
                          color(theme.accentAlt, 0.055F));
            DrawLineEx(Vector2{cx, 55.0F}, Vector2{cx, 610.0F}, 5.0F,
                       color(theme.highlight));
            for (int i = 0; i < 5; ++i) {
                const float yLine = 85.0F + static_cast<float>(i) * 95.0F;
                DrawLineEx(Vector2{cx - 15.0F, yLine}, Vector2{cx + 15.0F, yLine}, 2.0F,
                           color(theme.accent, 0.72F));
            }
            DrawCircleV(Vector2{cx, 68.0F}, 13.0F, color(theme.highlight));
            DrawCircleV(Vector2{cx, 68.0F}, 6.0F, color(theme.skyTop));
            break;
        }
    }
}

void drawPlayer(const PlayerState& player, float cameraX, float time,
                const Theme& theme, bool particles) {
    const float x = player.worldX - cameraX;
    const float y = player.y;
    const float size = player.size;
    const Vector2 center{x + size * 0.5F, y + size * 0.5F};
    if (player.alive) {
        for (int i = 8; i > 0; --i) {
            const float trailX = x - static_cast<float>(i) * 12.0F;
            const float trailSize = size * (1.10F - static_cast<float>(i) * 0.08F);
            const Color trail = (i % 2 == 0) ? color(theme.accent) : color(theme.accentAlt);
            DrawRectanglePro(Rectangle{trailX, center.y - trailSize * 0.5F,
                                       trailSize, trailSize},
                             Vector2{trailSize * 0.5F, trailSize * 0.5F},
                             player.rotation,
                             withAlpha(trail, 0.11F + 0.045F * static_cast<float>(8 - i)));
            if (particles && i % 2 == 0) {
                const Vector2 spark{trailX - 3.0F,
                                    center.y + std::sin(time * 9.0F + static_cast<float>(i)) * 9.0F};
                DrawCircleV(spark, 3.1F, color(theme.highlight, 0.18F));
                DrawCircleV(spark, 1.8F, color(theme.highlight, 0.85F));
                DrawLineEx(Vector2{spark.x - 4.0F, spark.y},
                           Vector2{spark.x + 4.0F, spark.y}, 1.0F,
                           color(theme.accent, 0.78F));
            }
        }
        glowCircle(center, size * 0.68F, color(theme.accent), 1.55F);
        DrawRectanglePro(Rectangle{x - 5.0F, y - 5.0F, size + 10.0F, size + 10.0F},
                         Vector2{(size + 10.0F) * 0.5F, (size + 10.0F) * 0.5F},
                         player.rotation, color(theme.accent, 0.3F));
    }

    const Color core = player.alive ? color(theme.highlight) : color(theme.accentAlt, 0.72F);
    DrawRectanglePro(Rectangle{x + 2.0F, y + 3.0F, size, size},
                     Vector2{size * 0.5F, size * 0.5F}, player.rotation,
                     Color{7, 9, 25, 210});
    DrawRectanglePro(Rectangle{x, y, size, size}, Vector2{size * 0.5F, size * 0.5F},
                     player.rotation, core);
    DrawRectanglePro(Rectangle{x + size * 0.09F, y + size * 0.09F, size * 0.82F, size * 0.82F},
                     Vector2{size * 0.41F, size * 0.41F}, player.rotation,
                     withAlpha(color(theme.highlight), 0.42F));
    DrawRectanglePro(Rectangle{x + size * 0.18F, y + size * 0.18F, size * 0.64F, size * 0.64F},
                     Vector2{size * 0.32F, size * 0.32F}, -player.rotation * 0.55F,
                     color(theme.skyTop));
    DrawRectanglePro(Rectangle{x + size * 0.32F, y + size * 0.32F, size * 0.36F, size * 0.36F},
                     Vector2{size * 0.18F, size * 0.18F}, player.rotation * 0.35F,
                     color(theme.accent));
    if (!player.alive) {
        DrawLineEx(Vector2{center.x - 7.0F, center.y - 7.0F},
                   Vector2{center.x + 7.0F, center.y + 7.0F}, 3.0F,
                   color(theme.highlight));
        DrawLineEx(Vector2{center.x + 7.0F, center.y - 7.0F},
                   Vector2{center.x - 7.0F, center.y + 7.0F}, 3.0F,
                   color(theme.highlight));
    }
}

void drawWordmark(const char* label, float centerX, float topY, float size,
                  Color face, Color stroke, float spacing) {
    const Font font = GetFontDefault();
    const Vector2 measure = MeasureTextEx(font, label, size, spacing);
    const Vector2 pos{centerX - measure.x * 0.5F, topY};
    const float edge = std::max(2.0F, size * 0.065F);
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            if (x == 0 && y == 0) continue;
            DrawTextEx(font, label, Vector2{pos.x + static_cast<float>(x) * edge,
                                            pos.y + static_cast<float>(y) * edge},
                       size, spacing, stroke);
        }
    }
    DrawTextEx(font, label, Vector2{pos.x + 4.0F, pos.y + size * 0.08F}, size,
               spacing, Color{5, 8, 23, 235});
    DrawTextEx(font, label, pos, size, spacing, face);
}

} // namespace

void drawWorld(const RenderFrame& frame, int width, int height,
               const GameSettings& settings) {
    if (width <= 0 || height <= 0) return;
    const float scale = std::min(static_cast<float>(width) / kReferenceWidth,
                                 static_cast<float>(height) / kReferenceHeight);
    const float offsetX = (static_cast<float>(width) - kReferenceWidth * scale) * 0.5F;
    const float offsetY = (static_cast<float>(height) - kReferenceHeight * scale) * 0.5F;
    const Camera2D camera{Vector2{offsetX, offsetY}, Vector2{0.0F, 0.0F}, 0.0F, scale};
    BeginMode2D(camera);

    const Theme defaultTheme{};
    Theme menuTheme;
    menuTheme.skyTop = Color4{166, 48, 5, 255};
    menuTheme.skyBottom = Color4{255, 122, 8, 255};
    menuTheme.accent = Color4{66, 236, 229, 255};
    menuTheme.accentAlt = Color4{255, 148, 10, 255};
    menuTheme.highlight = Color4{227, 255, 87, 255};
    menuTheme.floor = Color4{75, 26, 13, 255};
    const Theme& theme = frame.screen == GameScreen::Menu ? menuTheme
                        : frame.level ? frame.level->theme : defaultTheme;
    const float time = frame.elapsed;
    const bool flash = frame.level && frame.beatFlash && settings.beatFlash;
    drawBackground(theme, time, frame.cameraX, flash, settings.particles,
                   frame.screen == GameScreen::Menu);
    drawFloor(theme, frame.cameraX);
    if (frame.screen == GameScreen::Levels) {
        drawRouteSigil(theme, time);
    }

    if (frame.level) {
        for (const LevelObject& object : frame.level->objects) {
            const float left = object.x - frame.cameraX;
            if (left > -180.0F && left < kReferenceWidth + 180.0F) {
                drawObject(object, frame.cameraX, time, theme);
            }
        }
        if (frame.screen == GameScreen::Playing || frame.screen == GameScreen::Paused ||
            frame.screen == GameScreen::Results) {
            drawPlayer(frame.player, frame.cameraX, time, theme, settings.particles);
        }
    }

    EndMode2D();
}

void drawLogo(float centerX, float topY, float scale, float time) {
    scale = std::max(0.1F, scale);
    const float pulse = 0.5F + 0.5F * std::sin(time * 2.1F);
    const float titleSize = 68.0F * scale;
    const Color mint = mix(Color{69, 255, 215, 255}, Color{187, 255, 101, 255}, pulse * 0.72F);
    drawWordmark("VECTOR", centerX, topY, titleSize, mint, Color{4, 7, 24, 255},
                 4.0F * scale);
    drawWordmark("DASH", centerX, topY + titleSize * 0.82F, titleSize * 0.74F,
                 Color{65, 231, 245, 255}, Color{4, 7, 24, 255}, 6.0F * scale);

    const float lineY = topY + titleSize * 1.56F;
    const float lineW = 182.0F * scale;
    const float travel = static_cast<float>(std::fmod(time * 92.0F, lineW));
    DrawRectangleRounded(Rectangle{centerX - lineW * 0.5F, lineY, lineW, 4.0F * scale},
                         0.8F, 4, Color{31, 70, 107, 210});
    DrawRectangleRounded(Rectangle{centerX - lineW * 0.5F + travel - 20.0F * scale,
                                   lineY, 40.0F * scale, 4.0F * scale},
                         0.8F, 4, Color{184, 255, 100, 235});
    DrawCircleV(Vector2{centerX - lineW * 0.5F - 13.0F * scale, lineY + 2.0F * scale},
                3.5F * scale, Color{65, 231, 245, 255});
    DrawCircleV(Vector2{centerX + lineW * 0.5F + 13.0F * scale, lineY + 2.0F * scale},
                3.5F * scale, Color{191, 91, 255, 255});
}

} // namespace vectordash
