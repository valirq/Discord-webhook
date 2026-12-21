#pragma once

#include "../Imgui/imgui.h"
#include <unordered_map>
#include <cmath>
#include <algorithm>

// Visual theme
namespace WSUI
{
    enum ButtonVariant { ButtonNeutral = 0, ButtonPrimary = 1, ButtonDanger = 2 };
    enum SceneTheme { SceneWinter = 0, SceneStorm = 1 };
    enum WindowControlKind { WindowMinimize = 0, WindowMaximize = 1, WindowRestore = 2, WindowClose = 3 };

    inline float Clamp01(float v)
    {
        return (std::max)(0.0f, (std::min)(1.0f, v));
    }

    inline int ApplyUiAlpha(int a)
    {
        const float alpha = ImGui::GetStyle().Alpha;
        return static_cast<int>((std::max)(0.0f, (std::min)(255.0f, a * alpha)) + 0.5f);
    }

    inline ImU32 ColorU32(int r, int g, int b, int a = 255)
    {
        return IM_COL32(r, g, b, ApplyUiAlpha(a));
    }

    inline ImVec4 LerpColor(const ImVec4& a, const ImVec4& b, float t)
    {
        t = Clamp01(t);
        return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t,
            a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
    }

    inline SceneTheme& ActiveScene()
    {
        static SceneTheme scene = SceneWinter;
        return scene;
    }

    inline float& SceneBlendState()
    {
        static float blend = 0.0f;
        return blend;
    }

    inline float UpdateSceneBlend()
    {
        float& blend = SceneBlendState();
        const float target = ActiveScene() == SceneStorm ? 1.0f : 0.0f;
        const float dt = (std::min)(ImGui::GetIO().DeltaTime, 0.05f);
        blend += (target - blend) * (1.0f - std::exp(-4.8f * dt));
        if (std::fabs(target - blend) < 0.001f)
            blend = target;
        return Clamp01(blend);
    }

    inline float CurrentSceneBlend() { return SceneBlendState(); }

    inline ImVec4 AccentColor()
    {
        return LerpColor(ImVec4(0.35f, 0.72f, 0.96f, 1.0f),
            ImVec4(0.48f, 0.60f, 0.92f, 1.0f), CurrentSceneBlend());
    }

    inline void ApplyScenePalette();

    inline void ApplyTheme()
    {
        ImGuiStyle& s = ImGui::GetStyle();
        s.WindowRounding = 0.0f;
        s.ChildRounding = 13.0f;
        s.FrameRounding = 9.0f;
        s.PopupRounding = 10.0f;
        s.ScrollbarRounding = 8.0f;
        s.GrabRounding = 8.0f;
        s.TabRounding = 8.0f;
        s.WindowPadding = ImVec2(13.0f, 11.0f);
        s.FramePadding = ImVec2(9.0f, 6.0f);
        s.ItemSpacing = ImVec2(7.0f, 6.0f);
        s.ItemInnerSpacing = ImVec2(6.0f, 4.0f);
        s.IndentSpacing = 14.0f;
        s.ScrollbarSize = 9.0f;
        s.WindowBorderSize = 0.0f;
        s.ChildBorderSize = 1.0f;
        s.FrameBorderSize = 0.0f;
        s.PopupBorderSize = 1.0f;
        s.WindowTitleAlign = ImVec2(0.5f, 0.5f);
        s.ColorButtonPosition = ImGuiDir_Right;
        ApplyScenePalette();
    }

    // Theme colors
    inline void ApplyScenePalette()
    {
        ImGuiStyle& s = ImGui::GetStyle();
        ImVec4* c = s.Colors;
        const float k = CurrentSceneBlend();

        const ImVec4 winterText(0.92f, 0.95f, 1.00f, 1.0f);
        const ImVec4 stormText(0.93f, 0.95f, 0.99f, 1.0f);
        const ImVec4 winterMuted(0.52f, 0.61f, 0.72f, 1.0f);
        const ImVec4 stormMuted(0.57f, 0.63f, 0.72f, 1.0f);

        const ImVec4 winterChild(0.062f, 0.080f, 0.116f, 0.985f);
        const ImVec4 stormChild(0.073f, 0.094f, 0.135f, 0.985f);
        const ImVec4 winterFrame(0.046f, 0.063f, 0.095f, 0.995f);
        const ImVec4 stormFrame(0.059f, 0.079f, 0.116f, 0.99f);
        const ImVec4 winterHover(0.078f, 0.119f, 0.178f, 1.0f);
        const ImVec4 stormHover(0.100f, 0.139f, 0.198f, 1.0f);
        const ImVec4 winterActive(0.096f, 0.143f, 0.205f, 1.0f);
        const ImVec4 stormActive(0.135f, 0.177f, 0.245f, 1.0f);
        const ImVec4 winterBorder(0.39f, 0.53f, 0.72f, 0.22f);
        const ImVec4 stormBorder(0.43f, 0.53f, 0.68f, 0.26f);
        const ImVec4 winterButton(0.050f, 0.067f, 0.098f, 0.995f);
        const ImVec4 stormButton(0.067f, 0.088f, 0.128f, 0.99f);
        const ImVec4 winterButtonHover(0.083f, 0.122f, 0.177f, 1.0f);
        const ImVec4 stormButtonHover(0.112f, 0.151f, 0.211f, 1.0f);
        const ImVec4 accent = AccentColor();

        c[ImGuiCol_Text] = LerpColor(winterText, stormText, k);
        c[ImGuiCol_TextDisabled] = LerpColor(winterMuted, stormMuted, k);
        c[ImGuiCol_WindowBg] = LerpColor(ImVec4(0.041f, 0.056f, 0.084f, 1.0f), ImVec4(0.051f, 0.068f, 0.100f, 1.0f), k);
        c[ImGuiCol_ChildBg] = LerpColor(winterChild, stormChild, k);
        c[ImGuiCol_PopupBg] = LerpColor(ImVec4(0.050f, 0.066f, 0.096f, 0.998f), ImVec4(0.061f, 0.080f, 0.115f, 0.995f), k);
        c[ImGuiCol_Border] = LerpColor(winterBorder, stormBorder, k);
        c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
        c[ImGuiCol_FrameBg] = LerpColor(winterFrame, stormFrame, k);
        c[ImGuiCol_FrameBgHovered] = LerpColor(winterHover, stormHover, k);
        c[ImGuiCol_FrameBgActive] = LerpColor(winterActive, stormActive, k);
        c[ImGuiCol_TitleBg] = c[ImGuiCol_WindowBg];
        c[ImGuiCol_TitleBgActive] = c[ImGuiCol_WindowBg];
        c[ImGuiCol_MenuBarBg] = LerpColor(winterChild, stormChild, k);
        c[ImGuiCol_ScrollbarBg] = ImVec4(0.004f, 0.006f, 0.012f, 0.35f);
        c[ImGuiCol_ScrollbarGrab] = ImVec4(accent.x, accent.y, accent.z, 0.30f);
        c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(accent.x, accent.y, accent.z, 0.55f);
        c[ImGuiCol_ScrollbarGrabActive] = ImVec4(accent.x, accent.y, accent.z, 0.78f);
        c[ImGuiCol_CheckMark] = accent;
        c[ImGuiCol_SliderGrab] = accent;
        c[ImGuiCol_SliderGrabActive] = ImVec4(0.72f, 0.86f, 1.0f, 1.0f);
        c[ImGuiCol_Button] = LerpColor(winterButton, stormButton, k);
        c[ImGuiCol_ButtonHovered] = LerpColor(winterButtonHover, stormButtonHover, k);
        c[ImGuiCol_ButtonActive] = LerpColor(winterActive, stormActive, k);
        c[ImGuiCol_Header] = LerpColor(ImVec4(0.035f, 0.052f, 0.080f, 0.88f), ImVec4(0.070f, 0.093f, 0.132f, 0.90f), k);
        c[ImGuiCol_HeaderHovered] = LerpColor(winterHover, stormHover, k);
        c[ImGuiCol_HeaderActive] = LerpColor(winterActive, stormActive, k);
        c[ImGuiCol_Separator] = LerpColor(ImVec4(0.22f, 0.32f, 0.46f, 0.15f), ImVec4(0.31f, 0.39f, 0.52f, 0.19f), k);
        c[ImGuiCol_SeparatorHovered] = ImVec4(accent.x, accent.y, accent.z, 0.55f);
        c[ImGuiCol_SeparatorActive] = ImVec4(accent.x, accent.y, accent.z, 0.82f);
        c[ImGuiCol_ResizeGrip] = ImVec4(accent.x, accent.y, accent.z, 0.14f);
        c[ImGuiCol_ResizeGripHovered] = ImVec4(accent.x, accent.y, accent.z, 0.45f);
        c[ImGuiCol_ResizeGripActive] = ImVec4(accent.x, accent.y, accent.z, 0.72f);
        c[ImGuiCol_Tab] = LerpColor(winterButton, stormButton, k);
        c[ImGuiCol_TabHovered] = LerpColor(winterHover, stormHover, k);
    }

    inline void DrawAuroraRibbon(ImDrawList* draw, const ImVec2& pos, const ImVec2& size,
        float t, float phase, ImU32 color, float thickness)
    {
        draw->PathClear();
        const int steps = 80;
        for (int i = 0; i <= steps; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(steps);
            const float x = pos.x + size.x * u;
            const float wave = std::sin(u * 6.2831853f * 1.10f + t * 0.08f + phase) * 13.0f
                + std::sin(u * 6.2831853f * 2.0f - t * 0.055f + phase * 0.7f) * 5.0f;
            draw->PathLineTo(ImVec2(x, pos.y + size.y * 0.16f + wave));
        }
        draw->PathStroke(color, false, thickness);
    }

    inline void DrawSnowflake(ImDrawList* draw, const ImVec2& p, float radius, float phase, int alpha)
    {
        const float ca = std::cos(phase);
        const float sa = std::sin(phase);
        for (int arm = 0; arm < 3; ++arm)
        {
            const float a = phase + arm * 1.04719755f;
            const ImVec2 d(std::cos(a) * radius, std::sin(a) * radius);
            draw->AddLine(ImVec2(p.x - d.x, p.y - d.y), ImVec2(p.x + d.x, p.y + d.y),
                ColorU32(191, 220, 255, alpha), 0.8f);
        }
        draw->AddCircleFilled(p, radius * 0.18f, ColorU32(230, 242, 255, alpha + 12), 8);
        (void)ca;
        (void)sa;
    }

    // Background effects
    inline void DrawBackdrop()
    {
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 pos = ImGui::GetWindowPos();
        const ImVec2 size = ImGui::GetWindowSize();
        const ImVec2 end(pos.x + size.x, pos.y + size.y);
        const float t = static_cast<float>(ImGui::GetTime());
        const float stormBlend = UpdateSceneBlend();
        const float winterWeight = 1.0f - stormBlend;
        const float stormWeight = stormBlend;
        draw->PushClipRect(pos, end, true);

        const ImVec4 winterTop(0.034f, 0.048f, 0.074f, 1.0f);
        const ImVec4 winterBottom(0.058f, 0.078f, 0.114f, 1.0f);
        const ImVec4 stormTop(0.044f, 0.060f, 0.090f, 1.0f);
        const ImVec4 stormBottom(0.071f, 0.093f, 0.135f, 1.0f);
        const ImVec4 top = LerpColor(winterTop, stormTop, stormBlend);
        const ImVec4 bottom = LerpColor(winterBottom, stormBottom, stormBlend);
        draw->AddRectFilledMultiColor(pos, end,
            ImGui::ColorConvertFloat4ToU32(top), ImGui::ColorConvertFloat4ToU32(top),
            ImGui::ColorConvertFloat4ToU32(bottom), ImGui::ColorConvertFloat4ToU32(bottom));

        for (int band = 0; band < 3; ++band)
        {
            const float y = pos.y + size.y * (0.25f + band * 0.27f)
                + std::sin(t * 0.09f + band * 1.7f) * 8.0f;
            const int winterA = static_cast<int>((5.0f + band) * winterWeight);
            const int stormA = static_cast<int>((8.0f + band) * stormWeight);
            const int a = winterA + stormA;
            draw->AddRectFilledMultiColor(ImVec2(pos.x, y), ImVec2(end.x, y + 84.0f),
                ColorU32(50, 80, 120, 0), ColorU32(50, 80, 120, 0),
                ColorU32(80, 120, 170, a), ColorU32(80, 120, 170, a));
        }

        if (winterWeight > 0.002f)
        {
            DrawAuroraRibbon(draw, pos, size, t, 0.45f,
                ColorU32(56, 111, 178, static_cast<int>(11.0f * winterWeight)), 13.0f);
            DrawAuroraRibbon(draw, ImVec2(pos.x, pos.y + 22.0f), size, t, 2.2f,
                ColorU32(73, 92, 178, static_cast<int>(7.0f * winterWeight)), 7.0f);

            const int snowCount = 540;
            const float snowW = size.x + 100.0f;
            const float snowH = size.y + 150.0f;
            for (int i = 0; i < snowCount; ++i)
            {
                const float fi = static_cast<float>(i);
                const int layer = i % 4;
                const float depth = 0.58f + static_cast<float>(layer) * 0.19f;
                const float speed = (10.0f + static_cast<float>((i * 17) % 25)) * depth;
                const float progress = std::fmod(fi * 47.91f + t * speed, snowH);
                const float gust = std::sin(t * (0.18f + layer * 0.035f) + fi * 0.31f);
                const float sway = gust * (7.0f + depth * 12.0f)
                    + std::sin(t * 0.11f + fi * 0.73f) * 3.5f;
                float x = std::fmod(fi * 83.17f + size.x * 0.07f + sway, snowW);
                if (x < 0.0f) x += snowW;
                const float y = pos.y + progress - 65.0f;
                const ImVec2 flake(x + pos.x - 50.0f, y);

                const float radius = (0.48f + static_cast<float>((i * 7) % 13) * 0.145f)
                    * (0.68f + depth * 0.55f);
                const int baseAlpha = static_cast<int>((30.0f + static_cast<float>((i * 19) % 58))
                    * winterWeight * (0.72f + depth * 0.30f));

                if (layer >= 2 && (i % 2 == 0))
                    draw->AddCircleFilled(flake, radius * 3.1f,
                        ColorU32(142, 190, 245, static_cast<int>(baseAlpha * 0.12f)), 12);

                if (i % 12 == 0)
                {
                    const float starRadius = 2.2f + static_cast<float>(i % 5) * 0.48f;
                    DrawSnowflake(draw, flake, starRadius * (0.75f + depth * 0.30f),
                        t * (0.12f + depth * 0.08f) + fi, static_cast<int>(baseAlpha * 1.45f));
                }
                else
                {
                    draw->AddCircleFilled(flake, radius,
                        ColorU32(219, 235, 255, baseAlpha), (radius > 1.35f) ? 10 : 6);

                    if (radius > 1.5f)
                        draw->AddCircleFilled(ImVec2(flake.x - radius * 0.28f, flake.y - radius * 0.25f),
                            radius * 0.34f, ColorU32(250, 253, 255,
                                static_cast<int>(baseAlpha * 0.72f)), 6);
                }
            }
        }

        if (stormWeight > 0.002f)
        {
            const int dropCount = 430;
            const float rainW = size.x + 150.0f;
            const float rainH = size.y + 140.0f;
            const float gustBase = std::sin(t * 0.43f) * 0.75f + std::sin(t * 0.17f + 1.2f) * 0.35f;
            const auto rainNoise = [](float n) -> float
                {
                    const float v = std::sin(n * 127.1f + 311.7f) * 43758.5453f;
                    return v - std::floor(v);
                };
            for (int i = 0; i < dropCount; ++i)
            {
                const float fi = static_cast<float>(i);
                const int layer = i % 4;
                const float depth = 0.66f + static_cast<float>(layer) * 0.16f;
                const float speed = (205.0f + static_cast<float>((i * 31) % 205)) * depth;
                const float progress = std::fmod(fi * 57.73f + t * speed, rainH);
                const float localGust = gustBase * (7.0f + depth * 8.0f)
                    + std::sin(t * 0.31f + fi * 0.37f) * 3.0f;
                float x = std::fmod(fi * 101.17f - progress * (0.23f + depth * 0.10f) + localGust, rainW);
                if (x < 0.0f) x += rainW;
                x += pos.x - 70.0f;
                const float y = pos.y + progress - 65.0f;
                const float scale = 0.72f + static_cast<float>((i * 5) % 6) * 0.105f;
                const float w = (1.45f + depth * 0.52f) * scale;
                const float h = (7.0f + static_cast<float>(i % 5) * 1.7f) * scale;
                const float lean = 2.4f + gustBase * 1.8f + 0.8f * std::sin(fi * 0.41f);
                const int alpha = static_cast<int>((42.0f + static_cast<float>((i * 11) % 42))
                    * stormWeight * (0.72f + depth * 0.28f));

                draw->AddLine(ImVec2(x - lean * 1.8f, y - h * 2.2f),
                    ImVec2(x - lean * 0.40f, y - h * 0.48f),
                    ColorU32(94, 139, 199, static_cast<int>(alpha * 0.22f)), 2.2f * scale);

                const ImVec2 drop[9] = {
                    ImVec2(x + lean * 0.48f, y - h * 0.62f),
                    ImVec2(x + w * 0.50f + lean * 0.35f, y - h * 0.28f),
                    ImVec2(x + w * 0.72f + lean * 0.25f, y + h * 0.12f),
                    ImVec2(x + w * 0.55f + lean * 0.12f, y + h * 0.43f),
                    ImVec2(x + lean * 0.02f, y + h * 0.56f),
                    ImVec2(x - w * 0.58f - lean * 0.08f, y + h * 0.32f),
                    ImVec2(x - w * 0.72f - lean * 0.15f, y - h * 0.02f),
                    ImVec2(x - w * 0.43f - lean * 0.24f, y - h * 0.36f),
                    ImVec2(x - lean * 0.12f, y - h * 0.56f)
                };
                draw->AddConvexPolyFilled(drop, 9, ColorU32(116, 164, 221, alpha));
                draw->AddLine(ImVec2(x - w * 0.20f, y - h * 0.12f),
                    ImVec2(x - w * 0.04f, y + h * 0.18f),
                    ColorU32(219, 236, 255, static_cast<int>(alpha * 0.56f)), 0.8f);
            }

            for (int i = 0; i < 30; ++i)
            {
                const float fi = static_cast<float>(i);
                const float x = pos.x + std::fmod(fi * 91.0f + t * (8.0f + (i % 5) * 2.0f), size.x + 80.0f) - 40.0f;
                const float y = pos.y + size.y * (0.72f + 0.22f * std::fmod(fi * 0.137f, 1.0f))
                    + std::sin(t * 0.24f + fi) * 7.0f;
                const int alpha = static_cast<int>((5 + (i % 5) * 2) * stormWeight);
                draw->AddRectFilledMultiColor(ImVec2(x - 48.0f, y - 6.0f), ImVec2(x + 48.0f, y + 6.0f),
                    ColorU32(92, 119, 158, 0), ColorU32(110, 142, 185, alpha),
                    ColorU32(110, 142, 185, alpha), ColorU32(92, 119, 158, 0));
            }

            const float stormClock = t + 2.7f;
            const float strikeIndex = std::floor(stormClock / 15.0f);
            const float phase = std::fmod(stormClock, 15.0f);
            const float strikeOffset = 1.0f + rainNoise(strikeIndex + 119.0f) * 9.0f;
            const float sinceStrike = phase - strikeOffset;
            float flash = 0.0f;
            if (sinceStrike >= 0.0f && sinceStrike < 0.055f)
                flash = 0.96f * (1.0f - sinceStrike / 0.055f);
            else if (sinceStrike >= 0.105f && sinceStrike < 0.145f)
                flash = 0.56f * (1.0f - (sinceStrike - 0.105f) / 0.040f);
            else if (sinceStrike >= 0.29f && sinceStrike < 0.325f)
                flash = 0.24f * (1.0f - (sinceStrike - 0.29f) / 0.035f);

            if (flash > 0.003f)
            {
                const int sceneFlash = static_cast<int>(flash * 27.0f * stormWeight + 0.5f);
                draw->AddRectFilled(pos, end, ColorU32(174, 197, 226, sceneFlash));

                const int cloudAlpha = static_cast<int>(flash * 31.0f * stormWeight + 0.5f);
                const float cloudY = pos.y + size.y * (0.27f + rainNoise(strikeIndex + 21.0f) * 0.16f);
                draw->AddRectFilledMultiColor(ImVec2(pos.x, pos.y), ImVec2(end.x, cloudY),
                    ColorU32(156, 184, 225, cloudAlpha), ColorU32(156, 184, 225, cloudAlpha),
                    ColorU32(116, 151, 202, static_cast<int>(cloudAlpha * 0.20f)),
                    ColorU32(116, 151, 202, static_cast<int>(cloudAlpha * 0.20f)));

                const float bx = pos.x + size.x * (0.18f + rainNoise(strikeIndex + 7.0f) * 0.64f);
                const float by = pos.y + size.y * 0.025f;
                const float boltH = (std::min)(size.y * (0.57f + rainNoise(strikeIndex + 31.0f) * 0.18f), 610.0f);
                ImVec2 bolt[9];
                bolt[0] = ImVec2(bx, by);
                for (int point = 1; point < 9; ++point)
                {
                    const float u = static_cast<float>(point) / 8.0f;
                    const float side = (rainNoise(strikeIndex * 13.0f + point * 5.7f) - 0.5f)
                        * (26.0f + 44.0f * u);
                    bolt[point] = ImVec2(bx + side, by + boltH * u);
                }
                const int boltAlpha = static_cast<int>((92.0f + flash * 155.0f) * stormWeight + 0.5f);
                draw->PathClear();
                for (const ImVec2& point : bolt) draw->PathLineTo(point);
                draw->PathStroke(ColorU32(104, 151, 226, static_cast<int>(boltAlpha * 0.42f)), false, 8.0f);
                draw->PathClear();
                for (const ImVec2& point : bolt) draw->PathLineTo(point);
                draw->PathStroke(ColorU32(229, 239, 255, boltAlpha), false, 1.65f);

                const ImVec2 forkA[] = { bolt[2], ImVec2(bolt[2].x + 20.0f, bolt[2].y + 13.0f),
                    ImVec2(bolt[2].x + 35.0f, bolt[2].y + 31.0f),
                    ImVec2(bolt[2].x + 47.0f, bolt[2].y + 39.0f) };
                const ImVec2 forkB[] = { bolt[5], ImVec2(bolt[5].x - 17.0f, bolt[5].y + 12.0f),
                    ImVec2(bolt[5].x - 29.0f, bolt[5].y + 28.0f) };
                draw->PathClear();
                for (const ImVec2& point : forkA) draw->PathLineTo(point);
                draw->PathStroke(ColorU32(220, 235, 255, static_cast<int>(boltAlpha * 0.76f)), false, 1.05f);
                draw->PathClear();
                for (const ImVec2& point : forkB) draw->PathLineTo(point);
                draw->PathStroke(ColorU32(220, 235, 255, static_cast<int>(boltAlpha * 0.70f)), false, 0.95f);
            }
        }
        draw->PopClipRect();
    }

    // Garland
    inline void DrawGarland(ImDrawList* draw, const ImVec2& origin, float width)
    {
        if (!draw || width < 80.0f) return;
        const float t = static_cast<float>(ImGui::GetTime());
        const float left = origin.x + 12.0f;
        const float right = origin.x + width - 12.0f;
        const float span = right - left;
        draw->PathClear();
        for (int i = 0; i <= 72; ++i)
        {
            const float u = static_cast<float>(i) / 72.0f;
            const float x = left + span * u;
            const float y = origin.y + 7.0f + 3.5f * std::sin(u * 6.2831853f * 2.15f + t * 0.52f);
            draw->PathLineTo(ImVec2(x, y));
        }
        draw->PathStroke(ColorU32(105, 121, 151, 155), false, 1.2f);
        const ImU32 bulbColors[] = { ColorU32(255, 115, 137), ColorU32(255, 201, 117),
            ColorU32(105, 226, 190), ColorU32(117, 190, 255), ColorU32(195, 160, 255) };
        const int bulbCount = (std::max)(8, static_cast<int>(span / 32.0f));
        for (int i = 0; i <= bulbCount; ++i)
        {
            const float u = static_cast<float>(i) / static_cast<float>(bulbCount);
            const float x = left + span * u;
            const float wireY = origin.y + 7.0f + 3.5f * std::sin(u * 6.2831853f * 2.15f + t * 0.52f);
            const float pulse = 0.70f + 0.30f * (0.5f + 0.5f * std::sin(t * 1.8f + static_cast<float>(i) * 0.82f));
            const ImVec2 bulb(x, wireY + 9.0f);
            const ImU32 base = bulbColors[i % 5];
            const int r = (i % 4 == 0) ? 3 : 2;
            ImVec4 baseF = ImGui::ColorConvertU32ToFloat4(base);
            baseF.w = 0.055f + pulse * 0.08f;
            draw->AddCircleFilled(bulb, static_cast<float>(r) * 3.3f,
                ImGui::ColorConvertFloat4ToU32(baseF), 12);
            baseF.w = 0.72f + 0.20f * pulse;
            draw->AddCircleFilled(bulb, static_cast<float>(r),
                ImGui::ColorConvertFloat4ToU32(baseF), 12);
            draw->AddCircleFilled(ImVec2(bulb.x - 0.65f, bulb.y - 0.8f), 0.8f, ColorU32(255, 255, 255, 145), 6);
        }
    }

    // Theme selector
    inline bool SceneButton(const char* id, const char* label, SceneTheme scene, const ImVec2& size)
    {
        static std::unordered_map<ImGuiID, float> hovers;
        const ImGuiID itemId = ImGui::GetID(id);
        float& hover = hovers[itemId];
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const bool clicked = ImGui::InvisibleButton(id, size);
        const bool hovered = ImGui::IsItemHovered();
        const float dt = (std::min)(ImGui::GetIO().DeltaTime, 0.05f);
        hover += ((hovered ? 1.0f : 0.0f) - hover) * (1.0f - std::exp(-12.0f * dt));
        const bool selected = ActiveScene() == scene;
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 q(p.x + size.x, p.y + size.y);
        ImVec4 bg = LerpColor(ImVec4(0.025f, 0.035f, 0.055f, 0.24f),
            ImVec4(0.16f, 0.21f, 0.30f, 0.80f), hover);
        if (selected) bg = LerpColor(bg, ImVec4(AccentColor().x, AccentColor().y, AccentColor().z, 0.27f), 0.82f);
        bg.w *= ImGui::GetStyle().Alpha;
        draw->AddRectFilled(p, q, ImGui::ColorConvertFloat4ToU32(bg), 8.0f);
        draw->AddRect(p, q, ColorU32(173, 194, 226, selected ? 92 : static_cast<int>(20.0f + hover * 42.0f)), 8.0f, 0, 1.0f);
        const ImVec2 textSize = ImGui::CalcTextSize(label);
        const ImU32 text = selected ? ColorU32(245, 249, 255, 255) : ColorU32(180, 193, 214, 235);
        draw->AddText(ImVec2(p.x + (size.x - textSize.x) * 0.5f, p.y + (size.y - textSize.y) * 0.5f), text, label);
        if (clicked && !selected) { ActiveScene() = scene; return true; }
        return false;
    }

    inline void SectionHeader(const char* title, const char* subtitle = nullptr)
    {
        (void)subtitle;
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float t = static_cast<float>(ImGui::GetTime());
        const ImVec4 accent = AccentColor();
        draw->AddRectFilled(ImVec2(p.x, p.y + 2.0f), ImVec2(p.x + 3.0f, p.y + 17.0f),
            ImGui::ColorConvertFloat4ToU32(ImVec4(accent.x, accent.y, accent.z, ImGui::GetStyle().Alpha)), 2.0f);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 10.0f);
        ImGui::TextUnformatted(title);
        const float lineStart = ImGui::GetCursorScreenPos().x + 10.0f;
        const float lineY = p.y + 20.0f;
        const float lineWidth = (std::max)(28.0f, ImGui::GetContentRegionAvail().x * 0.20f);
        const float shimmer = 0.5f + 0.5f * std::sin(t * 0.65f);
        draw->AddLine(ImVec2(lineStart, lineY), ImVec2(lineStart + lineWidth, lineY),
            ColorU32(static_cast<int>(accent.x * 255), static_cast<int>(accent.y * 255),
                static_cast<int>(accent.z * 255), static_cast<int>(11.0f + shimmer * 14.0f)), 1.0f);
    }

    // Buttons
    inline bool Button(const char* label, const ImVec2& requestedSize, int variant = ButtonNeutral, bool enabled = true)
    {
        static std::unordered_map<ImGuiID, float> hoverValues;
        const ImGuiID id = ImGui::GetID(label);
        float& hover = hoverValues[id];
        ImVec2 size = requestedSize;
        const ImVec2 available = ImGui::GetContentRegionAvail();
        if (size.x < 0.0f) size.x = (std::max)(1.0f, available.x + size.x);
        if (size.y < 0.0f) size.y = (std::max)(1.0f, available.y + size.y);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const bool clicked = ImGui::InvisibleButton(label, size);
        const bool hovered = ImGui::IsItemHovered();
        const bool active = ImGui::IsItemActive();
        const float dt = (std::min)(ImGui::GetIO().DeltaTime, 0.05f);
        const float target = (enabled && hovered) ? 1.0f : 0.0f;
        hover += (target - hover) * (1.0f - std::exp(-(target > hover ? 13.0f : 8.0f) * dt));
        hover = Clamp01(hover);

        ImVec4 base = LerpColor(ImVec4(0.018f, 0.028f, 0.045f, 0.98f), ImVec4(0.055f, 0.075f, 0.105f, 0.98f), CurrentSceneBlend());
        ImVec4 top = LerpColor(ImVec4(0.060f, 0.095f, 0.135f, 1.0f), ImVec4(0.12f, 0.15f, 0.20f, 1.0f), CurrentSceneBlend());
        ImVec4 border(AccentColor().x, AccentColor().y, AccentColor().z, 0.23f);
        ImVec4 text(0.91f, 0.94f, 0.99f, 1.0f);
        if (variant == ButtonPrimary)
        {
            base = LerpColor(ImVec4(0.10f, 0.30f, 0.46f, 1.0f), ImVec4(0.19f, 0.31f, 0.54f, 1.0f), CurrentSceneBlend());
            top = LerpColor(ImVec4(0.16f, 0.42f, 0.60f, 1.0f), ImVec4(0.28f, 0.39f, 0.66f, 1.0f), CurrentSceneBlend());
            border = ImVec4(AccentColor().x, AccentColor().y, AccentColor().z, 0.56f);
            text = ImVec4(1, 1, 1, 1);
        }
        else if (variant == ButtonDanger)
        {
            base = ImVec4(0.22f, 0.065f, 0.095f, 0.96f);
            top = ImVec4(0.38f, 0.11f, 0.15f, 1.0f);
            border = ImVec4(0.82f, 0.30f, 0.38f, 0.40f);
            text = ImVec4(1.0f, 0.92f, 0.94f, 1.0f);
        }
        const ImVec4 fill = LerpColor(base, top, hover * 0.72f);
        const float offset = (enabled && active) ? 1.0f : 0.0f;
        const ImVec2 mn(p.x, p.y + offset), mx(p.x + size.x, p.y + size.y + offset);
        ImDrawList* draw = ImGui::GetWindowDrawList();
        if (hover > 0.01f)
            draw->AddRectFilled(ImVec2(mn.x - 2.0f, mn.y - 2.0f), ImVec2(mx.x + 2.0f, mx.y + 2.0f),
                ColorU32(115, 154, 224, static_cast<int>(5.0f + hover * 12.0f)), 9.0f);
        draw->AddRectFilled(mn, mx, ColorU32(0, 0, 0, enabled ? 52 : 28), 9.0f);

        ImVec4 finalFill = fill;
        finalFill.w *= ImGui::GetStyle().Alpha;
        draw->AddRectFilled(ImVec2(mn.x + 1.0f, mn.y + 1.0f), ImVec2(mx.x - 1.0f, mx.y - 1.0f),
            ImGui::ColorConvertFloat4ToU32(finalFill), 8.0f);
        draw->AddRect(mn, mx, ColorU32(static_cast<int>(border.x * 255), static_cast<int>(border.y * 255),
            static_cast<int>(border.z * 255), static_cast<int>(border.w * 255)), 9.0f, 0, 1.0f);
        const ImVec2 textSize = ImGui::CalcTextSize(label);
        if (!enabled) text = ImVec4(0.55f, 0.59f, 0.66f, 1.0f);
        text.w *= ImGui::GetStyle().Alpha;
        draw->AddText(ImVec2(p.x + (size.x - textSize.x) * 0.5f,
            p.y + (size.y - textSize.y) * 0.5f + offset), ImGui::ColorConvertFloat4ToU32(text), label);
        return enabled && clicked;
    }

    inline bool StyleChip(const char* label, bool selected, float width)
    {
        static std::unordered_map<ImGuiID, float> hoverValues;
        const ImGuiID id = ImGui::GetID(label);
        float& hover = hoverValues[id];
        const ImVec2 size(width, 25.0f);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const bool clicked = ImGui::InvisibleButton(label, size);
        const bool hovered = ImGui::IsItemHovered();
        const float dt = (std::min)(ImGui::GetIO().DeltaTime, 0.05f);
        hover += ((hovered ? 1.0f : 0.0f) - hover) * (1.0f - std::exp(-13.0f * dt));
        ImVec4 bg = LerpColor(ImVec4(0.025f, 0.035f, 0.052f, 0.42f),
            ImVec4(0.12f, 0.16f, 0.22f, 0.86f), hover);
        if (selected)
            bg = LerpColor(bg, ImVec4(AccentColor().x, AccentColor().y, AccentColor().z, 0.30f), 0.78f);
        bg.w *= ImGui::GetStyle().Alpha;
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 q(p.x + size.x, p.y + size.y);
        draw->AddRectFilled(p, q, ImGui::ColorConvertFloat4ToU32(bg), 7.0f);
        const ImVec4 accent = AccentColor();
        draw->AddRect(p, q, ColorU32(
            static_cast<int>(accent.x * 255.0f + 0.5f),
            static_cast<int>(accent.y * 255.0f + 0.5f),
            static_cast<int>(accent.z * 255.0f + 0.5f),
            selected ? 105 : static_cast<int>(18.0f + hover * 30.0f)), 7.0f, 0, 1.0f);
        const ImVec2 textSize = ImGui::CalcTextSize(label);
        const ImU32 labelColor = selected
            ? ColorU32(239, 247, 255, 255)
            : ColorU32(198, 211, 230, 245);
        draw->AddText(ImVec2(p.x + (size.x - textSize.x) * 0.5f,
            p.y + (size.y - textSize.y) * 0.5f), labelColor, label);
        return clicked;
    }

    inline bool SelectableRow(const char* label, bool selected, float height = 30.0f)
    {
        static std::unordered_map<ImGuiID, float> hoverValues;
        static std::unordered_map<ImGuiID, float> selectedValues;
        const ImGuiID id = ImGui::GetID(label);
        float& hover = hoverValues[id];
        float& selection = selectedValues[id];
        const ImVec2 size(ImGui::GetContentRegionAvail().x, height);
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const bool clicked = ImGui::InvisibleButton(label, size);
        const bool hovered = ImGui::IsItemHovered();
        const float dt = (std::min)(ImGui::GetIO().DeltaTime, 0.05f);
        hover += ((hovered ? 1.0f : 0.0f) - hover) * (1.0f - std::exp(-12.0f * dt));
        selection += ((selected ? 1.0f : 0.0f) - selection) * (1.0f - std::exp(-10.0f * dt));
        const ImVec2 q(p.x + size.x, p.y + size.y);
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec4 idle(0.015f, 0.025f, 0.042f, 0.10f);
        const ImVec4 hot(0.13f, 0.20f, 0.29f, 0.56f);
        const ImVec4 chosen = LerpColor(ImVec4(0.06f, 0.12f, 0.18f, 0.84f),
            ImVec4(0.12f, 0.18f, 0.28f, 0.88f), CurrentSceneBlend());
        ImVec4 bg = LerpColor(idle, hot, hover * 0.65f);
        bg = LerpColor(bg, chosen, selection);
        bg.w *= ImGui::GetStyle().Alpha;
        draw->AddRectFilled(p, q, ImGui::ColorConvertFloat4ToU32(bg), 8.0f);
        if (selection > 0.01f)
            draw->AddRectFilled(ImVec2(p.x + 1.0f, p.y + 6.0f), ImVec2(p.x + 3.0f, q.y - 6.0f),
                ImGui::ColorConvertFloat4ToU32(ImVec4(AccentColor().x, AccentColor().y, AccentColor().z, selection * ImGui::GetStyle().Alpha)), 2.0f);
        const ImVec2 textSize = ImGui::CalcTextSize(label);
        draw->AddText(ImVec2(p.x + 12.0f, p.y + (height - textSize.y) * 0.5f), ColorU32(225, 233, 246, 245), label);
        return clicked;
    }

    inline bool WindowControlButton(const char* id, const ImVec2& size, int kind)
    {
        static std::unordered_map<ImGuiID, float> hoverValues;
        const ImGuiID itemId = ImGui::GetID(id);
        float& hover = hoverValues[itemId];
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const bool pressed = ImGui::InvisibleButton(id, size);
        const bool hovered = ImGui::IsItemHovered();
        const bool active = ImGui::IsItemActive();
        const float dt = (std::min)(ImGui::GetIO().DeltaTime, 0.05f);
        hover += ((hovered ? 1.0f : 0.0f) - hover) * (1.0f - std::exp(-13.0f * dt));
        const ImVec2 q(p.x + size.x, p.y + size.y);
        ImVec4 bg(0.16f, 0.19f, 0.27f, 0.0f);
        if (kind == WindowClose)
            bg = LerpColor(ImVec4(0.36f, 0.10f, 0.15f, 0.0f), ImVec4(0.76f, 0.18f, 0.24f, 0.95f), hover);
        else
            bg = LerpColor(ImVec4(0.18f, 0.22f, 0.32f, 0.0f), ImVec4(0.31f, 0.39f, 0.53f, 0.92f), hover);
        bg.w *= ImGui::GetStyle().Alpha;
        ImDrawList* draw = ImGui::GetWindowDrawList();
        draw->AddRectFilled(p, q, ImGui::ColorConvertFloat4ToU32(bg), 8.0f);
        if (hover > 0.01f)
            draw->AddRect(p, q, ColorU32(178, 197, 230, static_cast<int>(25.0f + hover * 56.0f)), 8.0f, 0, 1.0f);
        const ImVec2 c((p.x + q.x) * 0.5f, (p.y + q.y) * 0.5f + (active ? 1.0f : 0.0f));
        const ImU32 icon = ColorU32(238, 243, 252, 245);
        if (kind == WindowMinimize)
            draw->AddLine(ImVec2(c.x - 5.0f, c.y + 3.0f), ImVec2(c.x + 5.0f, c.y + 3.0f), icon, 1.5f);
        else if (kind == WindowMaximize)
            draw->AddRect(ImVec2(c.x - 4.5f, c.y - 4.5f), ImVec2(c.x + 4.5f, c.y + 4.5f), icon, 1.0f, 0, 1.35f);
        else if (kind == WindowRestore)
        {
            draw->AddRect(ImVec2(c.x - 2.0f, c.y - 4.8f), ImVec2(c.x + 5.0f, c.y + 2.0f), icon, 1.0f, 0, 1.25f);
            draw->AddRectFilled(ImVec2(c.x - 5.0f, c.y - 1.7f), ImVec2(c.x + 2.0f, c.y + 5.0f), ColorU32(23, 30, 45, 255), 1.0f);
            draw->AddRect(ImVec2(c.x - 5.0f, c.y - 1.7f), ImVec2(c.x + 2.0f, c.y + 5.0f), icon, 1.0f, 0, 1.25f);
        }
        else
        {
            draw->AddLine(ImVec2(c.x - 4.0f, c.y - 4.0f), ImVec2(c.x + 4.0f, c.y + 4.0f), icon, 1.6f);
            draw->AddLine(ImVec2(c.x + 4.0f, c.y - 4.0f), ImVec2(c.x - 4.0f, c.y + 4.0f), icon, 1.6f);
        }
        return pressed;
    }

    // Panels
    inline void DrawPanelChrome()
    {
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const ImVec2 p = ImGui::GetWindowPos();
        const ImVec2 size = ImGui::GetWindowSize();
        const ImVec2 q(p.x + size.x, p.y + size.y);
        const ImVec4 accent = AccentColor();
        const float rounding = ImGui::GetStyle().ChildRounding;
        const float pulse = 0.82f + 0.18f * (0.5f + 0.5f * std::sin(static_cast<float>(ImGui::GetTime()) * 0.62f));
        const float alpha = ImGui::GetStyle().Alpha;

        ImVec4 sheenTop(accent.x, accent.y, accent.z, 0.040f * alpha);
        ImVec4 sheenBottom(accent.x, accent.y, accent.z, 0.0f);
        draw->AddRectFilledMultiColor(ImVec2(p.x + rounding + 1.0f, p.y + 1.0f),
            ImVec2(q.x - rounding - 1.0f, p.y + 52.0f),
            ImGui::ColorConvertFloat4ToU32(sheenTop), ImGui::ColorConvertFloat4ToU32(sheenTop),
            ImGui::ColorConvertFloat4ToU32(sheenBottom), ImGui::ColorConvertFloat4ToU32(sheenBottom));

        draw->AddRect(ImVec2(p.x + 0.5f, p.y + 0.5f), ImVec2(q.x - 0.5f, q.y - 0.5f),
            ImGui::ColorConvertFloat4ToU32(ImVec4(accent.x, accent.y, accent.z,
                0.16f * pulse * alpha)), rounding, 0, 1.0f);
        draw->AddLine(ImVec2(p.x + rounding + 8.0f, p.y + 1.5f),
            ImVec2(q.x - rounding - 8.0f, p.y + 1.5f),
            ColorU32(226, 239, 255, static_cast<int>(13.0f * pulse)), 1.0f);
    }

    // Input effects
    inline void DrawInputFocusGlow()
    {
        static std::unordered_map<ImGuiID, float> focusValues;
        const ImVec2 p = ImGui::GetItemRectMin();
        const ImVec2 q = ImGui::GetItemRectMax();

        const ImU32 xKey = static_cast<ImU32>((std::max)(0.0f, p.x) * 4.0f);
        const ImU32 yKey = static_cast<ImU32>((std::max)(0.0f, p.y) * 4.0f);
        const ImU32 wKey = static_cast<ImU32>((std::max)(0.0f, q.x - p.x) * 2.0f);
        const ImGuiID id = static_cast<ImGuiID>((xKey * 73856093u) ^ (yKey * 19349663u) ^ (wKey * 83492791u));
        float& focus = focusValues[id];
        const bool active = ImGui::IsItemActive();
        const bool hovered = ImGui::IsItemHovered();
        const float target = active ? 1.0f : (hovered ? 0.30f : 0.0f);
        const float dt = (std::min)(ImGui::GetIO().DeltaTime, 0.05f);
        focus += (target - focus) * (1.0f - std::exp(-15.0f * dt));
        if (focus < 0.015f)
            return;

        const float pulse = active ? (0.64f + 0.36f * std::sin(static_cast<float>(ImGui::GetTime()) * 3.1f)) : 0.62f;
        const ImVec4 accent = AccentColor();
        const int alpha = static_cast<int>((16.0f + pulse * 34.0f) * focus);
        ImDrawList* draw = ImGui::GetWindowDrawList();
        draw->AddRect(ImVec2(p.x - 1.0f, p.y - 1.0f), ImVec2(q.x + 1.0f, q.y + 1.0f),
            ColorU32(static_cast<int>(accent.x * 255), static_cast<int>(accent.y * 255),
                static_cast<int>(accent.z * 255), alpha), ImGui::GetStyle().FrameRounding + 1.0f, 0, 1.25f);
    }

    // Window transitions
    inline float TransitionEase(float value)
    {
        value = Clamp01(value);
        return value * value * value * (value * (value * 6.0f - 15.0f) + 10.0f);
    }

    inline void DrawLaunchReveal()
    {
        static float progress = 0.0f;
        if (progress >= 1.0f)
            return;

        const float dt = (std::min)(ImGui::GetIO().DeltaTime, 0.05f);
        progress = Clamp01(progress + dt * 1.55f);
        const float eased = 1.0f - std::pow(1.0f - progress, 3.0f);
        const ImVec2 size = ImGui::GetIO().DisplaySize;
        ImDrawList* draw = ImGui::GetForegroundDrawList();
        const int veilAlpha = static_cast<int>((1.0f - eased) * 238.0f);
        if (veilAlpha > 0)
            draw->AddRectFilled(ImVec2(0.0f, 0.0f), size, IM_COL32(5, 10, 18, veilAlpha));

        const float inset = (1.0f - eased) * 42.0f;
        const ImVec2 a(inset, inset * 0.65f);
        const ImVec2 b(size.x - inset, size.y - inset * 0.65f);
        const int lineAlpha = static_cast<int>((1.0f - eased) * 105.0f);
        if (lineAlpha > 0)
        {
            draw->AddRect(a, b, ColorU32(142, 194, 248, lineAlpha), 18.0f, 0, 1.2f);
            const float shineX = size.x * (1.0f - eased);
            draw->AddLine(ImVec2(shineX, 0.0f), ImVec2(shineX - size.y * 0.12f, size.y),
                ColorU32(185, 218, 255, static_cast<int>(lineAlpha * 0.42f)), 1.0f);
        }
    }

    inline void DrawCloseTransition(float progress)
    {
        const float p = TransitionEase(progress);
        const ImVec2 size = ImGui::GetIO().DisplaySize;
        ImDrawList* draw = ImGui::GetForegroundDrawList();
        draw->AddRectFilled(ImVec2(0.0f, 0.0f), size,
            IM_COL32(4, 8, 15, static_cast<int>(p * 236.0f)));

        const float scaleX = 1.0f - p * 0.28f;
        const float scaleY = 1.0f - p * 0.62f;
        const float width = size.x * scaleX;
        const float height = size.y * scaleY;
        const float centerX = size.x * 0.5f;
        const float centerY = size.y * (0.50f + p * 0.16f);
        const ImVec2 a(centerX - width * 0.5f, centerY - height * 0.5f);
        const ImVec2 b(centerX + width * 0.5f, centerY + height * 0.5f);
        const int lineAlpha = static_cast<int>((1.0f - p) * 112.0f);
        draw->AddRect(a, b, ColorU32(145, 194, 248, lineAlpha),
            18.0f - p * 5.0f, 0, 1.35f);
        draw->AddLine(ImVec2(a.x + 22.0f, a.y + 2.0f),
            ImVec2(b.x - 22.0f, a.y + 2.0f),
            ColorU32(220, 237, 255, static_cast<int>(lineAlpha * 0.45f)), 1.0f);
    }

    inline void DrawMinimizeTransition(float progress)
    {
        const float p = TransitionEase(progress);
        const ImVec2 size = ImGui::GetIO().DisplaySize;
        ImDrawList* draw = ImGui::GetForegroundDrawList();
        draw->AddRectFilled(ImVec2(0.0f, 0.0f), size,
            IM_COL32(4, 9, 17, static_cast<int>(p * 176.0f)));

        const float scaleX = 1.0f - p * 0.90f;
        const float scaleY = 1.0f - p * 0.985f;
        const float width = size.x * scaleX;
        const float height = (std::max)(4.0f, size.y * scaleY);
        const float centerX = size.x * 0.5f;
        const float centerY = size.y * (0.50f + p * 0.45f);
        const ImVec2 a(centerX - width * 0.5f, centerY - height * 0.5f);
        const ImVec2 b(centerX + width * 0.5f, centerY + height * 0.5f);
        const int alpha = static_cast<int>(78.0f + p * 105.0f);
        draw->AddRectFilled(a, b, ColorU32(17, 29, 48, static_cast<int>(p * 145.0f)),
            12.0f - p * 7.0f);
        draw->AddRect(a, b, ColorU32(139, 192, 250, alpha),
            12.0f - p * 7.0f, 0, 1.25f);
        const float shine = 1.0f - p;
        draw->AddLine(ImVec2(a.x + 10.0f, centerY), ImVec2(b.x - 10.0f, centerY),
            ColorU32(205, 229, 255, static_cast<int>(shine * 120.0f)), 1.0f);
    }

    inline void DrawRestoreTransition(float progress)
    {
        const float p = TransitionEase(progress);
        const ImVec2 size = ImGui::GetIO().DisplaySize;
        ImDrawList* draw = ImGui::GetForegroundDrawList();
        draw->AddRectFilled(ImVec2(0.0f, 0.0f), size,
            IM_COL32(4, 9, 17, static_cast<int>((1.0f - p) * 176.0f)));

        const float scaleX = 0.10f + p * 0.90f;
        const float scaleY = 0.015f + p * 0.985f;
        const float width = size.x * scaleX;
        const float height = (std::max)(4.0f, size.y * scaleY);
        const float centerX = size.x * 0.5f;
        const float centerY = size.y * (0.95f - p * 0.45f);
        const ImVec2 a(centerX - width * 0.5f, centerY - height * 0.5f);
        const ImVec2 b(centerX + width * 0.5f, centerY + height * 0.5f);
        const int alpha = static_cast<int>((1.0f - p) * 180.0f);
        draw->AddRectFilled(a, b, ColorU32(17, 29, 48, static_cast<int>((1.0f - p) * 135.0f)),
            12.0f - p * 7.0f);
        draw->AddRect(a, b, ColorU32(139, 192, 250, alpha),
            12.0f - p * 7.0f, 0, 1.25f);
        draw->AddLine(ImVec2(size.x * (1.0f - p), 0.0f),
            ImVec2(size.x * (1.0f - p), size.y),
            ColorU32(190, 220, 255, static_cast<int>((1.0f - p) * 44.0f)), 1.0f);
    }

    inline void Spinner(const ImVec2& center, float radius, ImU32 color, float thickness = 2.5f)
    {
        ImDrawList* draw = ImGui::GetWindowDrawList();
        const float t = static_cast<float>(ImGui::GetTime());
        const float start = t * 3.2f;
        draw->PathClear();
        draw->PathArcTo(center, radius, start, start + 4.25f, 28);
        draw->PathStroke(color, false, thickness);
    }
}