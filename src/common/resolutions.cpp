#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cmath>

#include "resolutions.h"

namespace resolutions {

std::vector<Size> Build(app::DisplayMode mode) {
    std::vector<Size> listed;
    HMONITOR monitor = MonitorFromWindow(HWND(app::Window()), MONITOR_DEFAULTTOPRIMARY);
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(monitor, &info)) {
        DEVMODEW dm{};
        dm.dmSize = sizeof(dm);
        for (DWORD i = 0; EnumDisplaySettingsW(info.szDevice, i, &dm); i++)
            if (dm.dmBitsPerPel >= 32 && dm.dmPelsWidth >= 640 && dm.dmPelsHeight >= 480)
                listed.push_back({dm.dmPelsWidth, dm.dmPelsHeight});
    }
    const app::Mode desktop = app::Desktop();
    std::vector<Size> sizes;
    if (mode == app::DisplayMode::Fullscreen) {
        sizes = listed;
    } else {
        for (const Size& s : listed)
            if (s.first <= desktop.width && s.second <= desktop.height) sizes.push_back(s);
        static const Size k43[] = {{640, 480},   {800, 600},   {1024, 768},  {1152, 864}, {1280, 960},
                                   {1400, 1050}, {1600, 1200}, {1920, 1440}, {2048, 1536}};
        for (const Size& s : k43)
            if (s.first <= desktop.width && s.second <= desktop.height) sizes.push_back(s);
    }
    std::sort(sizes.begin(), sizes.end(), [](const Size& a, const Size& b) {
        uint64_t pa = uint64_t(a.first) * a.second, pb = uint64_t(b.first) * b.second;
        return pa != pb ? pa < pb : a.first < b.first;
    });
    sizes.erase(std::unique(sizes.begin(), sizes.end()), sizes.end());
    sizes.erase(std::remove(sizes.begin(), sizes.end(), Size{desktop.width, desktop.height}), sizes.end());  // "desktop" is it
    sizes.insert(sizes.begin(), Size{0, 0});
    return sizes;
}

const char* AspectName(uint32_t width, uint32_t height) {
    if (!width || !height) return "";
    struct Shape {
        float ratio;
        const char* name;
    };
    // 21:9 is a name for 64:27 (2560x1080) and 43:18 (3440x1440) as much as for 21:9 itself
    static const Shape kShapes[] = {{5.0f / 4, "5:4"},    {4.0f / 3, "4:3"},   {3.0f / 2, "3:2"},  {16.0f / 10, "16:10"},
                                    {16.0f / 9, "16:9"},  {64.0f / 27, "21:9"}, {32.0f / 9, "32:9"}};
    const float r = float(width) / float(height);
    for (const Shape& s : kShapes)
        if (std::fabs(r - s.ratio) <= s.ratio * 0.015f) return s.name;
    return "";
}

}  // namespace resolutions
