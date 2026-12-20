#pragma once

#include "vectordash/types.hpp"

namespace vectordash {

void drawWorld(const RenderFrame& frame, int width, int height,
               const GameSettings& settings);
void drawLogo(float centerX, float topY, float scale, float time);

} // namespace vectordash
