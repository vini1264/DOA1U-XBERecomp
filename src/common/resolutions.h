#pragma once
// The resolutions to offer in both menus (F10 and the game's own settings): what this monitor and graphics card list
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "app/app.h"

namespace resolutions {

using Size = std::pair<uint32_t, uint32_t>;  // {0, 0} is the desktop's own mode

// {0, 0} first, then the modes the monitor lists, smallest first. A real mode change (fullscreen) only works with
// those; a window or the borderless output takes any size up to the desktop's, so it also gets the usual 4:3 sizes.
std::vector<Size> Build(app::DisplayMode mode);

// "16:9", "16:10", "21:9" and the like, or "" for an unusual shape
const char* AspectName(uint32_t width, uint32_t height);

}  // namespace resolutions
