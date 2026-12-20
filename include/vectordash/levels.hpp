#pragma once

#include "vectordash/types.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace vectordash {

class LevelRepository {
public:
    static std::optional<LevelData> parseText(std::string_view text,
                                              std::string* error = nullptr);
    static std::vector<LevelData> load(const std::filesystem::path& directory,
                                       std::string* error = nullptr);
    static std::vector<LevelData> builtIn();
};

} // namespace vectordash
