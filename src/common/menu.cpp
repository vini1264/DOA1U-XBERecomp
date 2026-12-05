// F10 menu: the runtime's settings, changed while the game runs, and saved to settings.toml as soon as one changes.
// Hooks: GameInfo::message toggles it on F10, GameInfo::ui draws it, GameInfo::pad keeps the game from also
// reacting to the buttons used to move around in the menu.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <imgui.h>
#include <string>
#include <vector>

#include "app/app.h"
#include "audio/audio.h"
#include "core/input.h"
#include "keyboard.h"
#include "menu.h"
#include "resolutions.h"
#include "widescreen.h"

namespace menu {

namespace {

std::atomic<bool> g_open{false};

// the resolution list, built from what the monitor lists when the menu opens and when the display mode changes
std::atomic<bool> g_sizes_stale{true};
std::vector<resolutions::Size> g_sizes;
std::vector<std::string> g_size_names;

void BuildSizes(app::DisplayMode mode) {
    g_sizes = resolutions::Build(mode);
    g_size_names.clear();
    for (const resolutions::Size& size : g_sizes) {
        if (!size.first) {
            g_size_names.push_back("Desktop");
            continue;
        }
        std::string name = std::to_string(size.first) + " x " + std::to_string(size.second);
        const char* aspect = resolutions::AspectName(size.first, size.second);
        if (*aspect) name += std::string(" (") + aspect + ")";
        g_size_names.push_back(std::move(name));
    }
    g_size_names.push_back("Custom (settings file)");
    g_sizes_stale = false;
}

const char* SizeName(void*, int i) { return g_size_names[i].c_str(); }

}  // namespace

bool Message(void*, uint32_t msg, uintptr_t wp, intptr_t lp, intptr_t* result) {
    // F10 comes as a system key: left to Windows it starts the window menu loop, so it is taken here, down and up
    if (wp != VK_F10) return false;
    switch (msg) {
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            if (!(lp & (1 << 30))) {  // bit 30: held down, a repeat
                g_open = !g_open;
                if (g_open) g_sizes_stale = true;  // the window may be on another monitor now
            }
            *result = 0;
            return true;
        case WM_KEYUP:
        case WM_SYSKEYUP:
            *result = 0;
            return true;
    }
    return false;
}

void Pad(int port, input::Pad& pad) {
    if (g_open) {
        const bool connected = pad.connected;
        pad = input::Pad{};
        pad.connected = connected;
        return;
    }
    keyboard::Apply(port, pad);
}

void Ui(double fps) {
    if (!g_open) return;
    app::Settings& s = app::Get();  // UiLock is held by the caller, as for every settings access

    ImGui::SetNextWindowPos(ImVec2(24, 24), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(400, 0), ImGuiCond_FirstUseEver);
    bool open = true;
    if (ImGui::Begin("Dead or Alive 1 Ultimate", &open, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("%.1f FPS", fps);
        ImGui::TextDisabled("F10 closes this menu");
        bool changed = false;  // any setting changed this frame: written to settings.toml at the end

        ImGui::SeparatorText("Display");
        {
            // the render thread swaps to it on its next frame, and puts the old one back if it does not start
            static const char* const kRenderers[] = {"Direct3D 11", "Direct3D 12", "Vulkan"};
            int renderer = std::min(int(s.renderer), 2);
            if (ImGui::Combo("Renderer", &renderer, kRenderers, 3)) {
                s.renderer = app::Renderer(renderer);
                changed = true;
            }
            // on a wide screen (16:10, 16:9, 21:9: the window's shape): the 3D wider and the HUD kept 4:3
            changed |= ImGui::Checkbox("Widescreen", &widescreen::g_on);

            static const char* const kModes[] = {"Fullscreen", "Borderless", "Windowed"};
            int mode = int(s.display_mode);
            if (ImGui::Combo("Display mode", &mode, kModes, 3)) {
                s.display_mode = app::DisplayMode(mode);
                BuildSizes(s.display_mode);
                // a size the new mode does not offer goes back to the desktop's, as in the game's own settings
                if (std::find(g_sizes.begin(), g_sizes.end(), resolutions::Size{s.width, s.height}) == g_sizes.end())
                    s.width = s.height = 0;
                app::ApplyDisplay();
                changed = true;
            }
            if (g_sizes_stale) BuildSizes(s.display_mode);
            const int count = int(g_sizes.size());
            int index = count;  // "Custom": a size set in the settings file that the list does not have
            for (int i = 0; i < count; i++)
                if (s.width == g_sizes[i].first && s.height == g_sizes[i].second) index = i;
            if (ImGui::Combo("Resolution", &index, SizeName, nullptr, count + 1) && index < count) {
                s.width = g_sizes[index].first;
                s.height = g_sizes[index].second;
                app::ApplyDisplay();
                changed = true;
            }
            changed |= ImGui::Checkbox("VSync", &s.vsync);

            static const char* const kCaps[] = {"60", "Monitor refresh rate", "Unlimited", "Custom (settings file)"};
            int cap = s.fps_cap == 60 ? 0 : s.fps_cap == app::kFpsCapRefresh ? 1 : s.fps_cap == 0 ? 2 : 3;
            if (ImGui::Combo("Frame rate limit", &cap, kCaps, 4) && cap < 3) {
                s.fps_cap = cap == 0 ? 60 : cap == 1 ? app::kFpsCapRefresh : 0;
                changed = true;
            }

            int percent = int(s.render_percent);
            if (ImGui::SliderInt("Render resolution", &percent, 25, 400, "%d%%")) s.render_percent = uint32_t(percent);
            // a slider changes on every frame it is dragged: saved once, when it is let go
            changed |= ImGui::IsItemDeactivatedAfterEdit();

            static const uint32_t kAniso[] = {0, 2, 4, 8, 16};
            static const char* const kAnisoNames[] = {"As the game asks", "2x", "4x", "8x", "16x"};
            int aniso = 0;
            for (int i = 0; i < 5; i++)
                if (s.aniso == kAniso[i]) aniso = i;
            if (ImGui::Combo("Anisotropic filtering", &aniso, kAnisoNames, 5)) {
                s.aniso = kAniso[aniso];
                changed = true;
            }
        }

        ImGui::SeparatorText("Audio");
        {
            static const char* const kOutputs[] = {"Automatic", "Stereo", "Surround", "Mono"};
            int output = int(s.audio_output);
            if (output < 0 || output > 3) output = 0;
            if (ImGui::Combo("Output", &output, kOutputs, 4)) {
                s.audio_output = uint32_t(output);
                audio::SetOutputMode(s.audio_output);
                changed = true;
            }
        }

        ImGui::SeparatorText("Textures");
        {
            changed |= ImGui::Checkbox("Custom textures (textures\\replacement)", &s.custom_textures);
            changed |= ImGui::Checkbox("Dump textures (textures\\dumps)", &s.dump_textures);
            static const char* const kFormats[] = {"PNG", "DDS"};
            int format = s.texture_dump_format ? 1 : 0;
            if (ImGui::Combo("Dump format", &format, kFormats, 2)) {
                s.texture_dump_format = uint32_t(format);
                changed = true;
            }
        }

        ImGui::Separator();
        static double saved_at = -10.0;
        if (changed) {
            app::Save();
            saved_at = ImGui::GetTime();
        }
        if (ImGui::Button("Close")) open = false;
        ImGui::SameLine();
        // the same as the window's close button: the runtime shuts the game down
        if (ImGui::Button("Quit game")) PostMessageW(HWND(app::Window()), WM_CLOSE, 0, 0);
        if (ImGui::GetTime() - saved_at < 2.0) {
            ImGui::SameLine();
            ImGui::TextDisabled("saved");
        }
    }
    ImGui::End();
    if (!open) g_open = false;
}

}  // namespace menu
