#include "vectordash/levels.hpp"
#include "vectordash/physics.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {

int failures = 0;
int checks = 0;

void check(bool condition, const char* description) {
    ++checks;
    if (!condition) {
        ++failures;
        std::cerr << "FAIL: " << description << '\n';
    }
}

bool near(float a, float b, float epsilon = 0.02F) {
    return std::abs(a - b) <= epsilon;
}

vectordash::LevelData emptyLevel() {
    vectordash::LevelData level;
    level.id = "test";
    level.title = "Test Level";
    level.length = 10000.0F;
    level.scrollSpeed = 0.0F;
    return level;
}

void testResetAndJump() {
    using namespace vectordash;
    constexpr float floorY = 610.0F;
    auto level = emptyLevel();
    PlayerState player;
    PlayerPhysics::reset(player, 150.0F, floorY);
    const float groundY = player.y;

    check(player.alive, "reset leaves the player alive");
    check(player.grounded, "reset places the player on the floor");
    check(player.gravityDirection == 1, "reset restores downward gravity");
    check(near(player.worldX, 150.0F), "reset sets the requested world position");
    check(near(player.y + player.size, floorY), "reset aligns the player with the floor");

    bool sawJump = false;
    float highestPoint = player.y;
    for (int tick = 0; tick < 720; ++tick) {
        InputFrame input;
        input.jumpPressed = tick == 0;
        input.jumpHeld = tick < 10;
        const auto events = PlayerPhysics::step(player, level, input, floorY,
                                                110.0F, 1.0F / 240.0F,
                                                static_cast<float>(tick) / 240.0F,
                                                false);
        sawJump = sawJump || events.jumped;
        highestPoint = std::min(highestPoint, player.y);
        if (tick > 0 && player.grounded) break;
    }
    check(sawJump, "a buffered jump emits a jump event");
    check(highestPoint < groundY - 30.0F, "jump rises above the starting floor position");
    check(player.grounded, "a normal jump returns to the floor");
    check(near(player.y + player.size, floorY, 1.0F), "landed player remains aligned with the floor");
}

void testDeterminism() {
    using namespace vectordash;
    constexpr float floorY = 610.0F;
    auto level = emptyLevel();
    PlayerState a;
    PlayerState b;
    PlayerPhysics::reset(a, 150.0F, floorY);
    PlayerPhysics::reset(b, 150.0F, floorY);

    for (int tick = 0; tick < 360; ++tick) {
        InputFrame input;
        input.jumpPressed = (tick == 18 || tick == 190);
        input.jumpHeld = input.jumpPressed || (tick > 18 && tick < 25) ||
                         (tick > 190 && tick < 196);
        const float time = static_cast<float>(tick) / 240.0F;
        (void)PlayerPhysics::step(a, level, input, floorY, 110.0F,
                                  1.0F / 240.0F, time, false);
        (void)PlayerPhysics::step(b, level, input, floorY, 110.0F,
                                  1.0F / 240.0F, time, false);
        check(near(a.worldX, b.worldX, 0.0001F) &&
              near(a.y, b.y, 0.0001F) &&
              near(a.verticalVelocity, b.verticalVelocity, 0.0001F) &&
              a.gravityDirection == b.gravityDirection &&
              a.grounded == b.grounded && a.alive == b.alive,
              "identical fixed-step input produces identical player state");
    }
}

void testSpikeAndGravityTrigger() {
    using namespace vectordash;
    constexpr float floorY = 610.0F;
    auto spikeLevel = emptyLevel();
    spikeLevel.objects.push_back({ObjectKind::Spike, 0.0F, 540.0F,
                                  900.0F, 80.0F, 0.0F, 0.0F, 0.0F});
    PlayerState runner;
    PlayerPhysics::reset(runner, 150.0F, floorY);
    const auto spikeEvents = PlayerPhysics::step(runner, spikeLevel, {}, floorY,
                                                 110.0F, 1.0F / 240.0F,
                                                 0.0F, false);
    check(spikeEvents.died && !runner.alive,
          "overlapping a floor spike kills the player");

    auto gravityLevel = emptyLevel();
    gravityLevel.scrollSpeed = 240.0F;
    gravityLevel.objects.push_back({ObjectKind::GravityReverse, 340.0F, 0.0F,
                                    40.0F, 720.0F, 0.0F, 0.0F, 0.0F});
    PlayerState reversed;
    PlayerPhysics::reset(reversed, 150.0F, floorY);
    bool sawGravityChange = false;
    for (int tick = 0; tick < 300 && !sawGravityChange; ++tick) {
        const auto gravityEvents = PlayerPhysics::step(
            reversed, gravityLevel, {}, floorY, 110.0F,
            1.0F / 240.0F, static_cast<float>(tick) / 240.0F, false);
        sawGravityChange = gravityEvents.gravityChanged;
    }
    check(sawGravityChange && reversed.gravityDirection == -1,
          "gravity trigger reverses gravity and reports the event");
}

void testBufferedInputRestartPadAndOrb() {
    using namespace vectordash;
    constexpr float floorY = 610.0F;
    auto level = emptyLevel();
    level.scrollSpeed = 240.0F;
    PlayerState buffered;
    PlayerPhysics::reset(buffered, 150.0F, floorY);
    InputFrame firstPress;
    firstPress.jumpPressed = true;
    firstPress.jumpHeld = true;
    const auto firstJump = PlayerPhysics::step(buffered, level, firstPress,
                                               floorY, 110.0F, 1.0F / 240.0F,
                                               0.0F, false);
    check(firstJump.jumped && !buffered.grounded, "initial jump leaves the floor");
    bool bufferedSecondJump = false;
    for (int tick = 1; tick < 240; ++tick) {
        InputFrame input;
        input.jumpPressed = tick == 163;
        const auto events = PlayerPhysics::step(
            buffered, level, input, floorY, 110.0F, 1.0F / 240.0F,
            static_cast<float>(tick) / 240.0F, false);
        bufferedSecondJump = bufferedSecondJump || (tick > 163 && events.jumped);
        if (bufferedSecondJump) break;
    }
    check(bufferedSecondJump,
          "airborne press near landing is buffered into a second jump");

    buffered.worldX = 900.0F;
    buffered.verticalVelocity = -200.0F;
    buffered.grounded = false;
    InputFrame restart;
    restart.restartPressed = true;
    (void)PlayerPhysics::step(buffered, level, restart, floorY, 110.0F,
                              1.0F / 240.0F, 1.0F, false);
    check(buffered.alive && buffered.grounded && near(buffered.worldX, 150.0F) &&
          near(buffered.y + buffered.size, floorY) && near(buffered.verticalVelocity, 0.0F),
          "restart input restores a clean player state");

    auto padLevel = emptyLevel();
    padLevel.scrollSpeed = 240.0F;
    padLevel.objects.push_back({ObjectKind::JumpPad, 50.0F, 585.0F,
                                42.0F, 25.0F, 0.0F, 0.0F, 1.22F});
    PlayerState padRunner;
    PlayerPhysics::reset(padRunner, 0.0F, floorY);
    bool padTriggered = false;
    for (int tick = 0; tick < 100 && !padTriggered; ++tick) {
        const auto events = PlayerPhysics::step(
            padRunner, padLevel, {}, floorY, 110.0F, 1.0F / 240.0F,
            static_cast<float>(tick) / 240.0F, false);
        padTriggered = events.jumped && !padRunner.grounded;
        if (padTriggered) {
            check(padRunner.verticalVelocity < 0.0F,
                  "jump-pad contact launches the player upward");
        }
    }
    check(padTriggered, "jump pad triggers on player-box contact");

    auto orbLevel = emptyLevel();
    orbLevel.scrollSpeed = 60.0F;
    orbLevel.objects.push_back({ObjectKind::AirJumpOrb, 150.0F, 515.0F,
                                44.0F, 44.0F, 0.0F, 0.0F, 715.0F});
    PlayerState orbRunner;
    PlayerPhysics::reset(orbRunner, 150.0F, floorY);
    bool orbTriggered = false;
    for (int tick = 0; tick < 30 && !orbTriggered; ++tick) {
        InputFrame input;
        input.jumpPressed = tick == 0 || tick == 15;
        const auto events = PlayerPhysics::step(
            orbRunner, orbLevel, input, floorY, 110.0F, 1.0F / 240.0F,
            static_cast<float>(tick) / 240.0F, false);
        if (tick == 15) {
            orbTriggered = events.jumped && orbRunner.usedAirJump;
            check(orbRunner.verticalVelocity < 0.0F,
                  "air-jump orb gives a fresh upward impulse");
        }
    }
    check(orbTriggered, "fresh airborne press activates an overlapping air orb");
}

void testSweptCollisionBoundaries() {
    using namespace vectordash;
    constexpr float floorY = 610.0F;
    constexpr float dt = 1.0F / 60.0F;

    auto diagonalMiss = emptyLevel();
    diagonalMiss.scrollSpeed = 1200.0F;
    diagonalMiss.objects.push_back({ObjectKind::Spike, 45.0F, 518.0F,
                                    40.0F, 40.0F, 0.0F, 0.0F, 0.0F});
    PlayerState skimmer;
    PlayerPhysics::reset(skimmer, 0.0F, floorY);
    skimmer.y = 500.0F;
    skimmer.verticalVelocity = -1200.0F;
    skimmer.grounded = false;
    const auto miss = PlayerPhysics::step(skimmer, diagonalMiss, {}, floorY,
                                          110.0F, dt, 0.0F, false);
    check(!miss.died && skimmer.alive,
          "diagonal AABB-only spike near miss does not report a collision");

    auto sweptHit = emptyLevel();
    sweptHit.scrollSpeed = 6000.0F;
    sweptHit.objects.push_back({ObjectKind::Spike, 45.0F, 500.0F,
                                40.0F, 40.0F, 0.0F, 0.0F, 0.0F});
    PlayerState fastRunner;
    PlayerPhysics::reset(fastRunner, 0.0F, floorY);
    fastRunner.y = 500.0F;
    fastRunner.grounded = false;
    const auto spikeHit = PlayerPhysics::step(fastRunner, sweptHit, {}, floorY,
                                              110.0F, dt, 0.0F, false);
    check(spikeHit.died && !fastRunner.alive,
          "large-step swept path detects a spike crossed between endpoints");

    auto movingBlockHit = emptyLevel();
    movingBlockHit.scrollSpeed = 6000.0F;
    movingBlockHit.objects.push_back({ObjectKind::MovingBlock, 45.0F, 520.0F,
                                      40.0F, 40.0F, 8.0F, 0.2F, 3.8F});
    PlayerState blockRunner;
    PlayerPhysics::reset(blockRunner, 0.0F, floorY);
    blockRunner.y = 500.0F;
    blockRunner.grounded = false;
    const auto blockHit = PlayerPhysics::step(blockRunner, movingBlockHit, {}, floorY,
                                              110.0F, dt, 0.0F, false);
    check(blockHit.died && !blockRunner.alive,
          "swept relative motion still detects a moving-block side impact");
}

void testResetAfterDeathAndLevels() {
    using namespace vectordash;
    constexpr float floorY = 610.0F;
    auto level = emptyLevel();
    level.objects.push_back({ObjectKind::Spike, 0.0F, 540.0F,
                             900.0F, 80.0F, 0.0F, 0.0F, 0.0F});
    PlayerState player;
    PlayerPhysics::reset(player, 150.0F, floorY);
    (void)PlayerPhysics::step(player, level, {}, floorY, 110.0F,
                              1.0F / 240.0F, 0.0F, false);
    check(!player.alive, "death fixture reaches a dead state");
    PlayerPhysics::reset(player, 150.0F, floorY);
    check(player.alive && player.grounded && !player.complete,
          "reset after death clears terminal state");

    const auto builtIn = LevelRepository::builtIn();
    check(builtIn.size() >= 3, "built-in content contains three original levels");
    for (const auto& entry : builtIn) {
        check(!entry.id.empty() && !entry.title.empty(), "built-in level has an id and title");
        check(entry.length > 500.0F && entry.scrollSpeed > 0.0F && entry.bpm > 0.0F,
              "built-in level has valid timing and dimensions");
        check(!entry.objects.empty(), "built-in level contains gameplay objects");
        bool hasFinish = false;
        for (const auto& object : entry.objects) {
            check(std::isfinite(object.x) && std::isfinite(object.y) &&
                  std::isfinite(object.width) && std::isfinite(object.height),
                  "level object geometry is finite");
            hasFinish = hasFinish || object.kind == ObjectKind::FinishLine;
        }
        check(hasFinish, "built-in level has a finish marker");
    }

    std::string loadError;
    const auto loaded = LevelRepository::load("assets/levels", &loadError);
    check(loaded.size() >= 3, "data-driven level files load from assets/levels");
    if (loaded.size() < 3) {
        std::cerr << "Level loader detail: " << loadError << '\n';
    }
}

struct ReplayOutcome {
    bool completed{};
    bool died{};
    float worldX{};
    int ticks{};
    int jumpEvents{};
    int gravityChanges{};
    int nonInputJumpEvents{};
    int airJumpActivations{};
    float speedMultiplier{1.0F};
    float nearestSpikeX{std::numeric_limits<float>::quiet_NaN()};
    std::vector<int> scheduledTicks;
};

ReplayOutcome recordNeonReplay(const vectordash::LevelData& level) {
    using namespace vectordash;
    constexpr float floorY = 610.0F;
    constexpr float step = 1.0F / 240.0F;
    PlayerState player;
    PlayerPhysics::reset(player, 150.0F, floorY);
    std::vector<vectordash::LevelObject> spikes;
    for (const auto& object : level.objects) {
        if (object.kind == vectordash::ObjectKind::Spike) spikes.push_back(object);
    }
    std::sort(spikes.begin(), spikes.end(), [](const auto& a, const auto& b) {
        return a.x < b.x;
    });
    ReplayOutcome result;
    std::size_t nextSpike = 0;
    bool previousAirJump = false;

    for (int tick = 0; tick < 100000; ++tick) {
        while (nextSpike < spikes.size() &&
               spikes[nextSpike].x + spikes[nextSpike].width <= player.worldX) {
            ++nextSpike;
        }
        InputFrame input;
        // Deterministic one-button policy: once grounded, tap when the next
        // spike is within 60 world px of the player's left edge. The tap is
        // recorded as a tick-indexed tape and replayed verbatim below.
        if (player.grounded && nextSpike < spikes.size() &&
            spikes[nextSpike].x - player.worldX <= 60.0F) {
            input.jumpPressed = true;
            input.jumpHeld = true;
            result.scheduledTicks.push_back(tick);
        }
        const auto events = PlayerPhysics::step(player, level, input, floorY,
                                                110.0F, step,
                                                static_cast<float>(tick) * step,
                                                false);
        if (events.jumped) ++result.jumpEvents;
        if (events.gravityChanged) ++result.gravityChanges;
        if (events.jumped && !input.jumpPressed) ++result.nonInputJumpEvents;
        if (player.usedAirJump && !previousAirJump) ++result.airJumpActivations;
        previousAirJump = player.usedAirJump;
        result.speedMultiplier = player.speedMultiplier;
        result.ticks = tick + 1;
        result.worldX = player.worldX;
        if (events.died) {
            result.died = true;
            float closestDistance = std::numeric_limits<float>::max();
            for (const auto& object : level.objects) {
                if (object.kind != ObjectKind::Spike) continue;
                const float distance = std::fabs(object.x - player.worldX);
                if (distance < closestDistance) {
                    closestDistance = distance;
                    result.nearestSpikeX = object.x;
                }
            }
            return result;
        }
        if (events.completed) {
            result.completed = true;
            return result;
        }
    }
    return result;
}

ReplayOutcome replayLevel(const vectordash::LevelData& level,
                          const std::vector<int>& jumpTicks) {
    using namespace vectordash;
    constexpr float floorY = 610.0F;
    constexpr float step = 1.0F / 240.0F;
    PlayerState player;
    PlayerPhysics::reset(player, 150.0F, floorY);
    std::size_t nextJump = 0;
    ReplayOutcome result;
    bool previousAirJump = false;

    for (int tick = 0; tick < 100000; ++tick) {
        InputFrame input;
        if (nextJump < jumpTicks.size() && tick == jumpTicks[nextJump]) {
            input.jumpPressed = true;
            input.jumpHeld = true;
            result.scheduledTicks.push_back(tick);
            ++nextJump;
        }
        const auto events = PlayerPhysics::step(player, level, input, floorY,
                                                110.0F, step,
                                                static_cast<float>(tick) * step,
                                                false);
        if (events.jumped) ++result.jumpEvents;
        if (events.gravityChanged) ++result.gravityChanges;
        if (events.jumped && !input.jumpPressed) ++result.nonInputJumpEvents;
        if (player.usedAirJump && !previousAirJump) ++result.airJumpActivations;
        previousAirJump = player.usedAirJump;
        result.speedMultiplier = player.speedMultiplier;
        result.ticks = tick + 1;
        result.worldX = player.worldX;
        if (events.died) {
            result.died = true;
            float closestDistance = std::numeric_limits<float>::max();
            for (const auto& object : level.objects) {
                if (object.kind != ObjectKind::Spike) continue;
                const float distance = std::fabs(object.x - player.worldX);
                if (distance < closestDistance) {
                    closestDistance = distance;
                    result.nearestSpikeX = object.x;
                }
            }
            return result;
        }
        if (events.completed) {
            result.completed = true;
            return result;
        }
    }
    return result;
}

void testNeonAwakeningReplay() {
    using namespace vectordash;
    std::string loadError;
    const auto levels = LevelRepository::load("assets/levels", &loadError);
    const auto found = std::find_if(levels.begin(), levels.end(), [](const auto& level) {
        return level.id == "neon_awakening";
    });
    check(found != levels.end(), "Neon Awakening real level file loads for replay");
    if (found == levels.end()) {
        std::cerr << "Neon Awakening replay load detail: " << loadError << '\n';
        return;
    }

    const auto first = recordNeonReplay(*found);
    const auto second = replayLevel(*found, first.scheduledTicks);
    if (!first.completed) {
        std::cerr << "Neon Awakening replay failed at tick " << first.ticks
                  << ", x=" << first.worldX << ", nearest spike x="
                  << first.nearestSpikeX << ", time="
                  << static_cast<double>(first.ticks) / 240.0
                  << "s, died=" << first.died << '\n';
    }
    check(first.completed && !first.died,
          "recorded jump policy reaches Neon Awakening finish");
    check(second.completed && first.ticks == second.ticks &&
          near(first.worldX, second.worldX, 0.0001F) &&
          first.jumpEvents == second.jumpEvents &&
          first.scheduledTicks == second.scheduledTicks,
          "Neon Awakening replay is deterministic across repeated runs");
    if (first.completed) {
        std::cout << "Neon Awakening deterministic replay: "
                  << first.scheduledTicks.size() << " jump presses, "
                  << first.ticks << " ticks, finish x=" << first.worldX
                  << ", time=" << static_cast<double>(first.ticks) / 240.0
                  << " s. Tick schedule:";
        for (const int scheduled : first.scheduledTicks) {
            std::cout << ' ' << scheduled;
        }
        std::cout << '\n';
    }
}

void testCircuitBreakerReplay() {
    using namespace vectordash;
    std::string loadError;
    const auto levels = LevelRepository::load("assets/levels", &loadError);
    const auto found = std::find_if(levels.begin(), levels.end(), [](const auto& level) {
        return level.id == "circuit_breaker";
    });
    check(found != levels.end(), "Circuit Breaker real level file loads for replay");
    if (found == levels.end()) {
        std::cerr << "Circuit Breaker replay load detail: " << loadError << '\n';
        return;
    }

    // This route takes normal one-tick jumps for floor hazards. At the second
    // gravity gate, a coyote-window jump on the crossing tick clears the spike
    // just beyond the gate while gravity changes back toward the floor.
    const std::vector<int> schedule{
        552, 975, 1426, 1899, 2408, 2888, 3375, 3840,
        5241, 5839, 6341, 6842, 7315, 7806, 8237, 8674,
        9124, 9575, 10083, 10648, 11213, 11755
    };
    const auto first = replayLevel(*found, schedule);
    const auto second = replayLevel(*found, schedule);
    if (!first.completed) {
        std::cerr << "Circuit Breaker replay failed at tick " << first.ticks
                  << ", x=" << first.worldX << ", died=" << first.died << '\n';
    }
    check(first.completed && !first.died,
          "recorded jump tape reaches the Circuit Breaker finish");
    check(second.completed && first.ticks == second.ticks &&
          near(first.worldX, second.worldX, 0.0001F) &&
          first.jumpEvents == second.jumpEvents && first.jumpEvents == 22,
          "Circuit Breaker replay is deterministic across repeated runs");
    check(first.gravityChanges == 2,
          "Circuit Breaker replay crosses both gravity gates");
    check(near(first.speedMultiplier, 0.9F),
          "Circuit Breaker replay crosses the final speed brake");
    if (first.completed) {
        std::cout << "Circuit Breaker deterministic replay: "
                  << schedule.size() << " jump presses, " << first.ticks
                  << " ticks, finish x=" << first.worldX
                  << ", time=" << static_cast<double>(first.ticks) / 240.0
                  << " s.\n";
    }
}

void testEventHorizonReplay() {
    using namespace vectordash;
    std::string loadError;
    const auto levels = LevelRepository::load("assets/levels", &loadError);
    const auto found = std::find_if(levels.begin(), levels.end(), [](const auto& level) {
        return level.id == "event_horizon";
    });
    check(found != levels.end(), "Event Horizon real level file loads for replay");
    if (found == levels.end()) {
        std::cerr << "Event Horizon replay load detail: " << loadError << '\n';
        return;
    }

    // Recorded against the 240 Hz simulation. Two taps clear the opening
    // double spike and a coyote-window tap crosses the upper gravity gate.
    const std::vector<int> schedule{
        494, 892, 1303, 1715, 2062, 2606, 3073, 5181, 5726, 6172, 6618,
        7046, 9036, 9434, 9831, 10229, 10627, 11098, 11605, 12111, 12594
    };
    const auto first = replayLevel(*found, schedule);
    const auto second = replayLevel(*found, schedule);
    if (!first.completed) {
        std::cerr << "Event Horizon replay failed at tick " << first.ticks
                  << ", x=" << first.worldX << ", nearest spike x="
                  << first.nearestSpikeX << ", time="
                  << static_cast<double>(first.ticks) / 240.0
                  << "s, died=" << first.died << '\n';
    }
    check(first.completed && !first.died,
          "recorded jump tape reaches the Event Horizon finish");
    check(second.completed && first.ticks == second.ticks &&
          near(first.worldX, second.worldX, 0.0001F) &&
          first.jumpEvents == second.jumpEvents &&
          first.gravityChanges == second.gravityChanges &&
          first.gravityChanges == 4,
          "Event Horizon replay is deterministic through four gravity gates");
    check(first.nonInputJumpEvents > 0,
          "Event Horizon replay activates its jump pad");
    check(first.scheduledTicks == schedule && schedule.size() == 21,
          "Event Horizon replay tape uses the validated 21 jump presses");
    if (first.completed) {
        std::cout << "Event Horizon deterministic replay: "
                  << schedule.size() << " jump presses, " << first.ticks
                  << " ticks, finish x=" << first.worldX
                  << ", gravity changes=" << first.gravityChanges
                  << ", air-orb activations=" << first.airJumpActivations
                  << ", non-input jump events=" << first.nonInputJumpEvents
                  << ", time=" << static_cast<double>(first.ticks) / 240.0
                  << " s. Tick schedule:";
        for (const int scheduled : schedule) std::cout << ' ' << scheduled;
        std::cout << '\n';
    }
}

void testLoadedMatchesFallback() {
    using namespace vectordash;
    std::string loadError;
    const auto loaded = LevelRepository::load("assets/levels", &loadError);
    const auto fallback = LevelRepository::builtIn();
    check(loaded.size() == fallback.size(),
          "loaded level count matches built-in fallback count");
    for (const auto& fileLevel : loaded) {
        const auto built = std::find_if(fallback.begin(), fallback.end(),
            [&fileLevel](const auto& level) { return level.id == fileLevel.id; });
        check(built != fallback.end(), "loaded level has a built-in fallback entry");
        if (built == fallback.end()) continue;
        check(fileLevel.title == built->title && fileLevel.subtitle == built->subtitle &&
              near(fileLevel.bpm, built->bpm) && near(fileLevel.length, built->length) &&
              near(fileLevel.scrollSpeed, built->scrollSpeed),
              "file and fallback level metadata agree");
        check(fileLevel.objects.size() == built->objects.size(),
              "file and fallback level object counts agree");
        const std::size_t count = std::min(fileLevel.objects.size(), built->objects.size());
        for (std::size_t i = 0; i < count; ++i) {
            const auto& fileObject = fileLevel.objects[i];
            const auto& builtObject = built->objects[i];
            check(fileObject.kind == builtObject.kind && near(fileObject.x, builtObject.x) &&
                  near(fileObject.y, builtObject.y) &&
                  near(fileObject.width, builtObject.width) &&
                  near(fileObject.height, builtObject.height) &&
                  near(fileObject.amplitude, builtObject.amplitude) &&
                  near(fileObject.phase, builtObject.phase) &&
                  near(fileObject.value, builtObject.value),
                  "file and fallback level objects agree");
        }
    }
}

} // namespace

int main() {
    testResetAndJump();
    testDeterminism();
    testSpikeAndGravityTrigger();
    testBufferedInputRestartPadAndOrb();
    testSweptCollisionBoundaries();
    testResetAfterDeathAndLevels();
    testNeonAwakeningReplay();
    testCircuitBreakerReplay();
    testEventHorizonReplay();
    testLoadedMatchesFallback();
    if (failures != 0) {
        std::cerr << failures << " of " << checks << " checks failed\n";
        return EXIT_FAILURE;
    }
    std::cout << "Vector Dash gameplay QA passed (" << checks << " checks).\n";
    return EXIT_SUCCESS;
}
