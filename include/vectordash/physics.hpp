#pragma once

#include "vectordash/types.hpp"

namespace vectordash {

struct PhysicsEvents {
    bool jumped{};
    bool died{};
    bool completed{};
    bool gravityChanged{};
    bool checkpointReached{};
    int collectibles{};
};

class PlayerPhysics {
public:
    static void reset(PlayerState& player, float spawnX, float floorY,
                      int checkpointIndex = -1) noexcept;
    static PhysicsEvents step(PlayerState& player, const LevelData& level,
                              const InputFrame& input, float floorY,
                              float ceilingY, float deltaTime,
                              float simulationTime, bool practice) noexcept;
};

} // namespace vectordash
