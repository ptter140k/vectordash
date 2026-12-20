#include "vectordash/physics.hpp"

#include <algorithm>
#include <cmath>

namespace vectordash {
namespace {

constexpr float kGravity = 2050.0F;
constexpr float kJumpSpeed = 755.0F;
constexpr float kJumpBufferSeconds = 0.105F;
constexpr float kCoyoteSeconds = 0.075F;
constexpr float kRepeatJumpPeriod = 0.145F;
constexpr float kSpikeHitboxInset = 1.5F;
constexpr float kSweepSampleDistance = 1.0F;
constexpr float kContactTolerance = 0.25F;
constexpr int kMaxSweepSamples = 64;

struct Rect {
    float left;
    float top;
    float right;
    float bottom;
};

Rect playerRect(const PlayerState& player) noexcept {
    return {player.worldX, player.y, player.worldX + player.size,
            player.y + player.size};
}

Rect objectRect(const LevelObject& object, float time) noexcept {
    float y = object.y;
    if (object.kind == ObjectKind::MovingBlock && object.amplitude != 0.0F) {
        const float angularSpeed = object.value > 0.0F ? object.value : 1.75F;
        y += std::sin(object.phase + time * angularSpeed) * object.amplitude;
    }
    return {object.x, y, object.x + object.width, y + object.height};
}

Rect interpolateRect(const Rect& start, const Rect& end, float amount) noexcept {
    const float left = start.left + (end.left - start.left) * amount;
    const float top = start.top + (end.top - start.top) * amount;
    const float width = start.right - start.left;
    const float height = start.bottom - start.top;
    return {left, top, left + width, top + height};
}

bool overlaps(const Rect& a, const Rect& b) noexcept {
    return a.left < b.right && a.right > b.left && a.top < b.bottom &&
           a.bottom > b.top;
}

int sweepSampleCount(const Rect& playerStart, const Rect& playerEnd,
                     const Rect& objectStart, const Rect& objectEnd) noexcept {
    const float playerX = std::fabs(playerEnd.left - playerStart.left);
    const float playerY = std::fabs(playerEnd.top - playerStart.top);
    const float objectX = std::fabs(objectEnd.left - objectStart.left);
    const float objectY = std::fabs(objectEnd.top - objectStart.top);
    const float distance = std::max({playerX, playerY, objectX, objectY});
    return std::clamp(static_cast<int>(std::ceil(distance / kSweepSampleDistance)),
                      1, kMaxSweepSamples);
}

bool sweptRectsOverlap(const Rect& playerStart, const Rect& playerEnd,
                       const Rect& objectStart, const Rect& objectEnd) noexcept {
    const int steps = sweepSampleCount(playerStart, playerEnd,
                                       objectStart, objectEnd);
    for (int step = 0; step <= steps; ++step) {
        const float amount = static_cast<float>(step) / static_cast<float>(steps);
        if (overlaps(interpolateRect(playerStart, playerEnd, amount),
                     interpolateRect(objectStart, objectEnd, amount))) {
            return true;
        }
    }
    return false;
}

float cross(Vec2 a, Vec2 b, Vec2 p) noexcept {
    return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
}

bool pointInTriangle(Vec2 p, Vec2 a, Vec2 b, Vec2 c) noexcept {
    const float d1 = cross(a, b, p);
    const float d2 = cross(b, c, p);
    const float d3 = cross(c, a, p);
    constexpr float epsilon = 0.001F;
    return (d1 > epsilon && d2 > epsilon && d3 > epsilon) ||
           (d1 < -epsilon && d2 < -epsilon && d3 < -epsilon);
}

bool pointInRect(Vec2 p, const Rect& r) noexcept {
    return p.x > r.left + kContactTolerance &&
           p.x < r.right - kContactTolerance &&
           p.y > r.top + kContactTolerance &&
           p.y < r.bottom - kContactTolerance;
}

bool segmentsIntersect(Vec2 a, Vec2 b, Vec2 c, Vec2 d) noexcept {
    const float abC = cross(a, b, c);
    const float abD = cross(a, b, d);
    const float cdA = cross(c, d, a);
    const float cdB = cross(c, d, b);
    constexpr float epsilon = 0.001F;
    return ((abC > epsilon && abD < -epsilon) || (abC < -epsilon && abD > epsilon)) &&
           ((cdA > epsilon && cdB < -epsilon) || (cdA < -epsilon && cdB > epsilon));
}

bool triangleOverlapsRect(const Rect& r, const Rect& spike) noexcept {
    if (spike.right - spike.left <= 2.0F * kSpikeHitboxInset ||
        spike.bottom - spike.top <= 2.0F * kSpikeHitboxInset) {
        return false;
    }
    const Vec2 top{(spike.left + spike.right) * 0.5F,
                   spike.top + kSpikeHitboxInset};
    const Vec2 left{spike.left + kSpikeHitboxInset,
                    spike.bottom - kSpikeHitboxInset};
    const Vec2 right{spike.right - kSpikeHitboxInset,
                     spike.bottom - kSpikeHitboxInset};
    if (pointInRect(top, r) || pointInRect(left, r) || pointInRect(right, r)) {
        return true;
    }

    const Vec2 corners[4] = {{r.left, r.top}, {r.right, r.top},
                             {r.right, r.bottom}, {r.left, r.bottom}};
    for (const Vec2 corner : corners) {
        if (pointInTriangle(corner, top, left, right)) {
            return true;
        }
    }

    const Vec2 rectEdges[4][2] = {{corners[0], corners[1]}, {corners[1], corners[2]},
                                  {corners[2], corners[3]}, {corners[3], corners[0]}};
    const Vec2 triEdges[3][2] = {{top, left}, {left, right}, {right, top}};
    for (const auto& rectEdge : rectEdges) {
        for (const auto& triEdge : triEdges) {
            if (segmentsIntersect(rectEdge[0], rectEdge[1], triEdge[0], triEdge[1])) {
                return true;
            }
        }
    }
    return false;
}

bool sweptTriangleOverlap(const Rect& playerStart, const Rect& playerEnd,
                          const Rect& spike) noexcept {
    const int steps = sweepSampleCount(playerStart, playerEnd, spike, spike);
    for (int step = 0; step <= steps; ++step) {
        const float amount = static_cast<float>(step) / static_cast<float>(steps);
        if (triangleOverlapsRect(interpolateRect(playerStart, playerEnd, amount),
                                 spike)) {
            return true;
        }
    }
    return false;
}

float clampSpeed(float value) noexcept {
    return std::clamp(value, 0.55F, 2.25F);
}

} // namespace

void PlayerPhysics::reset(PlayerState& player, float spawnX, float floorY,
                          int checkpointIndex) noexcept {
    const float size = player.size > 0.0F ? player.size : 38.0F;
    player.worldX = std::max(0.0F, spawnX);
    player.y = floorY - size;
    player.verticalVelocity = 0.0F;
    player.size = size;
    player.rotation = 0.0F;
    player.jumpBuffer = 0.0F;
    player.coyoteTime = 0.0F;
    player.heldJumpTime = 0.0F;
    player.speedMultiplier = 1.0F;
    player.gravityDirection = 1;
    player.checkpointIndex = checkpointIndex;
    player.checkpointX = player.worldX;
    player.grounded = true;
    player.alive = true;
    player.complete = false;
    player.usedAirJump = false;
}

PhysicsEvents PlayerPhysics::step(PlayerState& player, const LevelData& level,
                                 const InputFrame& input, float floorY,
                                 float ceilingY, float deltaTime,
                                 float simulationTime, bool practice) noexcept {
    PhysicsEvents events{};
    if (!player.alive || player.complete || !std::isfinite(deltaTime) ||
        deltaTime <= 0.0F) {
        return events;
    }

    if (input.restartPressed) {
        const float spawn = practice && player.checkpointIndex >= 0
                                ? player.checkpointX
                                : 150.0F;
        const int checkpoint = practice ? player.checkpointIndex : -1;
        reset(player, spawn, floorY, checkpoint);
        return events;
    }

    // The host runs fixed 240 Hz steps. This defensive cap keeps accidental
    // larger calls stable while the collision code still sweeps horizontal motion.
    const float dt = std::min(deltaTime, 1.0F / 60.0F);
    const float safeFloor = std::max(floorY, ceilingY + player.size + 1.0F);
    const float safeCeiling = std::min(ceilingY, safeFloor - player.size - 1.0F);
    const float oldX = player.worldX;
    const Rect oldRect = playerRect(player);

    if (input.jumpPressed) {
        player.jumpBuffer = kJumpBufferSeconds;
    } else {
        player.jumpBuffer = std::max(0.0F, player.jumpBuffer - dt);
    }
    if (input.jumpHeld) {
        player.heldJumpTime = std::max(0.0F, player.heldJumpTime - dt);
        if (player.grounded && player.heldJumpTime <= 0.0F &&
            player.jumpBuffer <= 0.0F) {
            player.jumpBuffer = kJumpBufferSeconds;
        }
    } else {
        player.heldJumpTime = 0.0F;
    }
    if (player.grounded) {
        player.coyoteTime = kCoyoteSeconds;
    } else {
        player.coyoteTime = std::max(0.0F, player.coyoteTime - dt);
    }

    const float baseSpeed = std::max(60.0F, level.scrollSpeed);
    player.worldX += baseSpeed * clampSpeed(player.speedMultiplier) * dt;

    // Gates are crossed once because the runner only travels forward. Trigger
    // tests use the player's center, which avoids multiple events while inside.
    const float oldCenterX = oldX + player.size * 0.5F;
    const float newCenterX = player.worldX + player.size * 0.5F;
    for (std::size_t i = 0; i < level.objects.size(); ++i) {
        const LevelObject& object = level.objects[i];
        const float gateX = object.x + object.width * 0.5F;
        const bool crossed = oldCenterX < gateX && newCenterX >= gateX;
        if (!crossed) {
            continue;
        }
        switch (object.kind) {
        case ObjectKind::GravityReverse:
            player.gravityDirection = -player.gravityDirection;
            player.grounded = false;
            player.verticalVelocity = 0.0F;
            player.usedAirJump = false;
            events.gravityChanged = true;
            break;
        case ObjectKind::SpeedBoost:
            player.speedMultiplier = clampSpeed(object.value > 0.0F
                                                    ? object.value
                                                    : player.speedMultiplier * 1.28F);
            break;
        case ObjectKind::SpeedBrake:
            player.speedMultiplier = clampSpeed(object.value > 0.0F
                                                    ? object.value
                                                    : player.speedMultiplier * 0.78F);
            break;
        case ObjectKind::Checkpoint:
            if (practice && static_cast<int>(i) != player.checkpointIndex) {
                player.checkpointIndex = static_cast<int>(i);
                player.checkpointX = object.x + object.width + 12.0F;
                events.checkpointReached = true;
            }
            break;
        case ObjectKind::FinishLine:
            player.complete = true;
            events.completed = true;
            return events;
        default:
            break;
        }
    }

    const float gravityScale = input.jumpHeld &&
                                       player.verticalVelocity * player.gravityDirection < 0.0F
                                   ? 0.74F
                                   : 1.0F;
    player.verticalVelocity += kGravity * static_cast<float>(player.gravityDirection) *
                               gravityScale * dt;
    player.y += player.verticalVelocity * dt;

    if (player.jumpBuffer > 0.0F && (player.grounded || player.coyoteTime > 0.0F)) {
        player.verticalVelocity = -static_cast<float>(player.gravityDirection) * kJumpSpeed;
        player.grounded = false;
        player.coyoteTime = 0.0F;
        player.jumpBuffer = 0.0F;
        player.heldJumpTime = input.jumpHeld ? kRepeatJumpPeriod : 0.0F;
        player.usedAirJump = false;
        events.jumped = true;
    }

    const Rect currentRect = playerRect(player);

    // An air orb is intentionally activated with a fresh press, not by holding
    // jump as the player passes it. This keeps the timing readable.
    if (input.jumpPressed && !player.grounded && !player.usedAirJump) {
        for (const LevelObject& object : level.objects) {
            if (object.kind != ObjectKind::AirJumpOrb) {
                continue;
            }
            const Rect orb = objectRect(object, simulationTime);
            if (sweptRectsOverlap(oldRect, currentRect, orb, orb)) {
                player.verticalVelocity = -static_cast<float>(player.gravityDirection) *
                                          (object.value > 0.0F ? object.value : 715.0F);
                player.jumpBuffer = 0.0F;
                player.usedAirJump = true;
                events.jumped = true;
                break;
            }
        }
    }

    bool landedOnObject = false;
    for (const LevelObject& object : level.objects) {
        const Rect box = objectRect(object, simulationTime + dt);
        switch (object.kind) {
        case ObjectKind::Collectible: {
            const float centerX = object.x + object.width * 0.5F;
            if (oldCenterX < centerX && newCenterX >= centerX &&
                sweptRectsOverlap(oldRect, currentRect, box, box)) {
                ++events.collectibles;
            }
            break;
        }
        case ObjectKind::Spike:
            if (sweptTriangleOverlap(oldRect, currentRect, box)) {
                player.alive = false;
                events.died = true;
                return events;
            }
            break;
        case ObjectKind::Solid:
        case ObjectKind::MovingBlock: {
            const Rect previousBox = objectRect(object, simulationTime);
            if (!sweptRectsOverlap(oldRect, currentRect, previousBox, box)) {
                break;
            }
            const float previousObjectY = previousBox.top;
            const float previousObjectBottom = previousBox.bottom;
            if (player.gravityDirection > 0 && player.verticalVelocity >= 0.0F &&
                oldRect.bottom <= previousObjectY + 2.0F && currentRect.bottom >= box.top) {
                player.y = box.top - player.size;
                player.verticalVelocity = 0.0F;
                player.grounded = true;
                landedOnObject = true;
            } else if (player.gravityDirection < 0 && player.verticalVelocity <= 0.0F &&
                       oldRect.top >= previousObjectBottom - 2.0F &&
                       currentRect.top <= box.bottom) {
                player.y = box.bottom;
                player.verticalVelocity = 0.0F;
                player.grounded = true;
                landedOnObject = true;
            } else {
                player.alive = false;
                events.died = true;
                return events;
            }
            break;
        }
        case ObjectKind::JumpPad:
            if (oldRect.right <= box.left && currentRect.right > box.left &&
                sweptRectsOverlap(oldRect, currentRect, objectRect(object, simulationTime),
                                  box)) {
                player.verticalVelocity = -static_cast<float>(player.gravityDirection) *
                                          (object.value > 0.0F
                                               ? kJumpSpeed * object.value
                                               : 920.0F);
                player.jumpBuffer = 0.0F;
                player.grounded = false;
                player.usedAirJump = false;
                events.jumped = true;
            }
            break;
        case ObjectKind::AirJumpOrb:
            break;
        case ObjectKind::GravityReverse:
        case ObjectKind::SpeedBoost:
        case ObjectKind::SpeedBrake:
        case ObjectKind::Checkpoint:
        case ObjectKind::FinishLine:
            break;
        }
    }

    if (!landedOnObject) {
        player.grounded = false;
    }

    if (player.gravityDirection > 0 && player.y + player.size >= safeFloor &&
        player.verticalVelocity >= 0.0F) {
        player.y = safeFloor - player.size;
        player.verticalVelocity = 0.0F;
        player.grounded = true;
        landedOnObject = true;
    } else if (player.gravityDirection < 0 && player.y <= safeCeiling &&
               player.verticalVelocity <= 0.0F) {
        player.y = safeCeiling;
        player.verticalVelocity = 0.0F;
        player.grounded = true;
        landedOnObject = true;
    }

    if (landedOnObject && input.jumpHeld && player.heldJumpTime <= 0.0F) {
        player.jumpBuffer = std::max(player.jumpBuffer, kJumpBufferSeconds);
    }

    if (player.grounded) {
        const float targetRotation = player.gravityDirection > 0 ? 0.0F : 180.0F;
        float delta = std::remainder(targetRotation - player.rotation, 360.0F);
        player.rotation += std::clamp(delta, -900.0F * dt, 900.0F * dt);
        if (std::fabs(delta) < 1.0F) {
            player.rotation = targetRotation;
        }
    } else {
        player.rotation = std::remainder(player.rotation + 540.0F * dt, 360.0F);
    }

    if (player.worldX >= level.length) {
        player.complete = true;
        events.completed = true;
    }
    return events;
}

} // namespace vectordash
