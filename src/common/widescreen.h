#pragma once
// WIDESCREEN in the settings (widescreen in settings.toml): on a wide screen the game is shown in the window's shape
// (16:10, 16:9, 21:9) and drawn wider (GameInfo::widen), the 3D showing more at the sides and the HUD, menus and text
// keeping their 4:3 shape
namespace widescreen {
extern bool g_on;
}
