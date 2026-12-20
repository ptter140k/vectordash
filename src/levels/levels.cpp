#include "vectordash/levels.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string_view>
#include <system_error>
#include <utility>

namespace vectordash {
namespace {

std::string trim(std::string value) {
    constexpr std::string_view whitespace = " \t\r\n";
    const auto first = value.find_first_not_of(whitespace);
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(whitespace);
    return value.substr(first, last - first + 1);
}

std::vector<std::string> split(const std::string& line) {
    std::vector<std::string> result;
    std::stringstream input(line);
    std::string field;
    while (std::getline(input, field, ';')) result.push_back(trim(field));
    if (!line.empty() && line.back() == ';') result.emplace_back();
    return result;
}

bool parseFloat(const std::string& text, float& value) {
    if (text.empty()) return false;
    char* end = nullptr;
    const float parsed = std::strtof(text.c_str(), &end);
    if (end != text.c_str() + text.size() || !std::isfinite(parsed)) return false;
    value = parsed;
    return true;
}

bool parseHex(const std::string& text, Color4& color) {
    std::string_view hex(text);
    if (!hex.empty() && hex.front() == '#') hex.remove_prefix(1);
    if (hex.size() != 6) return false;
    unsigned value{};
    const auto [end, error] = std::from_chars(hex.data(), hex.data() + hex.size(), value, 16);
    if (error != std::errc{} || end != hex.data() + hex.size()) return false;
    color = {static_cast<std::uint8_t>((value >> 16) & 0xff),
             static_cast<std::uint8_t>((value >> 8) & 0xff),
             static_cast<std::uint8_t>(value & 0xff), 255};
    return true;
}

bool parseKind(const std::string& text, ObjectKind& kind) {
    if (text == "solid") kind = ObjectKind::Solid;
    else if (text == "spike") kind = ObjectKind::Spike;
    else if (text == "moving_block") kind = ObjectKind::MovingBlock;
    else if (text == "gravity_reverse") kind = ObjectKind::GravityReverse;
    else if (text == "jump_pad") kind = ObjectKind::JumpPad;
    else if (text == "air_jump_orb") kind = ObjectKind::AirJumpOrb;
    else if (text == "speed_boost") kind = ObjectKind::SpeedBoost;
    else if (text == "speed_brake") kind = ObjectKind::SpeedBrake;
    else if (text == "collectible") kind = ObjectKind::Collectible;
    else if (text == "checkpoint") kind = ObjectKind::Checkpoint;
    else if (text == "finish") kind = ObjectKind::FinishLine;
    else return false;
    return true;
}

bool validateLevel(const LevelData& level, std::string& why) {
    if (level.id.empty() || level.title.empty()) {
        why = "level id and title must not be empty";
        return false;
    }
    if (!std::isfinite(level.bpm) || level.bpm < 40.0F || level.bpm > 300.0F ||
        !std::isfinite(level.length) || level.length < 1000.0F ||
        !std::isfinite(level.scrollSpeed) || level.scrollSpeed < 100.0F ||
        level.scrollSpeed > 800.0F) {
        why = "bpm, length, or speed is outside the supported range";
        return false;
    }
    for (std::size_t i = 0; i < level.objects.size(); ++i) {
        const auto& object = level.objects[i];
        if (!std::isfinite(object.x) || !std::isfinite(object.y) ||
            !std::isfinite(object.width) || !std::isfinite(object.height) ||
            !std::isfinite(object.amplitude) || !std::isfinite(object.phase) ||
            !std::isfinite(object.value) || object.x < 0.0F ||
            object.x > level.length || object.y < -400.0F || object.y > 1120.0F ||
            object.width <= 0.0F || object.width > 3000.0F ||
            object.height <= 0.0F || object.height > 2000.0F) {
            why = "object " + std::to_string(i) + " has invalid coordinates or size";
            return false;
        }
    }
    return true;
}

void add(LevelData& level, ObjectKind kind, float x, float y, float width,
         float height, float amplitude = 0.0F, float phase = 0.0F,
         float value = 0.0F) {
    level.objects.push_back({kind, x, y, width, height, amplitude, phase, value});
}

Theme theme(Color4 top, Color4 bottom, Color4 accent, Color4 alt,
            Color4 highlight, Color4 floor) {
    return {top, bottom, accent, alt, highlight, floor};
}

} // namespace

std::vector<LevelData> LevelRepository::builtIn() {
    std::vector<LevelData> levels;

    LevelData first;
    first.id = "neon_awakening";
    first.title = "Neon Awakening";
    first.subtitle = "Find the pulse";
    first.bpm = 112.0F;
    first.length = 14800.0F;
    first.scrollSpeed = 315.0F;
    first.theme = theme({11, 32, 232, 255}, {90, 26, 203, 255},
                        {50, 232, 255, 255}, {164, 82, 255, 255},
                        {209, 255, 108, 255}, {16, 26, 99, 255});
    for (const float x : {1080, 1740, 2430, 3200, 3930, 4690, 5510, 6280,
                          7110, 7870, 8640, 9420, 10200, 11020, 11840, 12660,
                          13480}) {
        add(first, ObjectKind::Spike, x, 568, 40, 42);
    }
    for (const float x : {2520, 6360, 10320, 12720}) add(first, ObjectKind::Spike, x, 568, 40, 42);
    add(first, ObjectKind::Collectible, 2050, 500, 28, 28);
    add(first, ObjectKind::Collectible, 5000, 470, 28, 28);
    add(first, ObjectKind::Collectible, 8930, 490, 28, 28);
    add(first, ObjectKind::Collectible, 12140, 450, 28, 28);
    add(first, ObjectKind::Checkpoint, 7400, 570, 32, 40);
    add(first, ObjectKind::JumpPad, 10940, 585, 42, 25, 0, 0, 1.15F);
    add(first, ObjectKind::FinishLine, 14700, 110, 30, 500);
    levels.push_back(std::move(first));

    LevelData second;
    second.id = "circuit_breaker";
    second.title = "Circuit Breaker";
    second.subtitle = "Switch lanes, keep time";
    second.bpm = 132.0F;
    second.length = 17600.0F;
    second.scrollSpeed = 335.0F;
    second.theme = theme({209, 13, 206, 255}, {103, 27, 197, 255},
                         {60, 234, 255, 255}, {255, 85, 212, 255},
                         {255, 224, 106, 255}, {37, 13, 103, 255});
    for (const float x : {980, 1570, 2200, 2860, 3570, 4240, 4920, 5570,
                          6250, 6940, 7650, 8360, 9060, 9760, 10420, 11120,
                          11800, 12490, 13200, 13910, 14620, 15330, 16040,
                          16720}) {
        add(second, ObjectKind::Spike, x, 568, 40, 42);
    }
    add(second, ObjectKind::MovingBlock, 3260, 492, 78, 118, 64, 0.4F);
    add(second, ObjectKind::MovingBlock, 8010, 330, 78, 120, 74, 1.8F);
    add(second, ObjectKind::GravityReverse, 5870, 528, 52, 52);
    add(second, ObjectKind::GravityReverse, 7460, 528, 52, 52);
    add(second, ObjectKind::JumpPad, 10520, 585, 42, 25, 0, 0, 1.2F);
    add(second, ObjectKind::SpeedBoost, 10920, 564, 42, 46, 0, 0, 1.13F);
    add(second, ObjectKind::SpeedBrake, 14200, 564, 42, 46, 0, 0, 0.9F);
    add(second, ObjectKind::AirJumpOrb, 12190, 415, 44, 44, 0, 0, 0.95F);
    add(second, ObjectKind::Collectible, 2650, 480, 28, 28);
    add(second, ObjectKind::Collectible, 6740, 390, 28, 28);
    add(second, ObjectKind::Collectible, 12300, 345, 28, 28);
    add(second, ObjectKind::Checkpoint, 9000, 570, 32, 40);
    add(second, ObjectKind::Checkpoint, 13900, 570, 32, 40);
    add(second, ObjectKind::FinishLine, 17500, 110, 30, 500);
    levels.push_back(std::move(second));

    LevelData third;
    third.id = "event_horizon";
    third.title = "Event Horizon";
    third.subtitle = "Bend the beat";
    third.bpm = 148.0F;
    third.length = 19800.0F;
    third.scrollSpeed = 350.0F;
    third.theme = theme({4, 87, 255, 255}, {0, 184, 231, 255},
                        {66, 244, 234, 255}, {92, 124, 255, 255},
                        {213, 255, 114, 255}, {6, 47, 130, 255});
    for (const float x : {930, 1510, 2110, 2710, 3370, 4010, 4690, 5320,
                          5960, 6610, 7260, 7910, 8560, 9210, 9860, 10500,
                          11150, 11800, 12450, 13100, 13750, 14400, 15050,
                          15700, 16350, 17000, 17650, 18300, 18920}) {
        add(third, ObjectKind::Spike, x, 568, 40, 42);
    }
    for (const float x : {2770, 9230, 14440, 17690}) add(third, ObjectKind::Spike, x, 568, 40, 42);
    add(third, ObjectKind::MovingBlock, 3470, 462, 82, 140, 70, 0.2F);
    add(third, ObjectKind::MovingBlock, 6420, 344, 82, 118, 86, 2.3F);
    add(third, ObjectKind::MovingBlock, 11550, 444, 82, 136, 74, 3.8F);
    add(third, ObjectKind::GravityReverse, 5060, 528, 52, 52);
    add(third, ObjectKind::GravityReverse, 7700, 528, 52, 52);
    add(third, ObjectKind::GravityReverse, 10710, 528, 52, 52);
    add(third, ObjectKind::GravityReverse, 13200, 528, 52, 52);
    add(third, ObjectKind::AirJumpOrb, 8790, 405, 44, 44);
    add(third, ObjectKind::AirJumpOrb, 15590, 390, 44, 44);
    add(third, ObjectKind::JumpPad, 9820, 585, 42, 25, 0, 0, 1.22F);
    add(third, ObjectKind::SpeedBoost, 10300, 564, 42, 46, 0, 0, 1.12F);
    add(third, ObjectKind::SpeedBrake, 16500, 564, 42, 46, 0, 0, 0.88F);
    add(third, ObjectKind::Collectible, 2460, 455, 28, 28);
    add(third, ObjectKind::Collectible, 5510, 405, 28, 28);
    add(third, ObjectKind::Collectible, 8930, 370, 28, 28);
    add(third, ObjectKind::Collectible, 12420, 415, 28, 28);
    add(third, ObjectKind::Collectible, 15860, 350, 28, 28);
    add(third, ObjectKind::Checkpoint, 8100, 570, 32, 40);
    add(third, ObjectKind::Checkpoint, 13700, 570, 32, 40);
    add(third, ObjectKind::FinishLine, 19700, 110, 30, 500);
    levels.push_back(std::move(third));
    for (auto& level : levels) {
        std::stable_sort(level.objects.begin(), level.objects.end(),
                         [](const LevelObject& a, const LevelObject& b) { return a.x < b.x; });
    }
    return levels;
}

std::optional<LevelData> LevelRepository::parseText(std::string_view text,
                                                    std::string* error) {
    if (error) error->clear();
    const std::string storage(text);
    std::istringstream input(storage);
    LevelData level;
    bool haveHeader = false;
    std::string line;
    std::size_t lineNumber = 0;
    while (std::getline(input, line)) {
        ++lineNumber;
        line = trim(std::move(line));
        if (line.empty() || line.front() == '#') continue;
        const auto fields = split(line);
        std::string why;
        auto fail = [&](const std::string& message) {
            why = "line " + std::to_string(lineNumber) + ": " + message;
        };
        if (fields[0] == "level") {
            if (haveHeader || fields.size() != 7) {
                fail("expected one level record with 6 values");
            } else {
                level.id = fields[1];
                level.title = fields[2];
                level.subtitle = fields[3];
                if (!parseFloat(fields[4], level.bpm) ||
                    !parseFloat(fields[5], level.length) ||
                    !parseFloat(fields[6], level.scrollSpeed)) {
                    fail("invalid bpm, length, or speed");
                } else {
                    haveHeader = true;
                }
            }
        } else if (fields[0] == "theme") {
            if (fields.size() != 7 ||
                !parseHex(fields[1], level.theme.skyTop) ||
                !parseHex(fields[2], level.theme.skyBottom) ||
                !parseHex(fields[3], level.theme.accent) ||
                !parseHex(fields[4], level.theme.accentAlt) ||
                !parseHex(fields[5], level.theme.highlight) ||
                !parseHex(fields[6], level.theme.floor)) {
                fail("theme must contain six #RRGGBB colors");
            }
        } else if (fields[0] == "object") {
            if (fields.size() != 9) {
                fail("object must contain kind, x, y, width, height, amplitude, phase, and value");
            } else {
                LevelObject object;
                if (!parseKind(fields[1], object.kind) ||
                    !parseFloat(fields[2], object.x) ||
                    !parseFloat(fields[3], object.y) ||
                    !parseFloat(fields[4], object.width) ||
                    !parseFloat(fields[5], object.height) ||
                    !parseFloat(fields[6], object.amplitude) ||
                    !parseFloat(fields[7], object.phase) ||
                    !parseFloat(fields[8], object.value)) {
                    fail("unknown object kind or invalid numeric value");
                } else {
                    level.objects.push_back(object);
                }
            }
        } else {
            fail("unknown record type");
        }
        if (!why.empty()) {
            if (error) *error = std::move(why);
            return std::nullopt;
        }
    }
    if (!haveHeader) {
        if (error) *error = "missing level record";
        return std::nullopt;
    }
    std::string why;
    if (!validateLevel(level, why)) {
        if (error) *error = why;
        return std::nullopt;
    }
    std::stable_sort(level.objects.begin(), level.objects.end(),
                     [](const LevelObject& a, const LevelObject& b) { return a.x < b.x; });
    return level;
}

std::vector<LevelData> LevelRepository::load(const std::filesystem::path& directory,
                                             std::string* error) {
    if (error) error->clear();
    std::vector<LevelData> levels;
    std::vector<std::filesystem::path> files;
    std::error_code ec;
    if (std::filesystem::is_directory(directory, ec)) {
        for (std::filesystem::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec)) {
            if (it->is_regular_file(ec) && it->path().extension() == ".vdl") files.push_back(it->path());
        }
    }
    std::sort(files.begin(), files.end());

    for (const auto& file : files) {
        std::ifstream input(file, std::ios::binary);
        if (!input) {
            if (error) *error += file.filename().string() + ": could not open file\n";
            continue;
        }
        const std::string contents{std::istreambuf_iterator<char>(input),
                                   std::istreambuf_iterator<char>()};
        std::string parseError;
        auto level = parseText(contents, &parseError);
        if (!level) {
            if (error) *error += file.filename().string() + ": " + parseError + "\n";
            continue;
        }
        levels.push_back(std::move(*level));
    }

    if (levels.empty()) return builtIn();
    return levels;
}

} // namespace vectordash
