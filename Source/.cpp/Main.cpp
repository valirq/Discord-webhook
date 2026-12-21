#pragma warning(disable: 28251)
#pragma execution_character_set("utf-8")
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _CRT_SECURE_NO_WARNINGS

#include <windows.h>
#include <d3d11.h>
#include <winhttp.h>
#include <commdlg.h>
#include <wincodec.h>
#include <objbase.h>

#include <string>
#include <array>
#include <vector>
#include <deque>
#include <cstdio>
#include <cmath>
#include <cfloat>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cctype>
#include <utility>
#include <thread>
#include <atomic>
#include <mutex>
#include <exception>
#include <unordered_map>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

#include "../Imgui/imgui.h"
#include "../Imgui/imgui_impl_win32.h"
#include "../Imgui/imgui_impl_dx11.h"
#include "../.h/WebhookStudioVisuals.h"

#ifndef IDI_ICON1
#define IDI_ICON1 101
#endif

// Direct3D
static ID3D11Device* g_pd3dDevice = nullptr;
static ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
static IDXGISwapChain* g_pSwapChain = nullptr;
static ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;

struct PreviewTexture
{
    std::string path;
    ID3D11ShaderResourceView* view = nullptr;
    UINT width = 0;
    UINT height = 0;
    uint64_t lastUsedFrame = 0;
};

static std::deque<PreviewTexture> g_previewTextures;
static uint64_t g_previewFrame = 0;

bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
// Windows and Direct3D
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
static int ColorChannelToInt(float channel);

// Message data
static constexpr int MAX_EMBEDS = 10;
static constexpr int MAX_FIELDS = 25;

struct EmbedField
{
    char name[257] = "";
    char value[1025] = "";
    bool inlineMode = false;
};

struct EmbedData
{
    std::string title;
    std::string description;
    bool titleUsePreviewTint = false;
    bool titleShowPreviewBar = false;
    float titlePreviewColor[3] = { 0.91f, 0.93f, 0.97f };
    bool descriptionUsePreviewTint = false;
    bool descriptionShowPreviewBar = false;
    float descriptionPreviewColor[3] = { 0.91f, 0.93f, 0.97f };
    std::string imageUrl;
    std::string thumbUrl;
    std::vector<std::string> imageFilePaths;
    std::string thumbFilePath;
    std::string footerText;
    std::string footerIcon;
    float color[3] = { 0.22f, 0.72f, 1.00f };
    bool showColorStripe = false;
    std::vector<EmbedField> fields;
};

static char g_webhookBuf[2048] = "";
static char g_contentBuf[8192] = "";
static std::vector<EmbedData> g_embeds;
static int g_selectedEmbed = 0;

struct TextSelectionState
{
    int start = 0;
    int end = 0;
};

struct TextInputCallbackContext
{
    std::string* value = nullptr;
    TextSelectionState* selection = nullptr;
};

static std::unordered_map<ImGuiID, TextSelectionState> g_textSelections;
struct ColorPickerUiState
{
    bool open = false;
    float reveal = 0.0f;
    ImVec2 anchor = ImVec2(0.0f, 0.0f);
    ImVec2 triggerMin = ImVec2(0.0f, 0.0f);
    ImVec2 triggerMax = ImVec2(0.0f, 0.0f);
    ImVec2 popupPos = ImVec2(0.0f, 0.0f);
    ImVec2 popupSize = ImVec2(0.0f, 0.0f);
};
static std::unordered_map<std::string, ColorPickerUiState> g_colorPickerStates;
static float g_lastEmbedColor[3] = { 0.22f, 0.72f, 1.00f };
static float g_lastTextColor[3] = { 0.91f, 0.93f, 0.97f };
static float g_messagePreviewColor[3] = { 0.91f, 0.93f, 0.97f };
static bool g_messageUsePreviewColor = false;
static bool g_messageShowPreviewStripe = false;
static ImFont* g_fontRegular = nullptr;
static ImFont* g_fontBold = nullptr;
static ImFont* g_fontItalic = nullptr;
static ImFont* g_fontBoldItalic = nullptr;

static std::mutex g_webhookProfileMutex;
static std::atomic<bool> g_webhookProfileLoading{ false };
static std::atomic<uint64_t> g_webhookProfileGeneration{ 0 };
static std::thread g_webhookProfileThread;
static std::string g_webhookDisplayName = "Webhook";
static std::string g_webhookAvatarPath;
static std::vector<std::string> g_webhookAvatarTempFiles;

static bool g_closeAnimationActive = false;
static float g_closeAnimationProgress = 0.0f;
static bool g_minimizeAnimationActive = false;
static float g_minimizeAnimationProgress = 0.0f;
static bool g_restoreAnimationActive = false;
static float g_restoreAnimationProgress = 0.0f;
static bool g_windowWasMinimized = false;
static bool g_windowWasZoomed = false;

static std::atomic<bool> g_sendInProgress{ false };
static std::thread g_sendThread;
static std::mutex g_statusMutex;
static std::string g_statusText = "Ready";

static void SetStatus(const std::string& value)
{
    std::lock_guard<std::mutex> lock(g_statusMutex);
    g_statusText = value;
}

static std::string GetStatus()
{
    std::lock_guard<std::mutex> lock(g_statusMutex);
    return g_statusText;
}

static void CopyText(char* destination, size_t destinationSize, const char* source)
{
    if (!destination || destinationSize == 0)
        return;

    if (!source)
    {
        destination[0] = '\0';
        return;
    }

    strncpy_s(destination, destinationSize, source, _TRUNCATE);
}

static void CopyText(std::string& destination, const char* source)
{
    destination = source ? source : "";
}

// Input helpers
static int ImGuiStringResizeCallback(ImGuiInputTextCallbackData* data)
{
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize)
    {
        std::string* value = static_cast<std::string*>(data->UserData);
        if (!value)
            return 0;

        const size_t required = static_cast<size_t>((std::max)(0, data->BufTextLen));
        value->resize(required);
        value->reserve(required + 64);
        value->resize(value->capacity());
        data->Buf = value->empty() ? nullptr : &(*value)[0];
        data->BufSize = static_cast<int>(value->size() + 1);
    }
    return 0;
}

static bool InputTextStringWithHint(
    const char* label,
    const char* hint,
    std::string& value,
    ImGuiInputTextFlags flags = 0)
{
    if (value.capacity() < 64)
        value.reserve(64);
    value.resize(value.capacity());

    const bool changed = ImGui::InputTextWithHint(
        label,
        hint,
        &value[0],
        static_cast<int>(value.size() + 1),
        flags | ImGuiInputTextFlags_CallbackResize,
        ImGuiStringResizeCallback,
        &value);

    value.resize(std::strlen(value.c_str()));
    WSUI::DrawInputFocusGlow();
    return changed;
}

static int TextSelectionCallback(ImGuiInputTextCallbackData* data)
{
    TextInputCallbackContext* context = static_cast<TextInputCallbackContext*>(data->UserData);
    if (!context)
        return 0;

    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize && context->value)
    {
        std::string* value = context->value;
        const size_t required = static_cast<size_t>((std::max)(0, data->BufTextLen));
        value->resize(required);
        value->reserve(required + 64);
        value->resize(value->capacity());
        data->Buf = value->empty() ? nullptr : &(*value)[0];
        data->BufSize = static_cast<int>(value->size() + 1);
    }
    else if (data->EventFlag == ImGuiInputTextFlags_CallbackAlways && context->selection)
    {
        context->selection->start = data->SelectionStart;
        context->selection->end = data->SelectionEnd;
    }
    return 0;
}

static bool InputTextStringWithSelection(const char* label, const char* hint, std::string& value)
{
    if (value.capacity() < 64)
        value.reserve(64);
    value.resize(value.capacity());

    const ImGuiID id = ImGui::GetID(label);
    TextSelectionState& selection = g_textSelections[id];
    TextInputCallbackContext context{ &value, &selection };
    const bool changed = ImGui::InputTextWithHint(
        label, hint, &value[0], static_cast<int>(value.size() + 1),
        ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_CallbackAlways,
        TextSelectionCallback, &context);
    value.resize(std::strlen(value.c_str()));
    WSUI::DrawInputFocusGlow();
    return changed;
}

static bool InputTextMultilineStringWithSelection(
    const char* label, std::string& value, const ImVec2& size)
{
    if (value.capacity() < 64)
        value.reserve(64);
    value.resize(value.capacity());

    const ImGuiID id = ImGui::GetID(label);
    TextSelectionState& selection = g_textSelections[id];
    TextInputCallbackContext context{ &value, &selection };
    const bool changed = ImGui::InputTextMultiline(
        label, &value[0], static_cast<int>(value.size() + 1), size,
        ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_CallbackAlways,
        TextSelectionCallback, &context);
    value.resize(std::strlen(value.c_str()));
    WSUI::DrawInputFocusGlow();
    return changed;
}

static bool InputTextMultilineWithSelection(
    const char* label, char* buffer, size_t bufferSize, const ImVec2& size)
{
    const ImGuiID id = ImGui::GetID(label);
    TextSelectionState& selection = g_textSelections[id];
    TextInputCallbackContext context{ nullptr, &selection };
    const bool changed = ImGui::InputTextMultiline(
        label, buffer, static_cast<int>(bufferSize), size,
        ImGuiInputTextFlags_CallbackAlways, TextSelectionCallback, &context);
    WSUI::DrawInputFocusGlow();
    return changed;
}

static bool IsFormatWhitespace(unsigned char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

static bool ResolveTextFormatRange(const std::string& text, ImGuiID selectionId, int& first, int& last)
{
    TextSelectionState& state = g_textSelections[selectionId];
    const int textLength = static_cast<int>(text.size());
    first = (std::max)(0, (std::min)(state.start, state.end));
    last = (std::min)(textLength, (std::max)(state.start, state.end));
    if (last > first)
        return true;

    if (text.empty())
        return false;
    int caret = (std::max)(0, (std::min)(textLength, state.end));
    if (caret >= textLength || (caret < textLength && IsFormatWhitespace(static_cast<unsigned char>(text[static_cast<size_t>(caret)]))))
    {
        while (caret > 0 && IsFormatWhitespace(static_cast<unsigned char>(text[static_cast<size_t>(caret - 1)])))
            --caret;
        if (caret > 0)
            --caret;
    }
    if (caret < 0 || caret >= textLength || IsFormatWhitespace(static_cast<unsigned char>(text[static_cast<size_t>(caret)])))
        return false;

    first = caret;
    last = caret + 1;
    while (first > 0 && !IsFormatWhitespace(static_cast<unsigned char>(text[static_cast<size_t>(first - 1)])))
        --first;
    while (last < textLength && !IsFormatWhitespace(static_cast<unsigned char>(text[static_cast<size_t>(last)])))
        ++last;
    return last > first;
}

static void GetFormatMarkerRuns(const std::string& text, int first, int last,
    const char* marker, size_t& leftRun, size_t& rightRun)
{
    leftRun = 0;
    rightRun = 0;
    if (!marker || !marker[0])
        return;
    const char token = marker[0];
    while (first > 0 && text[static_cast<size_t>(first - 1)] == token)
    {
        ++leftRun;
        --first;
    }
    const int textLength = static_cast<int>(text.size());
    while (last < textLength && text[static_cast<size_t>(last)] == token)
    {
        ++rightRun;
        ++last;
    }
}

static bool IsSelectionFormatted(const std::string& text, ImGuiID selectionId, const char* marker)
{
    int first = 0, last = 0;
    if (!ResolveTextFormatRange(text, selectionId, first, last))
        return false;

    size_t leftRun = 0, rightRun = 0;
    GetFormatMarkerRuns(text, first, last, marker, leftRun, rightRun);
    if (std::strcmp(marker, "*") == 0)
        return (leftRun % 2U) == 1U && (rightRun % 2U) == 1U;
    if (std::strcmp(marker, "**") == 0)
        return leftRun >= 2U && rightRun >= 2U;
    const size_t markerLength = std::strlen(marker);
    return leftRun >= markerLength && rightRun >= markerLength;
}

static void ApplyMarkdownToSelection(std::string& text, ImGuiID selectionId, const char* marker)
{
    if (!marker || !marker[0] || text.empty())
        return;

    TextSelectionState& state = g_textSelections[selectionId];
    int first = 0, last = 0;
    if (!ResolveTextFormatRange(text, selectionId, first, last) || first >= last)
        return;

    size_t leftRun = 0, rightRun = 0;
    GetFormatMarkerRuns(text, first, last, marker, leftRun, rightRun);
    bool alreadyWrapped = false;
    size_t removeCount = std::strlen(marker);

    if (std::strcmp(marker, "*") == 0)
    {
        alreadyWrapped = (leftRun % 2U) == 1U && (rightRun % 2U) == 1U;
        removeCount = 1U;
    }
    else if (std::strcmp(marker, "**") == 0)
    {
        alreadyWrapped = leftRun >= 2U && rightRun >= 2U;
        removeCount = 2U;
    }
    else
    {
        alreadyWrapped = leftRun >= removeCount && rightRun >= removeCount;
    }

    if (alreadyWrapped)
    {
        text.erase(static_cast<size_t>(last), removeCount);
        text.erase(static_cast<size_t>(first) - removeCount, removeCount);
        state.start = first - static_cast<int>(removeCount);
        state.end = last - static_cast<int>(removeCount);
    }
    else
    {
        text.insert(static_cast<size_t>(last), marker);
        text.insert(static_cast<size_t>(first), marker);
        state.start = first + static_cast<int>(removeCount);
        state.end = last + static_cast<int>(removeCount);
    }
}

static void DrawAnimatedColorPickerPanel(const char* id, float color[3], const char* title,
    float* rememberColor);

static void DrawColorPickerToggle(const char* id, float color[3])
{
    const std::string key = id ? id : "colorPicker";
    ColorPickerUiState& state = g_colorPickerStates[key];
    ImGui::PushID(id);

    const ImVec2 size(25.0f, 23.0f);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton("##colorButton", size);
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 q(p.x + size.x, p.y + size.y);
    state.triggerMin = p;
    state.triggerMax = q;
    state.anchor = p;

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec4 accent = WSUI::AccentColor();
    const ImU32 selected = IM_COL32(ColorChannelToInt(color[0]),
        ColorChannelToInt(color[1]), ColorChannelToInt(color[2]), 255);
    draw->AddRectFilled(p, q, IM_COL32(13, 19, 30, 245), 6.0f);
    draw->AddRectFilled(ImVec2(p.x + 3.0f, p.y + 3.0f),
        ImVec2(q.x - 3.0f, q.y - 3.0f), selected, 4.0f);
    draw->AddRect(p, q, ImGui::ColorConvertFloat4ToU32(ImVec4(
        accent.x, accent.y, accent.z, hovered || state.open ? 0.78f : 0.40f)), 6.0f, 0, 1.0f);
    draw->AddLine(ImVec2(p.x + 5.0f, p.y + 4.0f), ImVec2(q.x - 5.0f, p.y + 4.0f),
        IM_COL32(255, 255, 255, 50), 1.0f);

    if (clicked)
        state.open = !state.open;
    if (hovered)
        ImGui::SetTooltip("Choose colour");
    ImGui::PopID();
}

struct ToolbarLayout
{
    float maxX = 0.0f;
    float lineRight = 0.0f;
    bool hasItem = false;
};

static void BeginToolbarLayout(ToolbarLayout& layout)
{
    const ImVec2 cursor = ImGui::GetCursorScreenPos();
    layout.maxX = cursor.x + ImGui::GetContentRegionAvail().x;
    layout.lineRight = cursor.x;
    layout.hasItem = false;
}

static void ToolbarPlaceItem(ToolbarLayout& layout, float width, float gap = 4.0f)
{
    if (!layout.hasItem)
        return;

    if (layout.lineRight + gap + width > layout.maxX)
    {
        ImGui::NewLine();
        layout.hasItem = false;
    }
    else
    {
        ImGui::SameLine(0.0f, gap);
    }
}

static void ToolbarFinishItem(ToolbarLayout& layout)
{
    layout.lineRight = ImGui::GetItemRectMax().x;
    layout.hasItem = true;
}

static void DrawTextFormattingToolbar(const char* id, ImGuiID selectionId,
    std::string* stringValue, char* fixedBuffer, size_t fixedBufferSize)
{
    struct FormatAction { const char* label; const char* marker; float width; };
    static const FormatAction actions[] = {
        { "B", "**", 25.0f },{ "I", "*", 25.0f },
        { "U", "__", 25.0f },{ "S", "~~", 25.0f },
        { "Spoiler", "||", 57.0f },{ "Code", "`", 46.0f }
    };

    const std::string currentText = stringValue ? *stringValue :
        ((fixedBuffer && fixedBufferSize > 0) ? std::string(fixedBuffer) : std::string());
    ToolbarLayout layout;
    BeginToolbarLayout(layout);

    ImGui::PushID(id);
    for (const FormatAction& action : actions)
    {
        ToolbarPlaceItem(layout, action.width);
        const bool selected = IsSelectionFormatted(currentText, selectionId, action.marker);
        if (WSUI::StyleChip(action.label, selected, action.width))
        {
            if (stringValue)
            {
                ApplyMarkdownToSelection(*stringValue, selectionId, action.marker);
            }
            else if (fixedBuffer && fixedBufferSize > 0)
            {
                std::string value(fixedBuffer);
                const size_t markerBytes = std::strlen(action.marker) * 2U;
                if (value.size() + markerBytes + 1U > fixedBufferSize)
                {
                    SetStatus("There is not enough room to add formatting markers.");
                }
                else
                {
                    ApplyMarkdownToSelection(value, selectionId, action.marker);
                    CopyText(fixedBuffer, fixedBufferSize, value.c_str());
                }
            }
        }
        if (ImGui::IsItemHovered())
        {
            if (std::strcmp(action.label, "B") == 0) ImGui::SetTooltip("Bold selected text");
            else if (std::strcmp(action.label, "I") == 0) ImGui::SetTooltip("Italic selected text");
            else if (std::strcmp(action.label, "U") == 0) ImGui::SetTooltip("Underline selected text");
            else if (std::strcmp(action.label, "S") == 0) ImGui::SetTooltip("Strike selected text");
            else if (std::strcmp(action.label, "Spoiler") == 0) ImGui::SetTooltip("Hide selected text with a spoiler");
            else ImGui::SetTooltip("Inline code");
        }
        ToolbarFinishItem(layout);
    }
    ImGui::PopID();
}

static void DrawEmbedTextEditor(int embedIndex,
    const char* inputId, const char* hint, const char* toolbarId,
    bool multiline, float inputHeight, std::string& value)
{
    ImGui::TextDisabled("%s", hint);
    ImGui::PushItemWidth(-1.0f);
    const ImGuiID selectionId = ImGui::GetID(inputId);
    if (multiline)
        InputTextMultilineStringWithSelection(inputId, value, ImVec2(-1.0f, inputHeight));
    else
        InputTextStringWithSelection(inputId, hint, value);
    WSUI::DrawInputFocusGlow();
    ImGui::Spacing();
    DrawTextFormattingToolbar(toolbarId, selectionId, &value, nullptr, 0);
    ImGui::PopItemWidth();
}

static void DrawMessageTextEditor()
{
    ImGui::PushItemWidth(-1.0f);
    const ImGuiID selectionId = ImGui::GetID("##content");
    InputTextMultilineWithSelection("##content", g_contentBuf, sizeof(g_contentBuf), ImVec2(-1.0f, 84.0f));
    WSUI::DrawInputFocusGlow();
    ImGui::Spacing();
    DrawTextFormattingToolbar("messageFormat", selectionId, nullptr, g_contentBuf,
        sizeof(g_contentBuf));

    ImGui::SameLine(0.0f, 6.0f);
    if (WSUI::StyleChip("Bar", g_messageShowPreviewStripe, 42.0f))
        g_messageShowPreviewStripe = !g_messageShowPreviewStripe;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Show or hide the message accent bar");

    ImGui::SameLine(0.0f, 5.0f);
    DrawColorPickerToggle("messagePreviewColorPicker", g_messagePreviewColor);
    DrawAnimatedColorPickerPanel("messagePreviewColorPicker", g_messagePreviewColor,
        "Message colour", g_lastTextColor);

    ImGui::PopItemWidth();
}

static void DrawAnimatedColorPickerPanel(const char* id, float color[3], const char* title,
    float* rememberColor = nullptr)
{
    const std::string key = id ? id : "colorPicker";
    ColorPickerUiState& state = g_colorPickerStates[key];
    const ImGuiIO& io = ImGui::GetIO();
    const float dt = (std::min)(io.DeltaTime, 0.05f);
    const float target = state.open ? 1.0f : 0.0f;
    state.reveal += (target - state.reveal) * (1.0f - std::exp(-20.0f * dt));
    if (std::fabs(target - state.reveal) < 0.001f)
        state.reveal = target;

    const ImVec2 mouse = io.MousePos;
    const bool inTrigger = mouse.x >= state.triggerMin.x - 3.0f && mouse.x <= state.triggerMax.x + 3.0f &&
        mouse.y >= state.triggerMin.y - 3.0f && mouse.y <= state.triggerMax.y + 3.0f;
    const bool inPopup = mouse.x >= state.popupPos.x && mouse.x <= state.popupPos.x + state.popupSize.x &&
        mouse.y >= state.popupPos.y && mouse.y <= state.popupPos.y + state.popupSize.y;
    if (state.open && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !inTrigger && !inPopup)
        state.open = false;

    if (state.reveal <= 0.012f)
        return;

    // Увеличенный попап под большой пикер
    const ImVec2 popupSize(296.0f, 356.0f);
    const ImVec2 display = io.DisplaySize;
    float x = state.anchor.x - 4.0f;
    float y = state.anchor.y + 27.0f;
    if (y + popupSize.y > display.y - 10.0f)
        y = state.anchor.y - popupSize.y - 8.0f;
    x = (std::max)(8.0f, (std::min)(x, display.x - popupSize.x - 8.0f));
    y = (std::max)(8.0f, (std::min)(y, display.y - popupSize.y - 8.0f));

    const float scale = 0.94f + 0.06f * state.reveal;
    const ImVec2 animatedSize(popupSize.x * scale, popupSize.y * scale);
    const ImVec2 animatedPos(x, y + (1.0f - state.reveal) * 9.0f);
    state.popupPos = animatedPos;
    state.popupSize = animatedSize;

    char windowName[128]{};
    sprintf_s(windowName, "##ColorPopover_%s", key.c_str());
    ImGui::SetNextWindowPos(animatedPos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(animatedSize, ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.98f);

    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * state.reveal);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6.0f, 5.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 4.0f));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoFocusOnAppearing;
    if (!state.open)
        flags |= ImGuiWindowFlags_NoInputs;

    ImGui::Begin(windowName, nullptr, flags);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 winMin = ImGui::GetWindowPos();
    const ImVec2 winMax(winMin.x + ImGui::GetWindowSize().x, winMin.y + ImGui::GetWindowSize().y);
    const ImVec4 accent = WSUI::AccentColor();
    draw->AddRect(winMin, winMax, ImGui::ColorConvertFloat4ToU32(
        ImVec4(accent.x, accent.y, accent.z, 0.34f * state.reveal)), 10.0f, 0, 1.0f);

    ImGui::TextDisabled("%s", title ? title : "Color");
    ImGui::Spacing();
    if (state.open)
    {
        // Растягиваем пикер на всю ширину попапа
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::ColorPicker3("##colorPicker", color,
            ImGuiColorEditFlags_NoSidePreview |
            ImGuiColorEditFlags_NoLabel |
            ImGuiColorEditFlags_NoSmallPreview |
            ImGuiColorEditFlags_PickerHueBar |
            ImGuiColorEditFlags_DisplayRGB |
            ImGuiColorEditFlags_DisplayHex |
            ImGuiColorEditFlags_InputRGB) && rememberColor)
        {
            rememberColor[0] = color[0];
            rememberColor[1] = color[1];
            rememberColor[2] = color[2];
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(6);
}

// Text and JSON
static std::wstring Utf8ToWide(const std::string& value)
{
    if (value.empty())
        return L"";

    const int count = MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS, value.c_str(),
        static_cast<int>(value.size()), nullptr, 0);

    if (count <= 0)
        return L"";

    std::wstring result(static_cast<size_t>(count), L'\0');
    if (!MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS, value.c_str(),
        static_cast<int>(value.size()), &result[0], count))
    {
        return L"";
    }

    return result;
}

static std::string WideToUtf8(const std::wstring& value)
{
    if (value.empty())
        return "";

    const int count = WideCharToMultiByte(
        CP_UTF8, WC_ERR_INVALID_CHARS, value.c_str(), static_cast<int>(value.size()),
        nullptr, 0, nullptr, nullptr);
    if (count <= 0)
        return "";

    std::string result(static_cast<size_t>(count), '\0');
    if (!WideCharToMultiByte(
        CP_UTF8, WC_ERR_INVALID_CHARS, value.c_str(), static_cast<int>(value.size()),
        &result[0], count, nullptr, nullptr))
        return "";

    return result;
}

static std::string GetLowerExtension(const std::string& path)
{
    const size_t slash = path.find_last_of("/\\");
    const size_t dot = path.find_last_of('.');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash))
        return "";

    std::string extension = path.substr(dot);
    std::transform(extension.begin(), extension.end(), extension.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension;
}

static bool IsSupportedImagePath(const std::string& path)
{
    const std::string ext = GetLowerExtension(path);
    return ext == ".png" || ext == ".jpg" || ext == ".jpeg" ||
        ext == ".webp" || ext == ".gif";
}

static std::string GetImageMimeType(const std::string& path)
{
    const std::string ext = GetLowerExtension(path);
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".webp") return "image/webp";
    if (ext == ".gif") return "image/gif";
    return "image/png";
}

static std::string GetBaseFileName(const std::string& path)
{
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

static std::string MakeAttachmentFileName(size_t embedIndex, const std::string& path, const char* role)
{
    return "embed_" + std::to_string(embedIndex + 1) + "_" + role + GetLowerExtension(path);
}

static std::string MakeGalleryAttachmentFileName(size_t embedIndex, size_t imageIndex, const std::string& path)
{
    return "embed_" + std::to_string(embedIndex + 1) + "_image_" +
        std::to_string(imageIndex + 1) + GetLowerExtension(path);
}

static bool ReadFileBytes(const std::string& path, std::vector<char>& bytes, std::string& error)
{
    const std::wstring widePath = Utf8ToWide(path);
    if (widePath.empty())
    {
        error = "The selected image path is not valid UTF-8.";
        return false;
    }

    HANDLE file = CreateFileW(widePath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
    {
        error = std::string("Could not open image file: ") + GetBaseFileName(path);
        return false;
    }

    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0 || size.QuadPart > 20LL * 1024LL * 1024LL)
    {
        CloseHandle(file);
        error = "Each image must be between 1 byte and 20 MiB.";
        return false;
    }

    bytes.resize(static_cast<size_t>(size.QuadPart));
    size_t offset = 0;
    while (offset < bytes.size())
    {
        const DWORD chunk = static_cast<DWORD>((std::min)(bytes.size() - offset, static_cast<size_t>(1024 * 1024)));
        DWORD read = 0;
        if (!ReadFile(file, bytes.data() + offset, chunk, &read, nullptr) || read == 0)
        {
            CloseHandle(file);
            bytes.clear();
            error = std::string("Could not read image file: ") + GetBaseFileName(path);
            return false;
        }
        offset += read;
    }

    CloseHandle(file);
    return true;
}

static bool OpenImageFiles(HWND owner, std::vector<std::string>& selectedPaths)
{
    selectedPaths.clear();
    std::vector<wchar_t> fileNames(65536, L'\0');
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    static const wchar_t imageFilter[] =
        L"Image files (*.png;*.jpg;*.jpeg;*.webp;*.gif)\0*.png;*.jpg;*.jpeg;*.webp;*.gif\0"
        L"PNG files (*.png)\0*.png\0"
        L"JPEG files (*.jpg;*.jpeg)\0*.jpg;*.jpeg\0"
        L"WebP files (*.webp)\0*.webp\0"
        L"GIF files (*.gif)\0*.gif\0"
        L"All files (*.*)\0*.*\0\0";
    dialog.lpstrFilter = imageFilter;
    dialog.lpstrFile = fileNames.data();
    dialog.nMaxFile = static_cast<DWORD>(fileNames.size());
    dialog.nFilterIndex = 1;
    dialog.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST |
        OFN_NOCHANGEDIR | OFN_ALLOWMULTISELECT;
    dialog.lpstrTitle = L"Choose photos for this message";

    if (!GetOpenFileNameW(&dialog))
        return false;

    const std::wstring first(fileNames.data());
    if (first.empty())
        return false;

    const size_t firstEnd = first.size() + 1;
    if (firstEnd >= fileNames.size() || fileNames[firstEnd] == L'\0')
    {

        const std::string path = WideToUtf8(first);
        if (!path.empty() && IsSupportedImagePath(path))
            selectedPaths.push_back(path);
    }
    else
    {

        const std::wstring directory = first;
        size_t offset = firstEnd;
        while (offset < fileNames.size() && fileNames[offset] != L'\0')
        {
            const std::wstring filename(&fileNames[offset]);
            std::wstring fullPath = directory;
            if (!fullPath.empty() && fullPath.back() != L'\\' && fullPath.back() != L'/')
                fullPath += L'\\';
            fullPath += filename;

            const std::string path = WideToUtf8(fullPath);
            if (!path.empty() && IsSupportedImagePath(path))
                selectedPaths.push_back(path);
            offset += filename.size() + 1;
        }
    }

    if (selectedPaths.empty())
        SetStatus("Choose PNG, JPG, WEBP or GIF images.");
    return !selectedPaths.empty();
}

static bool OpenImageFile(HWND owner, std::string& selectedPath)
{
    std::vector<std::string> selected;
    if (!OpenImageFiles(owner, selected) || selected.empty())
        return false;
    selectedPath = selected.front();
    return true;
}

static PreviewTexture* GetPreviewTexture(const std::string& path)
{
    if (path.empty() || !g_pd3dDevice)
        return nullptr;

    for (PreviewTexture& item : g_previewTextures)
    {
        if (item.path == path)
        {
            item.lastUsedFrame = g_previewFrame;
            return &item;
        }
    }

    g_previewTextures.push_back({});
    PreviewTexture& entry = g_previewTextures.back();
    entry.path = path;
    entry.lastUsedFrame = g_previewFrame;

    const std::wstring widePath = Utf8ToWide(path);
    if (widePath.empty())
        return &entry;

    IWICImagingFactory* factory = nullptr;
    IWICBitmapDecoder* decoder = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICBitmapScaler* scaler = nullptr;
    IWICFormatConverter* converter = nullptr;

    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&factory));
    if (SUCCEEDED(hr))
        hr = factory->CreateDecoderFromFilename(widePath.c_str(), nullptr, GENERIC_READ,
            WICDecodeMetadataCacheOnLoad, &decoder);
    if (SUCCEEDED(hr))
        hr = decoder->GetFrame(0, &frame);

    UINT sourceWidth = 0, sourceHeight = 0;
    if (SUCCEEDED(hr))
        hr = frame->GetSize(&sourceWidth, &sourceHeight);

    IWICBitmapSource* bitmapSource = frame;
    if (SUCCEEDED(hr) && sourceWidth > 0 && sourceHeight > 0 &&
        (sourceWidth > 2048 || sourceHeight > 2048))
    {
        const double scale = (std::min)(2048.0 / static_cast<double>(sourceWidth),
            2048.0 / static_cast<double>(sourceHeight));
        const UINT scaledWidth = (std::max)(1U, static_cast<UINT>(sourceWidth * scale));
        const UINT scaledHeight = (std::max)(1U, static_cast<UINT>(sourceHeight * scale));
        hr = factory->CreateBitmapScaler(&scaler);
        if (SUCCEEDED(hr))
            hr = scaler->Initialize(frame, scaledWidth, scaledHeight, WICBitmapInterpolationModeFant);
        if (SUCCEEDED(hr))
            bitmapSource = scaler;
    }

    if (SUCCEEDED(hr))
        hr = factory->CreateFormatConverter(&converter);
    if (SUCCEEDED(hr))
        hr = converter->Initialize(bitmapSource, GUID_WICPixelFormat32bppRGBA,
            WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom);

    UINT width = 0, height = 0;
    if (SUCCEEDED(hr))
        hr = converter->GetSize(&width, &height);

    if (SUCCEEDED(hr) && width > 0 && height > 0 &&
        static_cast<uint64_t>(width) * static_cast<uint64_t>(height) <= 64ULL * 1024ULL * 1024ULL)
    {
        std::vector<BYTE> pixels(static_cast<size_t>(width) * height * 4);
        hr = converter->CopyPixels(nullptr, width * 4,
            static_cast<UINT>(pixels.size()), pixels.data());

        if (SUCCEEDED(hr))
        {
            D3D11_TEXTURE2D_DESC textureDesc{};
            textureDesc.Width = width;
            textureDesc.Height = height;
            textureDesc.MipLevels = 1;
            textureDesc.ArraySize = 1;
            textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            textureDesc.SampleDesc.Count = 1;
            textureDesc.Usage = D3D11_USAGE_IMMUTABLE;
            textureDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

            D3D11_SUBRESOURCE_DATA initialData{};
            initialData.pSysMem = pixels.data();
            initialData.SysMemPitch = width * 4;

            ID3D11Texture2D* texture = nullptr;
            hr = g_pd3dDevice->CreateTexture2D(&textureDesc, &initialData, &texture);
            if (SUCCEEDED(hr) && texture)
            {
                hr = g_pd3dDevice->CreateShaderResourceView(texture, nullptr, &entry.view);
                texture->Release();
                if (SUCCEEDED(hr))
                {
                    entry.width = width;
                    entry.height = height;
                }
            }
        }
    }

    if (converter) converter->Release();
    if (scaler) scaler->Release();
    if (frame) frame->Release();
    if (decoder) decoder->Release();
    if (factory) factory->Release();
    return &entry;
}

static void PurgeUnusedPreviewTextures()
{
    if (g_previewTextures.size() <= 20)
        return;

    for (auto it = g_previewTextures.begin(); it != g_previewTextures.end();)
    {
        if (g_previewFrame > it->lastUsedFrame + 5)
        {
            if (it->view)
                it->view->Release();
            it = g_previewTextures.erase(it);
        }
        else
        {
            ++it;
        }
    }
}

static void ClearPreviewTextures()
{
    for (PreviewTexture& item : g_previewTextures)
    {
        if (item.view)
        {
            item.view->Release();
            item.view = nullptr;
        }
    }
    g_previewTextures.clear();
}

static ImVec2 FitPreviewImage(const PreviewTexture* texture, float maxWidth, float maxHeight)
{
    if (!texture || !texture->view || texture->width == 0 || texture->height == 0)
        return ImVec2(0.0f, 0.0f);

    const float scale = (std::min)(1.0f, (std::min)(
        maxWidth / static_cast<float>(texture->width),
        maxHeight / static_cast<float>(texture->height)));
    return ImVec2(texture->width * scale, texture->height * scale);
}

static void DrawPreviewImageRounded(ID3D11ShaderResourceView* view, const ImVec2& size,
    float rounding = 8.0f, float reveal = 1.0f)
{
    if (!view || size.x <= 0.0f || size.y <= 0.0f)
        return;

    const ImVec2 p = ImGui::GetCursorScreenPos();
    const ImVec2 q(p.x + size.x, p.y + size.y);
    const float alpha = (std::max)(0.0f, (std::min)(1.0f, reveal)) * ImGui::GetStyle().Alpha;
#if defined(IMGUI_VERSION_NUM) && IMGUI_VERSION_NUM >= 18900
    ImGui::Dummy(size);
    ImGui::GetWindowDrawList()->AddImageRounded(
        (ImTextureID)(intptr_t)view, p, q, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
        ImGui::ColorConvertFloat4ToU32(ImVec4(1.0f, 1.0f, 1.0f, alpha)), rounding);
#else
    ImGui::Image((ImTextureID)(intptr_t)view, size,
        ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), ImVec4(1.0f, 1.0f, 1.0f, alpha));

    ImDrawList* draw = ImGui::GetWindowDrawList();
    ImVec4 mask = ImGui::GetStyle().Colors[ImGuiCol_ChildBg];
    mask.w *= ImGui::GetStyle().Alpha;
    const ImU32 maskColor = ImGui::ColorConvertFloat4ToU32(mask);
    const float r = (std::min)(rounding, (std::min)(size.x, size.y) * 0.5f);
    draw->PathClear(); draw->PathLineTo(p); draw->PathLineTo(ImVec2(p.x + r, p.y));
    draw->PathArcTo(ImVec2(p.x + r, p.y + r), r, -1.5707963f, -3.1415926f, 8); draw->PathLineTo(p); draw->PathFillConvex(maskColor);
    draw->PathClear(); draw->PathLineTo(ImVec2(q.x - r, p.y)); draw->PathLineTo(ImVec2(q.x, p.y)); draw->PathLineTo(ImVec2(q.x, p.y + r));
    draw->PathArcTo(ImVec2(q.x - r, p.y + r), r, 0.0f, -1.5707963f, 8); draw->PathFillConvex(maskColor);
    draw->PathClear(); draw->PathLineTo(ImVec2(q.x, q.y - r)); draw->PathLineTo(q); draw->PathLineTo(ImVec2(q.x - r, q.y));
    draw->PathArcTo(ImVec2(q.x - r, q.y - r), r, 1.5707963f, 0.0f, 8); draw->PathFillConvex(maskColor);
    draw->PathClear(); draw->PathLineTo(ImVec2(p.x + r, q.y)); draw->PathLineTo(ImVec2(p.x, q.y)); draw->PathLineTo(ImVec2(p.x, q.y - r));
    draw->PathArcTo(ImVec2(p.x + r, q.y - r), r, 3.1415926f, 1.5707963f, 8); draw->PathFillConvex(maskColor);
#endif
    ImGui::GetWindowDrawList()->AddRect(p, q,
        ImGui::ColorConvertFloat4ToU32(ImVec4(0.68f, 0.78f, 0.94f, 0.16f * alpha)), rounding, 0, 1.0f);
}

static float GetImageReveal(const std::string& path)
{
    static std::unordered_map<std::string, float> values;
    float& value = values[path];
    const float dt = (std::min)(ImGui::GetIO().DeltaTime, 0.05f);
    value += (1.0f - value) * (1.0f - std::exp(-10.0f * dt));
    return value;
}

static std::string EscapeJson(const std::string& value)
{
    std::string out;
    out.reserve(value.size() + 16);

    for (unsigned char c : value)
    {
        switch (c)
        {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20)
            {
                char escaped[7]{};
                sprintf_s(escaped, sizeof(escaped), "\\u%04x", static_cast<unsigned int>(c));
                out += escaped;
            }
            else
            {

                out += static_cast<char>(c);
            }
            break;
        }
    }

    return out;
}

static size_t CountUtf8Characters(const char* text)
{
    if (!text)
        return 0;

    size_t count = 0;
    for (const unsigned char* p = reinterpret_cast<const unsigned char*>(text); *p; ++p)
    {
        if ((*p & 0xC0) != 0x80)
            ++count;
    }
    return count;
}

static int ColorChannelToInt(float channel)
{
    channel = (std::max)(0.0f, (std::min)(1.0f, channel));
    return static_cast<int>(channel * 255.0f + 0.5f);
}

static int GetDiscordColor(const EmbedData& embed)
{
    const int r = ColorChannelToInt(embed.color[0]);
    const int g = ColorChannelToInt(embed.color[1]);
    const int b = ColorChannelToInt(embed.color[2]);
    return (r << 16) | (g << 8) | b;
}

static bool HasEmbedData(const EmbedData& e)
{
    return !e.title.empty() ||
        !e.description.empty() ||
        !e.imageUrl.empty() ||
        !e.thumbUrl.empty() ||
        !e.imageFilePaths.empty() ||
        !e.thumbFilePath.empty() ||
        !e.footerText.empty() ||
        !e.fields.empty();
}

static size_t CountSelectedImageUploads(const std::vector<EmbedData>& embeds)
{
    size_t count = 0;
    for (const EmbedData& embed : embeds)
    {
        count += embed.imageFilePaths.size();
        if (!embed.thumbFilePath.empty()) ++count;
    }
    return count;
}

static size_t CountPayloadEmbedObjects(const std::vector<EmbedData>& embeds)
{
    size_t count = 0;
    for (const EmbedData& embed : embeds)
    {
        if (!HasEmbedData(embed) || !embed.showColorStripe) continue;
        ++count;
        if (embed.imageFilePaths.size() > 1)
            count += embed.imageFilePaths.size() - 1;
    }
    return count;
}

struct UploadFile
{
    std::string filename;
    std::string mimeType;
    std::string path;
    std::vector<char> bytes;
};

static std::vector<UploadFile> BuildUploadFileList(const std::vector<EmbedData>& embeds)
{
    std::vector<UploadFile> uploads;
    for (size_t i = 0; i < embeds.size(); ++i)
    {
        const EmbedData& e = embeds[i];
        for (size_t imageIndex = 0; imageIndex < e.imageFilePaths.size(); ++imageIndex)
        {
            const std::string& imagePath = e.imageFilePaths[imageIndex];
            UploadFile file;
            file.filename = MakeGalleryAttachmentFileName(i, imageIndex, imagePath);
            file.mimeType = GetImageMimeType(imagePath);
            file.path = imagePath;
            uploads.push_back(std::move(file));
        }
        if (!e.thumbFilePath.empty())
        {
            UploadFile file;
            file.filename = MakeAttachmentFileName(i, e.thumbFilePath, "thumbnail");
            file.mimeType = GetImageMimeType(e.thumbFilePath);
            file.path = e.thumbFilePath;
            uploads.push_back(std::move(file));
        }
    }
    return uploads;
}

static void AppendPlainMessageEmbed(std::string& message, const EmbedData& e)
{
    const auto appendLine = [&](const std::string& line)
        {
            if (line.empty()) return;
            if (!message.empty()) message += "\n";
            message += line;
        };

    if (!e.title.empty())
        appendLine("**" + e.title + "**");
    if (!e.description.empty())
        appendLine(e.description);

    for (const EmbedField& field : e.fields)
    {
        if (field.name[0]) appendLine("**" + std::string(field.name) + "**");
        if (field.value[0]) appendLine(field.value);
    }

    if (!e.footerText.empty())
        appendLine("-# " + e.footerText);

    // Angle brackets suppress Discord's automatic link-preview embed.
    if (!e.imageUrl.empty()) appendLine("<" + e.imageUrl + ">");
    if (!e.thumbUrl.empty()) appendLine("<" + e.thumbUrl + ">");
}

static std::string BuildPayload(
    const std::string& content,
    const std::vector<EmbedData>& embeds,
    const std::vector<UploadFile>& uploads)
{
    std::string messageContent = content;
    std::string body;
    std::vector<std::string> embedObjects;
    embedObjects.reserve(MAX_EMBEDS);

    for (size_t embedIndex = 0; embedIndex < embeds.size(); ++embedIndex)
    {
        const EmbedData& e = embeds[embedIndex];
        if (!HasEmbedData(e))
            continue;

        // Bar OFF means this block is sent as ordinary message content, not an Embed.
        if (!e.showColorStripe)
        {
            AppendPlainMessageEmbed(messageContent, e);
            continue;
        }

        std::string object = "{";
        bool firstProperty = true;
        const auto add = [&](const char* key, const std::string& value, bool raw = false)
            {
                if (!firstProperty)
                    object += ",";
                firstProperty = false;
                object += "\"";
                object += key;
                object += "\":";
                if (raw)
                    object += value;
                else
                    object += "\"" + EscapeJson(value) + "\"";
            };

        if (!e.title.empty())       add("title", e.title);
        if (!e.description.empty()) add("description", e.description);
        if (e.showColorStripe)
            add("color", std::to_string(GetDiscordColor(e)), true);

        if (!e.fields.empty())
        {
            std::string fields = "[";
            bool firstField = true;
            for (const EmbedField& field : e.fields)
            {
                if (!firstField) fields += ",";
                firstField = false;
                fields += "{\"name\":\"" + EscapeJson(field.name) +
                    "\",\"value\":\"" + EscapeJson(field.value) +
                    "\",\"inline\":" + (field.inlineMode ? "true" : "false") + "}";
            }
            fields += "]";
            add("fields", fields, true);
        }

        const std::string imageUrl = !e.imageFilePaths.empty()
            ? "attachment://" + MakeGalleryAttachmentFileName(embedIndex, 0, e.imageFilePaths[0])
            : e.imageUrl;
        const std::string thumbnailUrl = !e.thumbFilePath.empty()
            ? "attachment://" + MakeAttachmentFileName(embedIndex, e.thumbFilePath, "thumbnail")
            : e.thumbUrl;
        if (!imageUrl.empty())
            add("image", std::string("{\"url\":\"") + EscapeJson(imageUrl) + "\"}", true);
        if (!thumbnailUrl.empty())
            add("thumbnail", std::string("{\"url\":\"") + EscapeJson(thumbnailUrl) + "\"}", true);

        if (!e.footerText.empty())
        {
            std::string footer = "{\"text\":\"" + EscapeJson(e.footerText) + "\"";
            if (!e.footerIcon.empty())
                footer += ",\"icon_url\":\"" + EscapeJson(e.footerIcon) + "\"";
            footer += "}";
            add("footer", footer, true);
        }
        object += "}";
        embedObjects.push_back(std::move(object));

        for (size_t imageIndex = 1; imageIndex < e.imageFilePaths.size(); ++imageIndex)
        {
            const std::string galleryUrl = "attachment://" +
                MakeGalleryAttachmentFileName(embedIndex, imageIndex, e.imageFilePaths[imageIndex]);
            std::string galleryEmbed = "{";
            if (e.showColorStripe)
                galleryEmbed += "\"color\":" + std::to_string(GetDiscordColor(e)) + ",";
            galleryEmbed += "\"image\":{\"url\":\"" + EscapeJson(galleryUrl) + "\"}}";
            embedObjects.push_back(std::move(galleryEmbed));
        }
    }

    body = "{\"content\":\"" + EscapeJson(messageContent) + "\"";

    if (!embedObjects.empty())
    {
        body += ",\"embeds\":[";
        for (size_t i = 0; i < embedObjects.size(); ++i)
        {
            if (i) body += ",";
            body += embedObjects[i];
        }
        body += "]";
    }

    if (!uploads.empty())
    {
        body += ",\"attachments\":[";
        for (size_t i = 0; i < uploads.size(); ++i)
        {
            if (i) body += ",";
            body += "{\"id\":" + std::to_string(i) +
                ",\"filename\":\"" + EscapeJson(uploads[i].filename) + "\"}";
        }
        body += "]";
    }

    body += "}";
    return body;
}

static std::string BuildPayload(const std::string& content, const std::vector<EmbedData>& embeds)
{
    const std::vector<UploadFile> uploads = BuildUploadFileList(embeds);
    return BuildPayload(content, embeds, uploads);
}

static std::string BuildMultipartBody(
    const std::string& payload,
    const std::vector<UploadFile>& uploads,
    const std::string& boundary)
{
    std::string body;
    body.reserve(payload.size() + 1024);

    for (size_t i = 0; i < uploads.size(); ++i)
    {
        const UploadFile& file = uploads[i];
        body += "--" + boundary + "\r\n";
        body += "Content-Disposition: form-data; name=\"files[" + std::to_string(i) + "]\"; filename=\"" + file.filename + "\"\r\n";
        body += "Content-Type: " + file.mimeType + "\r\n\r\n";
        body.append(file.bytes.data(), file.bytes.size());
        body += "\r\n";
    }

    body += "--" + boundary + "\r\n";
    body += "Content-Disposition: form-data; name=\"payload_json\"\r\n";
    body += "Content-Type: application/json; charset=utf-8\r\n\r\n";
    body += payload;
    body += "\r\n--" + boundary + "--\r\n";
    return body;
}

static bool IsHttpUrl(const std::string& value)
{
    if (value.empty())
        return true;

    const bool hasHttp = value.rfind("http://", 0) == 0;
    const bool hasHttps = value.rfind("https://", 0) == 0;
    if (!hasHttp && !hasHttps)
        return false;

    const size_t schemeEnd = value.find("://");
    const size_t hostStart = (schemeEnd == std::string::npos) ? 0 : schemeEnd + 3;
    const size_t hostEnd = value.find_first_of("/?#", hostStart);
    const size_t hostLength = (hostEnd == std::string::npos ? value.size() : hostEnd) - hostStart;
    if (hostLength == 0)
        return false;

    for (unsigned char c : value)
    {
        if (c <= 0x20 || c == 0x7F)
            return false;
    }
    return true;
}

static std::string ValidateMessage(const std::string& content, const std::vector<EmbedData>& embeds)
{
    std::string plainMessageContent = content;
    for (const EmbedData& embed : embeds)
    {
        if (HasEmbedData(embed) && !embed.showColorStripe)
            AppendPlainMessageEmbed(plainMessageContent, embed);
    }
    if (CountUtf8Characters(plainMessageContent.c_str()) > 2000)
        return "Ordinary message content (including blocks with Bar disabled) exceeds Discord's 2000-character limit.";

    if (embeds.size() > MAX_EMBEDS)
        return "A message can contain at most 10 embeds.";
    if (CountPayloadEmbedObjects(embeds) > MAX_EMBEDS)
        return "The selected photos would create more than 10 Discord embeds. Remove a few photos or embeds.";

    size_t totalEmbedText = 0;
    bool hasAnyContent = !content.empty();

    for (size_t i = 0; i < embeds.size(); ++i)
    {
        const EmbedData& e = embeds[i];
        if (!HasEmbedData(e))
            continue;

        hasAnyContent = true;
        if (CountUtf8Characters(e.title.c_str()) > 256)
            return std::string("Embed ") + std::to_string(i + 1) + ": title exceeds 256 characters.";
        if (CountUtf8Characters(e.description.c_str()) > 4096)
            return std::string("Embed ") + std::to_string(i + 1) + ": description exceeds 4096 characters.";
        if (CountUtf8Characters(e.footerText.c_str()) > 2048)
            return std::string("Embed ") + std::to_string(i + 1) + ": footer exceeds 2048 characters.";
        if (e.fields.size() > MAX_FIELDS)
            return std::string("Embed ") + std::to_string(i + 1) + ": maximum is 25 fields.";

        const auto checkUrl = [&](const std::string& value, const char* fieldName) -> std::string
            {
                if (!value.empty() && !IsHttpUrl(value))
                    return std::string("Embed ") + std::to_string(i + 1) + ": " + fieldName + " must be a complete http:// or https:// URL.";
                return "";
            };
        std::string urlError;
        if (!(urlError = checkUrl(e.imageUrl, "Image url")).empty()) return urlError;
        if (!(urlError = checkUrl(e.thumbUrl, "Thumbnail url")).empty()) return urlError;
        if (!(urlError = checkUrl(e.footerIcon, "Footer icon url")).empty()) return urlError;

        if (e.showColorStripe)
        {
            totalEmbedText += CountUtf8Characters(e.title.c_str());
            totalEmbedText += CountUtf8Characters(e.description.c_str());
            totalEmbedText += CountUtf8Characters(e.footerText.c_str());
        }

        for (size_t fieldIndex = 0; fieldIndex < e.fields.size(); ++fieldIndex)
        {
            const EmbedField& field = e.fields[fieldIndex];
            const size_t nameLength = CountUtf8Characters(field.name);
            const size_t valueLength = CountUtf8Characters(field.value);
            if (nameLength == 0 || valueLength == 0)
                return std::string("Embed ") + std::to_string(i + 1) + ", field " + std::to_string(fieldIndex + 1) + ": name and value are required.";
            if (nameLength > 256)
                return std::string("Embed ") + std::to_string(i + 1) + ", field " + std::to_string(fieldIndex + 1) + ": name exceeds 256 characters.";
            if (valueLength > 1024)
                return std::string("Embed ") + std::to_string(i + 1) + ", field " + std::to_string(fieldIndex + 1) + ": value exceeds 1024 characters.";

            if (e.showColorStripe)
                totalEmbedText += nameLength + valueLength;
        }
    }

    const std::vector<UploadFile> uploads = BuildUploadFileList(embeds);
    if (uploads.size() > 10)
        return "A message can contain up to 10 uploaded files. Remove a few photos or thumbnails.";

    for (const UploadFile& file : uploads)
    {
        if (!IsSupportedImagePath(file.path))
            return std::string("Unsupported image type: ") + GetBaseFileName(file.path) + ". Use PNG, JPG, WEBP or GIF.";
        const std::wstring widePath = Utf8ToWide(file.path);
        WIN32_FILE_ATTRIBUTE_DATA attributes{};
        if (widePath.empty() || !GetFileAttributesExW(widePath.c_str(), GetFileExInfoStandard, &attributes))
            return std::string("Image file not found: ") + GetBaseFileName(file.path);
        ULARGE_INTEGER fileSize{};
        fileSize.HighPart = attributes.nFileSizeHigh;
        fileSize.LowPart = attributes.nFileSizeLow;
        if (fileSize.QuadPart == 0 || fileSize.QuadPart > 20ULL * 1024ULL * 1024ULL)
            return std::string("Image must be between 1 byte and 20 MiB: ") + GetBaseFileName(file.path);
    }

    if (totalEmbedText > 6000)
        return "Combined text across all embeds exceeds Discord's 6000-character limit.";

    if (!hasAnyContent)
        return "Nothing to send. Add message text or at least one Embed.";

    return "";
}

static std::string ReadHttpResponseBody(HINTERNET request)
{
    std::string body;
    constexpr size_t MAX_RESPONSE_BODY = 8192;

    while (body.size() < MAX_RESPONSE_BODY)
    {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request, &available) || available == 0)
            break;

        const DWORD remaining = static_cast<DWORD>(MAX_RESPONSE_BODY - body.size());
        const DWORD toRead = (std::min)(available, remaining);
        std::vector<char> buffer(static_cast<size_t>(toRead));
        DWORD bytesRead = 0;
        if (!WinHttpReadData(request, buffer.data(), toRead, &bytesRead) || bytesRead == 0)
            break;

        body.append(buffer.data(), bytesRead);
    }

    return body;
}

static std::string MakeSingleLine(const std::string& value)
{
    std::string result;
    result.reserve(value.size());
    for (unsigned char c : value)
    {
        if (c == '\r' || c == '\n' || c == '\t')
            result += ' ';
        else if (c >= 0x20)
            result += static_cast<char>(c);
    }
    return result;
}

static bool HttpGetBytes(const std::string& url, std::string& response, DWORD& statusCode,
    size_t maxBytes = 6U * 1024U * 1024U)
{
    response.clear();
    statusCode = 0;
    const std::wstring wideUrl = Utf8ToWide(url);
    if (wideUrl.empty())
        return false;

    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwSchemeLength = static_cast<DWORD>(-1);
    parts.dwHostNameLength = static_cast<DWORD>(-1);
    parts.dwUrlPathLength = static_cast<DWORD>(-1);
    parts.dwExtraInfoLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(wideUrl.c_str(), static_cast<DWORD>(wideUrl.size()), 0, &parts) ||
        parts.nScheme != INTERNET_SCHEME_HTTPS || !parts.lpszHostName || parts.dwHostNameLength == 0)
        return false;

    const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    std::wstring requestPath = L"/";
    if (parts.lpszUrlPath && parts.dwUrlPathLength > 0)
        requestPath.assign(parts.lpszUrlPath, parts.dwUrlPathLength);
    if (parts.lpszExtraInfo && parts.dwExtraInfoLength > 0)
        requestPath.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    const size_t fragment = requestPath.find(L'#');
    if (fragment != std::wstring::npos)
        requestPath.erase(fragment);

    HINTERNET session = WinHttpOpen(L"WebhookStudio/2.1", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session)
        return false;
    WinHttpSetTimeouts(session, 3000, 3000, 5000, 5000);

    HINTERNET connection = WinHttpConnect(session, host.c_str(), parts.nPort, 0);
    if (!connection)
    {
        WinHttpCloseHandle(session);
        return false;
    }

    HINTERNET request = WinHttpOpenRequest(connection, L"GET", requestPath.c_str(), nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!request)
    {
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
        return false;
    }

    BOOL ok = WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
        nullptr, 0, 0, 0);
    if (ok)
        ok = WinHttpReceiveResponse(request, nullptr);

    if (ok)
    {
        DWORD statusSize = sizeof(statusCode);
        WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);
    }

    if (ok && statusCode >= 200 && statusCode < 300)
    {
        while (response.size() < maxBytes)
        {
            DWORD available = 0;
            if (!WinHttpQueryDataAvailable(request, &available) || available == 0)
                break;
            const DWORD remaining = static_cast<DWORD>((std::min)(maxBytes - response.size(),
                static_cast<size_t>(0xFFFFFFFF)));
            const DWORD toRead = (std::min)(available, remaining);
            if (toRead == 0) break;
            std::vector<char> chunk(static_cast<size_t>(toRead));
            DWORD read = 0;
            if (!WinHttpReadData(request, chunk.data(), toRead, &read) || read == 0)
                break;
            response.append(chunk.data(), read);
        }
    }
    else
    {
        ok = FALSE;
    }

    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return ok != FALSE;
}

static void AppendUtf8Codepoint(std::string& output, uint32_t codepoint)
{
    if (codepoint <= 0x7Fu)
    {
        output.push_back(static_cast<char>(codepoint));
    }
    else if (codepoint <= 0x7FFu)
    {
        output.push_back(static_cast<char>(0xC0u | (codepoint >> 6)));
        output.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    }
    else if (codepoint <= 0xFFFFu)
    {
        output.push_back(static_cast<char>(0xE0u | (codepoint >> 12)));
        output.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
        output.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    }
    else if (codepoint <= 0x10FFFFu)
    {
        output.push_back(static_cast<char>(0xF0u | (codepoint >> 18)));
        output.push_back(static_cast<char>(0x80u | ((codepoint >> 12) & 0x3Fu)));
        output.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3Fu)));
        output.push_back(static_cast<char>(0x80u | (codepoint & 0x3Fu)));
    }
    else
    {
        AppendUtf8Codepoint(output, 0xFFFDu);
    }
}

static bool ReadJsonHex4(const std::string& json, size_t& pos, uint32_t& value)
{
    if (pos + 4 > json.size())
        return false;

    value = 0;
    for (int i = 0; i < 4; ++i)
    {
        const unsigned char c = static_cast<unsigned char>(json[pos++]);
        value <<= 4;
        if (c >= '0' && c <= '9') value |= static_cast<uint32_t>(c - '0');
        else if (c >= 'a' && c <= 'f') value |= static_cast<uint32_t>(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') value |= static_cast<uint32_t>(c - 'A' + 10);
        else return false;
    }
    return true;
}

static std::string JsonStringField(const std::string& json, const char* key, bool& found)
{
    found = false;
    if (!key || !key[0])
        return {};

    const std::string needle = std::string("\"") + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos)
        return {};

    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos)
        return {};
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos])))
        ++pos;

    if (json.compare(pos, 4, "null") == 0)
    {
        found = true;
        return {};
    }
    if (pos >= json.size() || json[pos] != '"')
        return {};

    ++pos;
    std::string value;
    bool closed = false;
    while (pos < json.size())
    {
        const unsigned char c = static_cast<unsigned char>(json[pos++]);
        if (c == '"')
        {
            closed = true;
            break;
        }

        if (c != '\\')
        {
            value.push_back(static_cast<char>(c));
            continue;
        }
        if (pos >= json.size())
            return {};

        const char escaped = json[pos++];
        switch (escaped)
        {
        case '"': value.push_back('"'); break;
        case '\\': value.push_back('\\'); break;
        case '/': value.push_back('/'); break;
        case 'b': value.push_back('\b'); break;
        case 'f': value.push_back('\f'); break;
        case 'n': value.push_back('\n'); break;
        case 'r': value.push_back('\r'); break;
        case 't': value.push_back('\t'); break;
        case 'u':
        {
            uint32_t codepoint = 0;
            if (!ReadJsonHex4(json, pos, codepoint))
                return {};

            if (codepoint >= 0xD800u && codepoint <= 0xDBFFu)
            {
                if (pos + 2 <= json.size() && json[pos] == '\\' && json[pos + 1] == 'u')
                {
                    size_t lowPos = pos + 2;
                    uint32_t low = 0;
                    if (ReadJsonHex4(json, lowPos, low) && low >= 0xDC00u && low <= 0xDFFFu)
                    {
                        codepoint = 0x10000u + (((codepoint - 0xD800u) << 10) | (low - 0xDC00u));
                        pos = lowPos;
                    }
                    else
                    {
                        codepoint = 0xFFFDu;
                    }
                }
                else
                {
                    codepoint = 0xFFFDu;
                }
            }
            else if (codepoint >= 0xDC00u && codepoint <= 0xDFFFu)
            {
                codepoint = 0xFFFDu;
            }

            AppendUtf8Codepoint(value, codepoint);
            break;
        }
        default:
            value.push_back(escaped);
            break;
        }
    }

    if (!closed)
        return {};

    found = true;
    return value;
}

static std::string WriteTempImageFile(const std::string& bytes, const wchar_t* extension)
{
    if (bytes.empty() || bytes.size() > 6U * 1024U * 1024U)
        return {};
    wchar_t tempDirectory[MAX_PATH]{};
    wchar_t tempFile[MAX_PATH]{};
    const DWORD dirLength = GetTempPathW(MAX_PATH, tempDirectory);
    if (dirLength == 0 || dirLength >= MAX_PATH || !GetTempFileNameW(tempDirectory, L"wbs", 0, tempFile))
        return {};

    HANDLE file = CreateFileW(tempFile, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
        FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (file == INVALID_HANDLE_VALUE)
    {
        DeleteFileW(tempFile);
        return {};
    }

    size_t offset = 0;
    bool ok = true;
    while (offset < bytes.size())
    {
        const DWORD chunk = static_cast<DWORD>((std::min)(bytes.size() - offset,
            static_cast<size_t>(1024U * 1024U)));
        DWORD written = 0;
        if (!WriteFile(file, bytes.data() + offset, chunk, &written, nullptr) || written == 0)
        {
            ok = false;
            break;
        }
        offset += written;
    }
    CloseHandle(file);
    if (!ok)
    {
        DeleteFileW(tempFile);
        return {};
    }

    std::wstring finalPath(tempFile);
    const size_t dot = finalPath.find_last_of(L'.');
    if (dot != std::wstring::npos && extension && extension[0])
    {
        finalPath.erase(dot);
        finalPath += extension;
        if (!MoveFileExW(tempFile, finalPath.c_str(), MOVEFILE_REPLACE_EXISTING))
        {
            DeleteFileW(tempFile);
            return {};
        }
    }
    return WideToUtf8(finalPath);
}

static void FetchWebhookProfile(const std::string& webhookUrl, uint64_t generation)
{
    std::string json;
    DWORD status = 0;
    const bool ok = HttpGetBytes(webhookUrl, json, status, 64U * 1024U);
    std::string displayName = "Webhook";
    std::string avatarPath;

    if (ok)
    {
        bool nameFound = false, idFound = false, avatarFound = false;
        const std::string name = JsonStringField(json, "name", nameFound);
        const std::string id = JsonStringField(json, "id", idFound);
        const std::string avatar = JsonStringField(json, "avatar", avatarFound);
        if (nameFound && !name.empty())
            displayName = name;

        if (idFound && !id.empty() && avatarFound && !avatar.empty())
        {
            const bool animated = avatar.rfind("a_", 0) == 0;
            const std::string extension = animated ? ".gif" : ".png";
            const std::string avatarUrl = "https://cdn.discordapp.com/avatars/" + id + "/" +
                avatar + extension + "?size=128";
            std::string imageBytes;
            DWORD imageStatus = 0;
            if (HttpGetBytes(avatarUrl, imageBytes, imageStatus))
                avatarPath = WriteTempImageFile(imageBytes, animated ? L".gif" : L".png");
        }
    }

    if (generation == g_webhookProfileGeneration.load())
    {
        {
            std::unique_lock<std::mutex> profileLock(g_webhookProfileMutex);
            g_webhookDisplayName = ok ? displayName : "Webhook";
            g_webhookAvatarPath = avatarPath;
            if (!avatarPath.empty())
                g_webhookAvatarTempFiles.push_back(avatarPath);
        }
    }

    if (!ok && generation == g_webhookProfileGeneration.load())
        SetStatus("Could not load webhook profile. Check the url and try again.");

    if (!avatarPath.empty() && generation != g_webhookProfileGeneration.load())
    {
        const std::wstring wide = Utf8ToWide(avatarPath);
        if (!wide.empty())
            DeleteFileW(wide.c_str());
    }

    g_webhookProfileLoading.store(false);
}

static bool StartWebhookProfileLookup(const std::string& webhookUrl)
{
    if (webhookUrl.empty() || g_webhookProfileLoading.load())
        return false;
    if (g_webhookProfileThread.joinable())
        g_webhookProfileThread.join();

    g_webhookProfileLoading.store(true);
    const uint64_t generation = g_webhookProfileGeneration.load();

    {
        std::unique_lock<std::mutex> profileLock(g_webhookProfileMutex);
        g_webhookDisplayName = "Loading webhook...";
        g_webhookAvatarPath.clear();
    }

    try
    {
        g_webhookProfileThread = std::thread([webhookUrl, generation]()
            {
                try
                {
                    FetchWebhookProfile(webhookUrl, generation);
                }
                catch (...)
                {
                    if (generation == g_webhookProfileGeneration.load())
                    {
                        {
                            std::unique_lock<std::mutex> profileLock(g_webhookProfileMutex);
                            g_webhookDisplayName = "Webhook";
                            g_webhookAvatarPath.clear();
                        }
                        SetStatus("Could not load webhook profile. Check the url and try again.");
                    }
                    g_webhookProfileLoading.store(false);
                }
            });
    }
    catch (...)
    {
        g_webhookProfileLoading.store(false);
        SetStatus("Could not start webhook profile lookup.");
        return false;
    }
    return true;
}

static void DeleteWebhookAvatarTempFiles()
{
    std::vector<std::string> files;
    {
        std::unique_lock<std::mutex> profileLock(g_webhookProfileMutex);
        files.swap(g_webhookAvatarTempFiles);
    }
    for (const std::string& path : files)
    {
        const std::wstring wide = Utf8ToWide(path);
        if (!wide.empty()) DeleteFileW(wide.c_str());
    }
}

// Webhook
static std::string SendWebhookRequest(
    const std::string& url,
    const std::string& payload,
    std::vector<UploadFile>& uploads)
{
    const std::wstring wideUrl = Utf8ToWide(url);
    if (wideUrl.empty())
        return "Webhook url is invalid or is not valid UTF-8.";

    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwSchemeLength = static_cast<DWORD>(-1);
    parts.dwHostNameLength = static_cast<DWORD>(-1);
    parts.dwUrlPathLength = static_cast<DWORD>(-1);
    parts.dwExtraInfoLength = static_cast<DWORD>(-1);

    if (!WinHttpCrackUrl(wideUrl.c_str(), static_cast<DWORD>(wideUrl.size()), 0, &parts))
        return "Invalid webhook URL.";
    if (parts.nScheme != INTERNET_SCHEME_HTTPS)
        return "Webhook url must use HTTPS.";
    if (!parts.lpszHostName || parts.dwHostNameLength == 0)
        return "Webhook host is missing.";

    const std::wstring host(parts.lpszHostName, parts.dwHostNameLength);
    std::wstring requestPath = L"/";
    if (parts.lpszUrlPath && parts.dwUrlPathLength > 0)
        requestPath.assign(parts.lpszUrlPath, parts.dwUrlPathLength);
    if (parts.lpszExtraInfo && parts.dwExtraInfoLength > 0)
        requestPath.append(parts.lpszExtraInfo, parts.dwExtraInfoLength);
    const size_t fragment = requestPath.find(L'#');
    if (fragment != std::wstring::npos)
        requestPath.erase(fragment);

    for (UploadFile& file : uploads)
    {
        std::string fileError;
        if (!ReadFileBytes(file.path, file.bytes, fileError))
            return fileError;
    }

    const std::string boundary = "----WebhookStudioBoundary" + std::to_string(GetTickCount64());
    const bool useMultipart = !uploads.empty();
    const std::string requestBody = useMultipart
        ? BuildMultipartBody(payload, uploads, boundary)
        : payload;
    if (requestBody.size() > static_cast<size_t>(0xFFFFFFFF))
        return "Request is too large.";

    HINTERNET session = WinHttpOpen(L"WebhookStudio/2.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session)
        return "WinHttpOpen failed.";
    WinHttpSetTimeouts(session, 5000, 5000, 10000, 10000);

    HINTERNET connection = WinHttpConnect(session, host.c_str(), parts.nPort, 0);
    if (!connection)
    {
        WinHttpCloseHandle(session);
        return "Connection failed.";
    }

    HINTERNET request = WinHttpOpenRequest(connection, L"POST", requestPath.c_str(), nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!request)
    {
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
        return "WinHttpOpenRequest failed.";
    }

    const std::wstring headers = useMultipart
        ? (L"Content-Type: multipart/form-data; boundary=" + Utf8ToWide(boundary) + L"\r\n")
        : L"Content-Type: application/json; charset=utf-8\r\n";
    const DWORD requestSize = static_cast<DWORD>(requestBody.size());
    BOOL ok = WinHttpSendRequest(request, headers.c_str(), static_cast<DWORD>(-1),
        const_cast<char*>(requestBody.data()), requestSize, requestSize, 0);
    if (ok)
        ok = WinHttpReceiveResponse(request, nullptr);

    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    if (ok)
        WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);
    const std::string responseBody = ok ? ReadHttpResponseBody(request) : std::string();

    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);

    if (!ok)
        return std::string("Webhook request failed (WinHTTP error ") + std::to_string(GetLastError()) + ").";
    if (statusCode >= 200 && statusCode < 300)
        return "OK";
    if (statusCode == 0)
        return "Request completed, but Discord returned no readable status.";

    std::string result = std::string("Discord returned HTTP ") + std::to_string(statusCode) + ".";
    const std::string detail = MakeSingleLine(responseBody);
    if (!detail.empty())
    {
        result += " Discord: " + detail;
        if (responseBody.size() >= 8192)
            result += " ... (response truncated)";
    }
    else
        result += " Discord did not include an error body. Check that the webhook URL is current.";
    return result;
}

static std::string SendWebhook(
    const std::string& url,
    const std::string& content,
    const std::vector<EmbedData>& embeds,
    bool messageBarEnabled,
    const float messageBarColor[3])
{
    size_t sentCount = 0;
    const auto sendOne = [&](const std::string& payload, std::vector<UploadFile> uploads) -> std::string
        {
            const std::string result = SendWebhookRequest(url, payload, uploads);
            if (result != "OK")
                return result;
            ++sentCount;
            return "";
        };

    // The main message is the first block. With Bar enabled it is an Embed,
    // otherwise it is ordinary message content.
    if (!content.empty())
    {
        std::string payload;
        if (messageBarEnabled)
        {
            EmbedData messageEmbed;
            messageEmbed.description = content;
            messageEmbed.showColorStripe = true;
            messageEmbed.color[0] = messageBarColor[0];
            messageEmbed.color[1] = messageBarColor[1];
            messageEmbed.color[2] = messageBarColor[2];
            const std::vector<EmbedData> oneEmbed{ messageEmbed };
            payload = BuildPayload("", oneEmbed, {});
        }
        else
        {
            payload = "{\"content\":\"" + EscapeJson(content) + "\"}";
        }
        const std::string error = sendOne(payload, {});
        if (!error.empty()) return error;
    }

    // Send each following block separately and in editor order. Discord then
    // cannot reorder content and embeds into separate content/embed groups.
    for (const EmbedData& e : embeds)
    {
        if (!HasEmbedData(e))
            continue;

        std::vector<EmbedData> oneEmbed{ e };
        std::vector<UploadFile> uploads = BuildUploadFileList(oneEmbed);
        std::string payload;
        if (e.showColorStripe)
        {
            payload = BuildPayload("", oneEmbed, uploads);
        }
        else
        {
            std::string plainText;
            AppendPlainMessageEmbed(plainText, e);
            payload = BuildPayload(plainText, {}, uploads);
        }

        const std::string error = sendOne(payload, std::move(uploads));
        if (!error.empty())
            return std::string("Sent ") + std::to_string(sentCount) + " block(s), then failed: " + error;
    }

    return std::string("Message sent successfully  ·  ") + std::to_string(sentCount) + " ordered block(s)";
}

static bool StartWebhookSend(const std::string& url, const std::string& content,
    const std::vector<EmbedData>& embeds, bool messageBarEnabled, const float messageBarColor[3])
{
    if (g_sendInProgress.load())
        return false;

    if (g_sendThread.joinable())
        g_sendThread.join();

    g_sendInProgress.store(true);
    SetStatus("Sending message...");

    try
    {
        const std::array<float, 3> messageColor = { messageBarColor[0], messageBarColor[1], messageBarColor[2] };
        g_sendThread = std::thread([url, content, embeds, messageBarEnabled, messageColor]()
            {
                std::string result;
                try
                {
                    result = SendWebhook(url, content, embeds, messageBarEnabled, messageColor.data());
                }
                catch (const std::exception&)
                {
                    result = "Could not build or send the webhook request.";
                }
                catch (...)
                {
                    result = "Unexpected error while sending the webhook.";
                }
                SetStatus(result);
                g_sendInProgress.store(false);
            });
    }
    catch (...)
    {
        g_sendInProgress.store(false);
        SetStatus("Could not start the sending thread.");
        return false;
    }

    return true;
}

// Message actions
static EmbedData MakeDefaultEmbed()
{
    EmbedData e;
    e.color[0] = g_lastEmbedColor[0];
    e.color[1] = g_lastEmbedColor[1];
    e.color[2] = g_lastEmbedColor[2];
    e.titlePreviewColor[0] = g_lastTextColor[0];
    e.titlePreviewColor[1] = g_lastTextColor[1];
    e.titlePreviewColor[2] = g_lastTextColor[2];
    e.descriptionPreviewColor[0] = g_lastTextColor[0];
    e.descriptionPreviewColor[1] = g_lastTextColor[1];
    e.descriptionPreviewColor[2] = g_lastTextColor[2];
    return e;
}

static void ClearMessage()
{
    g_contentBuf[0] = '\0';
    g_embeds.clear();
    g_selectedEmbed = 0;
    SetStatus("Cleared. Webhook connection kept.");
}

static void LoadExample()
{
    CopyText(g_contentBuf, sizeof(g_contentBuf),
        "Hey, welcome to your Discord server!\n\nHere is an example message built with Webhook Studio. Write a message and preview it live.");

    g_embeds.clear();

    EmbedData about = MakeDefaultEmbed();
    CopyText(about.title, "What's this about?");
    CopyText(about.description,
        "A clean Discord embed. Edit the title, description and images.");
    about.color[0] = 0.35f;
    about.color[1] = 0.42f;
    about.color[2] = 0.95f;
    g_embeds.push_back(about);

    EmbedData bot = MakeDefaultEmbed();
    CopyText(bot.title, "Server information");
    CopyText(bot.description,
        "A second embed in the same Discord message. You can add up to ten embeds to one message.");
    bot.color[0] = 0.22f;
    bot.color[1] = 0.72f;
    bot.color[2] = 1.00f;

    g_embeds.push_back(bot);
    g_selectedEmbed = 0;
    SetStatus("Ready");
}
static void AddEmbed()
{
    if (g_embeds.size() >= MAX_EMBEDS)
    {
        SetStatus("Discord allows up to 10 Embeds per message.");
        return;
    }

    g_embeds.push_back(MakeDefaultEmbed());
    g_selectedEmbed = static_cast<int>(g_embeds.size()) - 1;
    SetStatus("New Embed added.");
}

static void DuplicateSelectedEmbed()
{
    if (g_embeds.empty() || g_selectedEmbed < 0 || g_selectedEmbed >= static_cast<int>(g_embeds.size()))
        return;
    if (g_embeds.size() >= MAX_EMBEDS)
    {
        SetStatus("Discord allows up to 10 Embeds per message.");
        return;
    }

    g_embeds.insert(g_embeds.begin() + g_selectedEmbed + 1, g_embeds[g_selectedEmbed]);
    ++g_selectedEmbed;
    SetStatus("Embed duplicated.");
}

static void RemoveSelectedEmbed()
{
    if (g_embeds.empty() || g_selectedEmbed < 0 || g_selectedEmbed >= static_cast<int>(g_embeds.size()))
        return;

    g_embeds.erase(g_embeds.begin() + g_selectedEmbed);
    if (g_selectedEmbed >= static_cast<int>(g_embeds.size()))
        g_selectedEmbed = (std::max)(0, static_cast<int>(g_embeds.size()) - 1);
    SetStatus("Embed removed.");
}

// Interface
static void ApplyDiscohookStyle()
{
    WSUI::ApplyTheme();
}

static void DrawCustomTitleBar(HWND hwnd)
{
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetWindowPos();
    const ImVec2 windowSize = ImGui::GetWindowSize();
    const float barHeight = 61.0f;

    const float sceneBlend = WSUI::CurrentSceneBlend();
    const ImVec4 barTop = WSUI::LerpColor(ImVec4(0.031f, 0.047f, 0.074f, 0.99f),
        ImVec4(0.043f, 0.061f, 0.092f, 0.99f), sceneBlend);
    const ImVec4 barBottom = WSUI::LerpColor(ImVec4(0.052f, 0.074f, 0.110f, 0.99f),
        ImVec4(0.066f, 0.092f, 0.132f, 0.99f), sceneBlend);
    draw->AddRectFilledMultiColor(origin, ImVec2(origin.x + windowSize.x, origin.y + barHeight),
        ImGui::ColorConvertFloat4ToU32(barTop), ImGui::ColorConvertFloat4ToU32(barTop),
        ImGui::ColorConvertFloat4ToU32(barBottom), ImGui::ColorConvertFloat4ToU32(barBottom));

    const ImVec2 glassMin(origin.x + 10.0f, origin.y + 17.0f);
    const ImVec2 glassMax(origin.x + windowSize.x - 10.0f, origin.y + 57.0f);
    draw->AddRectFilled(glassMin, glassMax, IM_COL32(191, 214, 246, 12), 19.0f);
    draw->AddRect(glassMin, glassMax, IM_COL32(197, 219, 249, 24), 19.0f, 0, 1.0f);
    draw->AddLine(ImVec2(glassMin.x + 24.0f, glassMin.y + 1.0f),
        ImVec2(glassMax.x - 24.0f, glassMin.y + 1.0f), IM_COL32(235, 245, 255, 13), 1.0f);
    const ImVec4 edgeAccent = WSUI::AccentColor();
    draw->AddLine(ImVec2(origin.x, origin.y + barHeight),
        ImVec2(origin.x + windowSize.x, origin.y + barHeight),
        ImGui::ColorConvertFloat4ToU32(ImVec4(edgeAccent.x, edgeAccent.y, edgeAccent.z, 0.22f)), 1.0f);

    WSUI::DrawGarland(draw, origin, windowSize.x);

    const ImVec2 oldCursor = ImGui::GetCursorPos();
    const float controlsRight = origin.x + windowSize.x - 13.0f;
    const float controlsY = origin.y + 30.0f;
    const float buttonW = 29.0f;
    const float buttonH = 25.0f;
    const float gap = 6.0f;
    const float controlsGroupW = buttonW * 3.0f + gap * 2.0f;
    const float controlsLeft = controlsRight - controlsGroupW;
    const float sceneGap = 5.0f;
    const float sceneButtonW = 67.0f;
    const float sceneLeft = controlsLeft - (sceneButtonW * 2.0f + sceneGap) - 18.0f;

    std::string profileName;
    std::string profileAvatar;
    {
        std::unique_lock<std::mutex> profileLock(g_webhookProfileMutex);
        profileName = g_webhookDisplayName;
        profileAvatar = g_webhookAvatarPath;
    }
    const bool hasWebhookProfile = !profileName.empty() && profileName != "Webhook";
    const std::string titleText = hasWebhookProfile ? profileName : "Webhook studio";
    const ImVec2 avatarMin(origin.x + 17.0f, origin.y + 24.0f);
    const ImVec2 avatarSize(27.0f, 27.0f);
    const ImVec2 avatarMax(avatarMin.x + avatarSize.x, avatarMin.y + avatarSize.y);

    PreviewTexture* profileTexture = GetPreviewTexture(profileAvatar);
    if (profileTexture && profileTexture->view)
    {
        const ImVec2 saved = ImGui::GetCursorPos();
        ImGui::SetCursorScreenPos(avatarMin);
        DrawPreviewImageRounded(profileTexture->view, avatarSize, 13.5f,
            GetImageReveal(profileAvatar));
        ImGui::SetCursorPos(saved);
    }
    else
    {
        draw->AddCircleFilled(ImVec2(avatarMin.x + avatarSize.x * 0.5f,
            avatarMin.y + avatarSize.y * 0.5f), 13.0f, IM_COL32(90, 139, 210, 220), 24);
        std::string initial = "W";
        if (hasWebhookProfile)
        {
            const unsigned char first = static_cast<unsigned char>(profileName[0]);
            size_t bytes = 1;
            if ((first & 0xE0u) == 0xC0u) bytes = 2;
            else if ((first & 0xF0u) == 0xE0u) bytes = 3;
            else if ((first & 0xF8u) == 0xF0u) bytes = 4;
            initial = profileName.substr(0, (std::min)(bytes, profileName.size()));
        }
        ImFont* avatarFont = g_fontBold ? g_fontBold : ImGui::GetFont();
        const float avatarFontSize = 14.0f;
        const ImVec2 glyph = avatarFont->CalcTextSizeA(avatarFontSize, FLT_MAX, 0.0f,
            initial.c_str(), initial.c_str() + initial.size());
        draw->AddText(avatarFont, avatarFontSize,
            ImVec2(avatarMin.x + (avatarSize.x - glyph.x) * 0.5f,
                avatarMin.y + (avatarSize.y - glyph.y) * 0.5f),
            IM_COL32(255, 255, 255, 255), initial.c_str(), initial.c_str() + initial.size());
    }

    const float titleX = avatarMax.x + 9.0f;
    const float titleMaxX = sceneLeft - 16.0f;
    const float titleMaxWidth = (std::max)(45.0f, titleMaxX - titleX);
    ImFont* titleFont = g_fontBold ? g_fontBold : ImGui::GetFont();
    const float titleFontSize = 16.0f;
    const ImVec2 titleSize = titleFont->CalcTextSizeA(titleFontSize, FLT_MAX, 0.0f,
        titleText.c_str(), nullptr);
    const float titleY = avatarMin.y + (avatarSize.y - titleSize.y) * 0.5f;
    draw->PushClipRect(ImVec2(titleX, origin.y + 20.0f),
        ImVec2(titleMaxX, origin.y + 58.0f), true);
    draw->AddText(titleFont, titleFontSize, ImVec2(titleX, titleY),
        IM_COL32(242, 246, 253, 255), titleText.c_str());
    draw->PopClipRect();

    ImGui::SetCursorScreenPos(ImVec2(sceneLeft, controlsY + 1.0f));
    WSUI::SceneButton("##sceneWinter", "Winter", WSUI::SceneWinter, ImVec2(sceneButtonW, 23.0f));
    ImGui::SameLine(0.0f, sceneGap);
    WSUI::SceneButton("##sceneStorm", "Storm", WSUI::SceneStorm, ImVec2(sceneButtonW, 23.0f));

    ImGui::SetCursorScreenPos(ImVec2(controlsLeft, controlsY));
    if (WSUI::WindowControlButton("##windowMinimize", ImVec2(buttonW, buttonH), WSUI::WindowMinimize))
    {
        g_minimizeAnimationActive = true;
        g_minimizeAnimationProgress = 0.0f;
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Minimize");

    ImGui::SetCursorScreenPos(ImVec2(controlsLeft + buttonW + gap, controlsY));
    const bool maximized = IsZoomed(hwnd) != FALSE;
    if (WSUI::WindowControlButton("##windowMaximize", ImVec2(buttonW, buttonH),
        maximized ? WSUI::WindowRestore : WSUI::WindowMaximize))
        ShowWindow(hwnd, maximized ? SW_RESTORE : SW_MAXIMIZE);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip(maximized ? "Restore" : "Maximize");

    ImGui::SetCursorScreenPos(ImVec2(controlsLeft + (buttonW + gap) * 2.0f, controlsY));
    if (WSUI::WindowControlButton("##windowClose", ImVec2(buttonW, buttonH), WSUI::WindowClose))
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Close");

    ImGui::SetCursorPos(oldCursor);
}

// Embed editor
static void DrawGalleryUploadCard(const char* title, std::vector<std::string>& paths, HWND owner, const char* id)
{
    ImGui::PushID(id);
    ImGui::BeginChild("##galleryUploadCard", ImVec2(0.0f, 148.0f), true);
    WSUI::DrawPanelChrome();
    ImGui::TextUnformatted(title);

    const size_t currentCount = CountSelectedImageUploads(g_embeds);
    const size_t room = currentCount >= 10 ? 0 : 10 - currentCount;
    if (WSUI::Button("+ Add photos", ImVec2(112.0f, 25.0f), WSUI::ButtonPrimary, room > 0))
    {
        std::vector<std::string> selected;
        if (OpenImageFiles(owner, selected))
        {
            size_t added = 0;
            for (const std::string& path : selected)
            {
                if (CountSelectedImageUploads(g_embeds) >= 10)
                    break;
                if (!IsSupportedImagePath(path))
                    continue;
                bool duplicate = false;
                for (const EmbedData& existingEmbed : g_embeds)
                {
                    if (std::find(existingEmbed.imageFilePaths.begin(), existingEmbed.imageFilePaths.end(), path) != existingEmbed.imageFilePaths.end() ||
                        existingEmbed.thumbFilePath == path)
                    {
                        duplicate = true;
                        break;
                    }
                }
                if (!duplicate)
                {
                    paths.push_back(path);
                    ++added;
                }
            }
            if (added > 0)
                SetStatus(std::to_string(added) + " photo(s) added to the message.");
            else
                SetStatus("No photos added. The message may already contain 10 files or those photos are already selected.");
        }
    }
    ImGui::SameLine();
    ImGui::TextDisabled("%d / 10", static_cast<int>(currentCount));

    if (paths.empty())
    {
        ImGui::TextDisabled("No photos selected");
    }
    else
    {
        ImGui::BeginChild("##galleryFileList", ImVec2(0.0f, 76.0f), false,
            ImGuiWindowFlags_AlwaysVerticalScrollbar);
        for (int i = 0; i < static_cast<int>(paths.size()); ++i)
        {
            ImGui::PushID(i);
            PreviewTexture* texture = GetPreviewTexture(paths[static_cast<size_t>(i)]);
            if (texture && texture->view)
            {
                DrawPreviewImageRounded(texture->view, ImVec2(43.0f, 32.0f), 5.0f, GetImageReveal(paths[static_cast<size_t>(i)]));
                ImGui::SameLine();
            }
            ImGui::BeginGroup();
            const std::string filename = GetBaseFileName(paths[static_cast<size_t>(i)]);
            ImGui::TextWrapped("%s", filename.c_str());
            ImGui::TextDisabled("Photo %d", i + 1);
            ImGui::EndGroup();
            ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - 54.0f);
            if (WSUI::Button("Remove", ImVec2(50.0f, 23.0f), WSUI::ButtonDanger))
            {
                paths.erase(paths.begin() + i);
                ImGui::PopID();
                break;
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
    }

    ImGui::EndChild();
    ImGui::PopID();
}

static void DrawSingleImageUploadCard(const char* title, std::string& path, HWND owner, const char* id)
{
    ImGui::PushID(id);
    ImGui::BeginChild("##singleImageUploadCard", ImVec2(0.0f, 148.0f), true);
    WSUI::DrawPanelChrome();
    ImGui::TextUnformatted(title);
    ImGui::Spacing();

    const bool canAdd = !path.empty() || CountSelectedImageUploads(g_embeds) < 10;
    if (WSUI::Button(path.empty() ? "+ Choose" : "Change", ImVec2(96.0f, 25.0f), WSUI::ButtonNeutral, canAdd))
    {
        std::string selected;
        if (OpenImageFile(owner, selected))
        {
            bool duplicate = false;
            for (const EmbedData& embed : g_embeds)
            {
                const bool inGallery = std::find(embed.imageFilePaths.begin(), embed.imageFilePaths.end(), selected) != embed.imageFilePaths.end();
                const bool otherThumbnail = embed.thumbFilePath == selected && embed.thumbFilePath != path;
                if (inGallery || otherThumbnail)
                {
                    duplicate = true;
                    break;
                }
            }
            if (duplicate)
            {
                SetStatus("That photo is already in the gallery.");
            }
            else
            {
                path = selected;
                PreviewTexture* texture = GetPreviewTexture(path);
                SetStatus(texture && texture->view ? "Thumbnail selected." : "Thumbnail selected; local preview unavailable.");
            }
        }
    }

    if (!path.empty())
    {
        ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - 74.0f);
        if (WSUI::Button("Remove", ImVec2(70.0f, 23.0f), WSUI::ButtonDanger))
            path.clear();
        ImGui::Spacing();
        PreviewTexture* texture = GetPreviewTexture(path);
        if (texture && texture->view)
        {
            const ImVec2 previewSize = FitPreviewImage(texture, 88.0f, 54.0f);
            DrawPreviewImageRounded(texture->view, previewSize, 7.0f, GetImageReveal(path));
            ImGui::SameLine();
            ImGui::BeginGroup();
            const std::string filename = GetBaseFileName(path);
            ImGui::TextWrapped("%s", filename.c_str());
            ImGui::TextDisabled("%u × %u", texture->width, texture->height);
            ImGui::EndGroup();
        }
        else
        {
            ImGui::TextWrapped("%s", GetBaseFileName(path).c_str());
            ImGui::TextDisabled("Preview unavailable.");
        }
    }
    else
    {
        ImGui::TextDisabled("Optional image");
    }

    ImGui::EndChild();
    ImGui::PopID();
}

static void DrawEmbedEditor(EmbedData& e, int embedIndex, HWND owner)
{
    ImGui::PushID(embedIndex);

    static float contentReveal = 1.0f;
    const bool contentOpen = ImGui::CollapsingHeader("Content", ImGuiTreeNodeFlags_DefaultOpen);
    const float revealTarget = contentOpen ? 1.0f : 0.0f;
    const float revealDt = (std::min)(ImGui::GetIO().DeltaTime, 0.05f);
    contentReveal += (revealTarget - contentReveal) * (1.0f - std::exp(-15.0f * revealDt));
    if (contentOpen || contentReveal > 0.025f)
    {
        const float savedY = ImGui::GetCursorPosY();
        ImGui::SetCursorPosY(savedY + (1.0f - contentReveal) * 5.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, contentReveal);
        char embedColorPickerId[48]{};
        sprintf_s(embedColorPickerId, "embedAccentColor_%d", embedIndex);
        DrawColorPickerToggle(embedColorPickerId, e.color);
        ImGui::SameLine(0.0f, 8.0f);
        if (WSUI::StyleChip("Bar", e.showColorStripe, 52.0f))
            e.showColorStripe = !e.showColorStripe;
        DrawAnimatedColorPickerPanel(embedColorPickerId, e.color, "Colour", g_lastEmbedColor);
        ImGui::Spacing();

        DrawEmbedTextEditor(embedIndex, "##title", "Title", "titleFormat",
            false, 32.0f, e.title);
        ImGui::Spacing();
        DrawEmbedTextEditor(embedIndex, "##description", "Description", "descriptionFormat",
            true, 84.0f, e.description);

        ImGui::PopStyleVar();
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    const float cardWidth = (std::max)(160.0f,
        (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f);
    ImGui::BeginChild("##imageCards", ImVec2(0.0f, 156.0f), false);
    ImGui::BeginChild("##mainImageColumn", ImVec2(cardWidth, 0.0f), false);
    DrawGalleryUploadCard("Photos", e.imageFilePaths, owner, "galleryImages");
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("##thumbnailColumn", ImVec2(0.0f, 0.0f), false);
    DrawSingleImageUploadCard("Thumbnail", e.thumbFilePath, owner, "thumbnail");
    ImGui::EndChild();
    ImGui::EndChild();

    ImGui::PopID();
}

// Preview
static void DrawDiscordFormattedPreview(const std::string& source, float fontSize, const ImVec4& baseColor);

// Shared accent-bar renderer. Both the main message and embeds use this exact function.
static void DrawPreviewAccentBar(const ImVec2& start, const ImVec2& finish, const float color[3])
{
    const ImU32 barColor = IM_COL32(ColorChannelToInt(color[0]),
        ColorChannelToInt(color[1]), ColorChannelToInt(color[2]), 255);
    const float barBottom = (std::max)(start.y + 18.0f, finish.y - 1.0f);

    ImGui::GetWindowDrawList()->AddRectFilled(
        ImVec2(start.x - 7.0f, start.y - 2.0f),
        ImVec2(start.x - 3.0f, barBottom),
        barColor, 2.0f);
}

static void DrawFormattedTextWithBar(const std::string& text, float fontSize,
    const float color[3], const float barColorRgb[3],
    bool tintEnabled, bool barEnabled, const ImVec4& defaultColor)
{
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const ImVec4 textColor = tintEnabled
        ? ImVec4(color[0], color[1], color[2], 1.0f)
        : defaultColor;
    DrawDiscordFormattedPreview(text, fontSize, textColor);
    const ImVec2 finish = ImGui::GetCursorScreenPos();
    if (barEnabled)
        DrawPreviewAccentBar(start, finish, barColorRgb);
}


static void DrawEmbedPreview(const EmbedData& e, int index)
{
    ImGui::PushID(index);

    if (!e.showColorStripe)
    {
        // Match the webhook payload: render this block as ordinary message text.
        if (!e.title.empty())
        {
            ImGui::PushFont(g_fontBold ? g_fontBold : ImGui::GetFont());
            DrawDiscordFormattedPreview(e.title, 27.0f,
                ImVec4(0.94f, 0.95f, 0.98f, 1.0f));
            ImGui::PopFont();
        }
        if (!e.description.empty())
        {
            if (!e.title.empty()) ImGui::Spacing();
            DrawDiscordFormattedPreview(e.description, 27.0f,
                ImVec4(0.94f, 0.95f, 0.98f, 1.0f));
        }
        for (const EmbedField& field : e.fields)
        {
            if (field.name[0])
            {
                ImGui::Spacing();
                ImGui::TextWrapped("%s", field.name);
            }
            if (field.value[0])
                ImGui::TextWrapped("%s", field.value);
        }
        if (!e.footerText.empty())
        {
            ImGui::Spacing();
            ImGui::TextDisabled("%s", e.footerText.c_str());
        }
        for (const std::string& imagePath : e.imageFilePaths)
        {
            PreviewTexture* texture = GetPreviewTexture(imagePath);
            if (texture && texture->view)
            {
                ImGui::Spacing();
                const ImVec2 imageSize = FitPreviewImage(texture, 360.0f, 220.0f);
                DrawPreviewImageRounded(texture->view, imageSize, 8.0f,
                    GetImageReveal(imagePath));
            }
            else
                ImGui::TextDisabled("%s", GetBaseFileName(imagePath).c_str());
        }
        if (!e.thumbFilePath.empty())
        {
            PreviewTexture* texture = GetPreviewTexture(e.thumbFilePath);
            if (texture && texture->view)
            {
                ImGui::Spacing();
                const ImVec2 imageSize = FitPreviewImage(texture, 180.0f, 140.0f);
                DrawPreviewImageRounded(texture->view, imageSize, 8.0f,
                    GetImageReveal(e.thumbFilePath));
            }
        }
        ImGui::PopID();
        return;
    }

    static std::unordered_map<int, float> cardReveals;
    float& cardReveal = cardReveals[index];

    const float revealDt = (std::min)(ImGui::GetIO().DeltaTime, 0.05f);
    cardReveal += (1.0f - cardReveal) * (1.0f - std::exp(-9.0f * revealDt));

    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, cardReveal);

    const float barWidth = 4.0f;
    const float barGap = 7.0f;
    const float textOffset = barWidth + barGap;

    const float wrapWidth = (std::max)(
        120.0f,
        ImGui::GetContentRegionAvail().x - 52.0f
        );

    std::vector<PreviewTexture*> galleryTextures;
    galleryTextures.reserve(e.imageFilePaths.size());

    for (const std::string& imagePath : e.imageFilePaths)
        galleryTextures.push_back(GetPreviewTexture(imagePath));

    PreviewTexture* thumbnailImage = GetPreviewTexture(e.thumbFilePath);
    const ImVec2 thumbnailImageSize = FitPreviewImage(
        thumbnailImage, 112.0f, 112.0f
    );

    const int galleryColumns = e.imageFilePaths.size() <= 1 ? 1 : 2;
    const int galleryRows = e.imageFilePaths.empty()
        ? 0
        : static_cast<int>(
            (e.imageFilePaths.size() + static_cast<size_t>(galleryColumns) - 1)
            / static_cast<size_t>(galleryColumns)
            );

    const float galleryCellWidth =
        (wrapWidth - (galleryColumns - 1) * 8.0f) /
        static_cast<float>(galleryColumns);

    const float galleryCellHeight = 112.0f;

    const auto wrappedHeight = [](const char* text, float width) -> float
        {
            if (!text || !text[0])
                return 0.0f;

            return ImGui::CalcTextSize(text, nullptr, false, width).y;
        };

    const float baseFontSize = (std::max)(1.0f, ImGui::GetFontSize());

    const auto wrappedPreviewHeight =
        [&](const char* text, float width, float previewFontSize) -> float
        {
            if (!text || !text[0])
                return 0.0f;

            const float scale = previewFontSize / baseFontSize;

            return ImGui::CalcTextSize(
                text, nullptr, false, width / scale
            ).y * scale * 1.46f;
        };

    float cardHeight = 38.0f;

    if (!e.title.empty())
        cardHeight += wrappedPreviewHeight(e.title.c_str(), wrapWidth, 28.0f) + 9.0f;

    if (!e.description.empty())
        cardHeight += wrappedPreviewHeight(e.description.c_str(), wrapWidth, 25.0f) + 10.0f;

    for (const EmbedField& field : e.fields)
    {
        const float fieldWidth = field.inlineMode
            ? wrapWidth * 0.47f
            : wrapWidth;

        cardHeight += wrappedHeight(field.name, fieldWidth);
        cardHeight += wrappedHeight(field.value, fieldWidth);
        cardHeight += 16.0f;
    }

    if (thumbnailImageSize.y > 0.0f)
        cardHeight += thumbnailImageSize.y + 18.0f;
    else if (!e.thumbUrl.empty())
        cardHeight += 24.0f;

    if (galleryRows > 0)
        cardHeight += galleryRows * (galleryCellHeight + 8.0f) + 10.0f;
    else if (!e.imageUrl.empty())
        cardHeight += 24.0f;

    if (!e.footerText.empty())
        cardHeight += wrappedHeight(e.footerText.c_str(), wrapWidth) + 14.0f;

    cardHeight = (std::max)(92.0f, cardHeight);

    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 0.0f);

    ImGui::BeginChild(
        "##discordEmbed",
        ImVec2(0.0f, cardHeight),
        false,
        ImGuiWindowFlags_NoBackground
    );

    const ImVec2 cardStart = ImGui::GetCursorScreenPos();

    // Reserve the same space for the left accent as in the main message.
    const float contentInset = e.showColorStripe ? textOffset : 0.0f;

    const ImVec2 contentStart(
        cardStart.x + contentInset,
        cardStart.y
    );

    const ImU32 accent = IM_COL32(
        ColorChannelToInt(e.color[0]),
        ColorChannelToInt(e.color[1]),
        ColorChannelToInt(e.color[2]),
        255
    );

    // Title
    if (!e.title.empty())
    {
        DrawFormattedTextWithBar(
            e.title,
            28.0f,
            e.titleUsePreviewTint ? e.color : e.titlePreviewColor,
            e.color,
            e.titleUsePreviewTint,
            e.titleShowPreviewBar,
            ImVec4(0.94f, 0.95f, 0.98f, 1.0f)
        );
    }
    // Description
    if (!e.description.empty())
    {
        ImGui::Spacing();

        DrawFormattedTextWithBar(
            e.description,
            25.0f,
            e.descriptionUsePreviewTint ? e.color : e.descriptionPreviewColor,
            e.color,
            e.descriptionUsePreviewTint,
            e.descriptionShowPreviewBar,
            ImVec4(0.82f, 0.85f, 0.91f, 1.0f)
        );
    }

    // Thumbnail
    if (thumbnailImageSize.y > 0.0f)
    {
        ImGui::Spacing();

        DrawPreviewImageRounded(
            thumbnailImage->view,
            thumbnailImageSize,
            8.0f,
            GetImageReveal(e.thumbFilePath)
        );

        ImGui::SameLine();

        ImGui::BeginGroup();
        ImGui::TextDisabled("%s", "Thumbnail");
        ImGui::EndGroup();
    }

    // Fields
    int inlineColumn = 0;

    const float inlineWidth = (std::max)(
        110.0f,
        ImGui::GetContentRegionAvail().x * 0.47f
        );

    for (size_t i = 0; i < e.fields.size(); ++i)
    {
        const EmbedField& field = e.fields[i];

        if (field.inlineMode)
        {
            if (inlineColumn == 1)
                ImGui::SameLine(0.0f, 12.0f);

            ImGui::BeginGroup();

            const float wrapEnd =
                ImGui::GetCursorPosX() + inlineWidth;

            ImGui::PushTextWrapPos(wrapEnd);

            ImGui::TextWrapped(
                "%s",
                field.name[0] ? field.name : "(field name)"
            );

            ImGui::TextWrapped(
                "%s",
                field.value[0] ? field.value : "(field value)"
            );

            ImGui::PopTextWrapPos();
            ImGui::EndGroup();

            inlineColumn = (inlineColumn + 1) % 2;
        }
        else
        {
            inlineColumn = 0;

            ImGui::Spacing();

            ImGui::TextWrapped(
                "%s",
                field.name[0] ? field.name : "(field name)"
            );

            ImGui::TextWrapped(
                "%s",
                field.value[0] ? field.value : "(field value)"
            );
        }
    }

    // Image gallery
    if (!e.imageFilePaths.empty())
    {
        ImGui::Spacing();

        const float galleryGap = 8.0f;

        for (size_t i = 0; i < e.imageFilePaths.size(); ++i)
        {
            ImGui::PushID(static_cast<int>(i));
            ImGui::BeginGroup();

            PreviewTexture* texture = galleryTextures[i];

            if (texture && texture->view)
            {
                const ImVec2 imageSize = FitPreviewImage(
                    texture,
                    galleryCellWidth,
                    galleryCellHeight
                );

                DrawPreviewImageRounded(
                    texture->view,
                    imageSize,
                    8.0f,
                    GetImageReveal(e.imageFilePaths[i])
                );
            }
            else
            {
                ImGui::TextDisabled(
                    "%s",
                    GetBaseFileName(e.imageFilePaths[i]).c_str()
                );
            }

            ImGui::EndGroup();
            ImGui::PopID();

            if (
                (i % static_cast<size_t>(galleryColumns)) + 1 <
                static_cast<size_t>(galleryColumns) &&
                i + 1 < e.imageFilePaths.size()
                )
            {
                ImGui::SameLine(0.0f, galleryGap);
            }
        }
    }
    else if (!e.imageUrl.empty())
    {
        ImGui::Spacing();

        ImGui::TextDisabled(
            "%s: %s",
            "Image url",
            e.imageUrl.c_str()
        );
    }

    if (!e.thumbUrl.empty() && thumbnailImageSize.y <= 0.0f)
    {
        ImGui::Spacing();

        ImGui::TextDisabled(
            "%s: %s",
            "Thumbnail url",
            e.thumbUrl.c_str()
        );
    }

    // Footer
    if (!e.footerText.empty())
    {
        ImGui::Spacing();
        ImGui::Separator();

        ImGui::TextDisabled("%s", e.footerText.c_str());
    }

    // One continuous accent bar for the entire embed.
    const ImVec2 cardEnd = ImGui::GetCursorScreenPos();

    ImGui::EndChild();

    if (e.showColorStripe)
    {
        DrawPreviewAccentBar(cardStart, cardEnd, e.color);
    }

    ImGui::PopStyleVar(); // ChildRounding
    ImGui::PopStyleVar(); // Alpha
    ImGui::PopID();
}


struct MarkdownPreviewRun
{
    std::string text;
    bool bold = false;
    bool italic = false;
    bool underline = false;
    bool strike = false;
    bool spoiler = false;
    bool code = false;
};

static std::vector<MarkdownPreviewRun> ParseMarkdownPreview(const std::string& source)
{
    std::vector<MarkdownPreviewRun> runs;
    MarkdownPreviewRun current;
    const auto flush = [&]()
        {
            if (!current.text.empty())
            {
                runs.push_back(current);
                current.text.clear();
            }
        };

    for (size_t i = 0; i < source.size();)
    {
        const char* token = nullptr;
        size_t tokenLength = 0;
        bool* state = nullptr;

        if (source.compare(i, 3, "***") == 0)
        {
            const size_t closing = source.find("***", i + 3);
            if (closing != std::string::npos || (current.bold && current.italic))
            {
                flush();
                current.bold = !current.bold;
                current.italic = !current.italic;
                i += 3;
                continue;
            }
        }
        if (source.compare(i, 2, "**") == 0) { token = "**"; tokenLength = 2; state = &current.bold; }
        else if (source.compare(i, 2, "__") == 0) { token = "__"; tokenLength = 2; state = &current.underline; }
        else if (source.compare(i, 2, "~~") == 0) { token = "~~"; tokenLength = 2; state = &current.strike; }
        else if (source.compare(i, 2, "||") == 0) { token = "||"; tokenLength = 2; state = &current.spoiler; }
        else if (source[i] == '*') { token = "*"; tokenLength = 1; state = &current.italic; }
        else if (source[i] == '`') { token = "`"; tokenLength = 1; state = &current.code; }

        if (token && state)
        {
            const bool closesCurrentStyle = *state;
            const size_t closing = closesCurrentStyle ? i : source.find(token, i + tokenLength);
            if (closesCurrentStyle || closing != std::string::npos)
            {
                flush();
                *state = !*state;
                i += tokenLength;
                continue;
            }
        }

        current.text += source[i++];
    }
    flush();
    return runs;
}

static void DrawDiscordFormattedPreview(const std::string& source, float fontSize, const ImVec4& baseColor)
{
    if (source.empty())
        return;

    const std::vector<MarkdownPreviewRun> runs = ParseMarkdownPreview(source);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float lineStart = origin.x;
    const float maxX = lineStart + (std::max)(80.0f, ImGui::GetContentRegionAvail().x);
    const float lineHeight = fontSize * 1.46f;
    float x = lineStart;
    float y = origin.y;
    const ImU32 normalColor = ImGui::ColorConvertFloat4ToU32(baseColor);

    auto drawChunk = [&](const std::string& chunk, const MarkdownPreviewRun& run)
        {
            if (chunk.empty()) return;
            ImFont* font = g_fontRegular ? g_fontRegular : ImGui::GetFont();
            if (run.bold && run.italic && g_fontBoldItalic) font = g_fontBoldItalic;
            else if (run.bold && g_fontBold) font = g_fontBold;
            else if (run.italic && g_fontItalic) font = g_fontItalic;
            const ImVec2 measured = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f,
                chunk.c_str(), chunk.c_str() + chunk.size());
            const float width = measured.x;
            if (x > lineStart && x + width > maxX)
            {
                x = lineStart;
                y += lineHeight;
            }

            if (run.spoiler)
            {
                const float spoilerWidth = (std::max)(width, fontSize * 4.2f);
                draw->AddRectFilled(ImVec2(x - 2.0f, y - 1.0f),
                    ImVec2(x + spoilerWidth + 2.0f, y + fontSize + 2.0f), IM_COL32(33, 39, 51, 255), 4.0f);
                draw->AddText(g_fontRegular ? g_fontRegular : ImGui::GetFont(), fontSize * 0.78f,
                    ImVec2(x + 4.0f, y + fontSize * 0.10f), IM_COL32(154, 166, 185, 225), "Spoiler");
                x += spoilerWidth;
                return;
            }
            if (run.code)
                draw->AddRectFilled(ImVec2(x - 2.0f, y - 1.0f),
                    ImVec2(x + width + 2.0f, y + fontSize + 2.0f), IM_COL32(20, 33, 49, 245), 4.0f);
            ImU32 color = run.code ? IM_COL32(160, 205, 244, 255) : normalColor;
            draw->AddText(font, fontSize, ImVec2(x, y), color, chunk.c_str(), chunk.c_str() + chunk.size());
            if (run.underline || run.strike)
            {
                const float lineY = run.underline ? y + fontSize + 1.0f : y + fontSize * 0.56f;
                draw->AddLine(ImVec2(x, lineY), ImVec2(x + width, lineY), color, 1.0f);
            }
            x += width;
        };

    for (const MarkdownPreviewRun& run : runs)
    {
        std::string chunk;
        for (size_t i = 0; i < run.text.size();)
        {
            const char c = run.text[i];
            if (c == '\n')
            {
                drawChunk(chunk, run);
                chunk.clear();
                x = lineStart;
                y += lineHeight;
                ++i;
                continue;
            }
            if (c == ' ' || c == '\t')
            {
                drawChunk(chunk, run);
                chunk.clear();
                const std::string whitespace = c == '\t' ? "    " : " ";
                ImFont* font = (run.bold && run.italic && g_fontBoldItalic) ? g_fontBoldItalic :
                    (run.bold && g_fontBold ? g_fontBold :
                        (run.italic && g_fontItalic ? g_fontItalic : (g_fontRegular ? g_fontRegular : ImGui::GetFont())));
                const float spaceWidth = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f,
                    whitespace.c_str(), whitespace.c_str() + whitespace.size()).x;
                if (x > lineStart && x + spaceWidth > maxX)
                {
                    x = lineStart;
                    y += lineHeight;
                }
                else x += spaceWidth;
                ++i;
                continue;
            }
            chunk += c;
            ++i;
        }
        drawChunk(chunk, run);
    }

    ImGui::Dummy(ImVec2(ImGui::GetContentRegionAvail().x, (y - origin.y) + lineHeight));
}

static void DrawPreview(const std::vector<EmbedData>& embeds, const char* content)
{
    ImGui::BeginChild("##previewPanel", ImVec2(0.0f, 0.0f), true);
    WSUI::DrawPanelChrome();

    WSUI::SectionHeader("Preview");
    ImGui::Separator();
    ImGui::Spacing();

    std::string webhookName;
    std::string webhookAvatar;
    {
        std::unique_lock<std::mutex> profileLock(g_webhookProfileMutex);
        webhookName = g_webhookDisplayName;
        webhookAvatar = g_webhookAvatarPath;
    }

    ImDrawList* draw = ImGui::GetWindowDrawList();
    const ImVec2 avatarPos = ImGui::GetCursorScreenPos();
    PreviewTexture* avatarTexture = GetPreviewTexture(webhookAvatar);
    constexpr float previewAvatarSize = 38.0f;
    if (avatarTexture && avatarTexture->view)
    {
        DrawPreviewImageRounded(avatarTexture->view, ImVec2(previewAvatarSize, previewAvatarSize),
            previewAvatarSize * 0.5f, GetImageReveal(webhookAvatar));
    }
    else
    {
        draw->AddCircleFilled(ImVec2(avatarPos.x + previewAvatarSize * 0.5f,
            avatarPos.y + previewAvatarSize * 0.5f), previewAvatarSize * 0.5f - 1.0f,
            IM_COL32(73, 91, 124, 255));

        size_t firstCharBytes = 1;
        if (!webhookName.empty())
        {
            const unsigned char first = static_cast<unsigned char>(webhookName[0]);
            if ((first & 0xE0u) == 0xC0u) firstCharBytes = 2;
            else if ((first & 0xF0u) == 0xE0u) firstCharBytes = 3;
            else if ((first & 0xF8u) == 0xF0u) firstCharBytes = 4;
            firstCharBytes = (std::min)(firstCharBytes, webhookName.size());
        }
        const std::string initialText = webhookName.empty() ? "W" : webhookName.substr(0, firstCharBytes);
        ImFont* initialFont = g_fontBold ? g_fontBold : ImGui::GetFont();
        const float initialFontSize = 16.0f;
        const ImVec2 initialSize = initialFont->CalcTextSizeA(initialFontSize, FLT_MAX, 0.0f,
            initialText.c_str(), initialText.c_str() + initialText.size());
        draw->AddText(initialFont, initialFontSize,
            ImVec2(avatarPos.x + (previewAvatarSize - initialSize.x) * 0.5f,
                avatarPos.y + (previewAvatarSize - initialSize.y) * 0.5f),
            IM_COL32(235, 241, 252, 255), initialText.c_str(), initialText.c_str() + initialText.size());
        ImGui::Dummy(ImVec2(previewAvatarSize, previewAvatarSize));
    }

    ImGui::SameLine(0.0f, 11.0f);
    ImGui::BeginGroup();
    const char* displayName = webhookName.empty() ? "Webhook" : webhookName.c_str();
    ImFont* displayFont = g_fontBold ? g_fontBold : ImGui::GetFont();
    constexpr float displayFontSize = 19.0f;
    const ImVec2 displayNameSize = displayFont->CalcTextSizeA(displayFontSize, FLT_MAX, 0.0f,
        displayName, nullptr);
    const ImVec2 displayNamePos = ImGui::GetCursorScreenPos();
    draw->AddText(displayFont, displayFontSize, displayNamePos,
        IM_COL32(244, 247, 252, 255), displayName);
    ImGui::Dummy(ImVec2(displayNameSize.x, displayFontSize + 3.0f));
    ImGui::TextDisabled("Webhook");
    ImGui::EndGroup();

    if (content && content[0])
    {
        ImGui::Spacing();
        ImGui::Dummy(ImVec2(0.0f, 2.0f));
        DrawFormattedTextWithBar(std::string(content), 27.0f, g_messagePreviewColor, g_messagePreviewColor,
            g_messageUsePreviewColor, g_messageShowPreviewStripe, ImVec4(0.94f, 0.95f, 0.98f, 1.0f));
    }
    else if (embeds.empty())
    {
        ImGui::TextDisabled("%s", "Preview will appear here.");
    }

    for (int i = 0; i < static_cast<int>(embeds.size()); ++i)
    {
        const EmbedData& e = embeds[static_cast<size_t>(i)];
        if (!HasEmbedData(e))
            continue;
        ImGui::Spacing();
        DrawEmbedPreview(e, i);
    }

    ImGui::EndChild();
}

// Application
int WINAPI WinMain(
    _In_ HINSTANCE hInstance,
    _In_opt_ HINSTANCE hPrevInstance,
    _In_ LPSTR lpCmdLine,
    _In_ int nCmdShow)
{
    (void)hInstance;
    (void)hPrevInstance;
    (void)lpCmdLine;

    const HRESULT comInitResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool comInitialized = SUCCEEDED(comInitResult);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_CLASSDC | CS_DBLCLKS;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"WebhookStudioWindow";

    if (!RegisterClassExW(&wc))
    {
        if (comInitialized) CoUninitialize();
        return 1;
    }

    HWND hwnd = CreateWindowW(
        wc.lpszClassName,
        L"Webhook Studio",
        WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU,
        100, 100, 1320, 860,
        nullptr, nullptr, wc.hInstance, nullptr);

    if (!hwnd)
    {
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
        if (comInitialized) CoUninitialize();
        return 1;
    }

    HICON icon = static_cast<HICON>(LoadImageW(
        wc.hInstance,
        MAKEINTRESOURCEW(IDI_ICON1),
        IMAGE_ICON,
        32, 32,
        LR_DEFAULTCOLOR));

    if (icon)
    {
        SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
        SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon));
    }

    if (!CreateDeviceD3D(hwnd))
    {
        CleanupDeviceD3D();
        DestroyWindow(hwnd);
        if (icon) DestroyIcon(icon);
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
        if (comInitialized) CoUninitialize();
        return 1;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    g_fontRegular = io.Fonts->AddFontFromFileTTF(
        "C:\\Windows\\Fonts\\segoeui.ttf",
        16.0f,
        nullptr,
        io.Fonts->GetGlyphRangesCyrillic());
    if (!g_fontRegular)
        g_fontRegular = io.Fonts->AddFontDefault();
    g_fontBold = io.Fonts->AddFontFromFileTTF(
        "C:\\Windows\\Fonts\\segoeuib.ttf",
        16.0f,
        nullptr,
        io.Fonts->GetGlyphRangesCyrillic());
    g_fontItalic = io.Fonts->AddFontFromFileTTF(
        "C:\\Windows\\Fonts\\segoeuii.ttf",
        16.0f,
        nullptr,
        io.Fonts->GetGlyphRangesCyrillic());
    g_fontBoldItalic = io.Fonts->AddFontFromFileTTF(
        "C:\\Windows\\Fonts\\segoeuiz.ttf",
        16.0f,
        nullptr,
        io.Fonts->GetGlyphRangesCyrillic());

    ApplyDiscohookStyle();

    const bool win32Ready = ImGui_ImplWin32_Init(hwnd);
    const bool dx11Ready = win32Ready && ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);
    if (!win32Ready || !dx11Ready)
    {
        if (win32Ready)
            ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        CleanupDeviceD3D();
        DestroyWindow(hwnd);
        if (icon) DestroyIcon(icon);
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
        if (comInitialized) CoUninitialize();
        return 1;
    }

    LoadExample();

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    bool done = false;
    while (!done)
    {
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT)
                done = true;
        }
        if (done)
            break;

        ++g_previewFrame;
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        const float transitionDt = (std::min)(io.DeltaTime, 0.05f);
        if (g_closeAnimationActive)
            g_closeAnimationProgress = (std::min)(1.0f, g_closeAnimationProgress + transitionDt * 4.8f);
        if (g_minimizeAnimationActive)
            g_minimizeAnimationProgress = (std::min)(1.0f, g_minimizeAnimationProgress + transitionDt * 5.0f);
        if (g_restoreAnimationActive)
            g_restoreAnimationProgress = (std::min)(1.0f, g_restoreAnimationProgress + transitionDt * 3.2f);

        ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::Begin(
            "##main",
            nullptr,
            ImGuiWindowFlags_NoTitleBar |
            ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoBringToFrontOnFocus);

        WSUI::DrawBackdrop();
        WSUI::ApplyScenePalette();
        DrawCustomTitleBar(hwnd);
        ImGui::SetCursorPosY(66.0f);

        const float buttonGroupWidth = 88.0f + ImGui::GetStyle().ItemSpacing.x + 92.0f;
        ImGui::SetCursorPosX(ImGui::GetWindowContentRegionMax().x - buttonGroupWidth);
        if (WSUI::Button("Restore", ImVec2(88.0f, 27.0f), WSUI::ButtonNeutral))
            LoadExample();
        ImGui::SameLine();
        if (WSUI::Button("Clear all", ImVec2(92.0f, 27.0f), WSUI::ButtonDanger))
            ClearMessage();

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        const ImVec2 available = ImGui::GetContentRegionAvail();
        const float leftWidth = (std::max)(440.0f, available.x * 0.52f);

        ImGui::BeginChild("##editorPanel", ImVec2(leftWidth, 0.0f), true);
        WSUI::DrawPanelChrome();
        WSUI::SectionHeader("Message");
        ImGui::Spacing();

        ImGui::PushItemWidth(-1.0f);
        const bool webhookChanged = ImGui::InputTextWithHint(
            "##webhook",
            "Paste webhook url...",
            g_webhookBuf,
            sizeof(g_webhookBuf));
        const bool webhookEditFinished = ImGui::IsItemDeactivatedAfterEdit();
        WSUI::DrawInputFocusGlow();
        ImGui::PopItemWidth();

        static std::string pendingProfileUrl;
        static double profileLookupDeadline = 0.0;
        if (webhookChanged || webhookEditFinished)
        {
            const std::string currentUrl = g_webhookBuf;
            const bool looksLikeWebhook =
                currentUrl.rfind("https://discord.com/api/webhooks/", 0) == 0 ||
                currentUrl.rfind("https://discordapp.com/api/webhooks/", 0) == 0;

            g_webhookProfileGeneration.fetch_add(1);
            pendingProfileUrl = looksLikeWebhook ? currentUrl : std::string();
            profileLookupDeadline = ImGui::GetTime() + (webhookEditFinished ? 0.18 : 0.65);

            {
                std::unique_lock<std::mutex> profileLock(g_webhookProfileMutex);
                g_webhookDisplayName = "Webhook";
                g_webhookAvatarPath.clear();
            }
        }

        if (!pendingProfileUrl.empty() && ImGui::GetTime() >= profileLookupDeadline &&
            !g_webhookProfileLoading.load() && pendingProfileUrl == g_webhookBuf)
        {
            const std::string lookupUrl = pendingProfileUrl;
            if (StartWebhookProfileLookup(lookupUrl))
                pendingProfileUrl.clear();
        }

        ImGui::Spacing();
        const size_t contentLength = CountUtf8Characters(g_contentBuf);
        ImGui::TextDisabled("Message content");
        ImGui::SameLine();
        if (contentLength > 2000)
            ImGui::TextColored(ImVec4(1.0f, 0.38f, 0.38f, 1.0f), "%zu / 2000", contentLength);
        else
            ImGui::TextDisabled("%zu / 2000", contentLength);

        DrawMessageTextEditor();

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::TextUnformatted("Embeds");
        ImGui::SameLine();
        ImGui::TextDisabled("(%d / %d)", static_cast<int>(g_embeds.size()), MAX_EMBEDS);
        ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - 118.0f);
        if (WSUI::Button("+ Add Embed", ImVec2(116.0f, 26.0f), WSUI::ButtonPrimary))
            AddEmbed();

        if (g_embeds.empty())
        {
            ImGui::Spacing();
            ImGui::TextDisabled("%s", "No embeds yet. Add one to create a Discord-style rich message.");
        }
        else
        {
            const float embedTabGap = 6.0f;
            const float embedTabWidth = (ImGui::GetContentRegionAvail().x -
                embedTabGap * (static_cast<float>(g_embeds.size()) - 1.0f)) /
                static_cast<float>((std::max)(1, static_cast<int>(g_embeds.size())));
            ImGui::PushID("embedTabs");
            for (int i = 0; i < static_cast<int>(g_embeds.size()); ++i)
            {
                if (i > 0) ImGui::SameLine(0.0f, embedTabGap);
                char label[32]{};
                sprintf_s(label, "Embed %d", i + 1);
                if (WSUI::StyleChip(label, g_selectedEmbed == i, embedTabWidth))
                    g_selectedEmbed = i;
            }
            ImGui::PopID();

            if (g_selectedEmbed >= 0 && g_selectedEmbed < static_cast<int>(g_embeds.size()))
            {
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                ImGui::Text("%s %d", "Edit embed", g_selectedEmbed + 1);
                const float rightPad = 10.0f;
                const float groupWidth = 88.0f + ImGui::GetStyle().ItemSpacing.x + 76.0f;
                ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - groupWidth - rightPad);
                if (WSUI::Button("Duplicate", ImVec2(88.0f, 24.0f), WSUI::ButtonNeutral))
                    DuplicateSelectedEmbed();
                ImGui::SameLine();
                if (WSUI::Button("Remove", ImVec2(76.0f, 24.0f), WSUI::ButtonDanger))
                    RemoveSelectedEmbed();

                if (g_selectedEmbed >= 0 && g_selectedEmbed < static_cast<int>(g_embeds.size()))
                {
                    static int previousSelectedEmbed = -1;
                    static float editorReveal = 1.0f;
                    if (previousSelectedEmbed != g_selectedEmbed)
                    {
                        previousSelectedEmbed = g_selectedEmbed;
                        editorReveal = 0.0f;
                    }
                    const float revealDt = (std::min)(ImGui::GetIO().DeltaTime, 0.05f);
                    editorReveal += (1.0f - editorReveal) * (1.0f - std::exp(-12.0f * revealDt));
                    const float savedY = ImGui::GetCursorPosY();
                    ImGui::SetCursorPosY(savedY + (1.0f - editorReveal) * 8.0f);
                    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, editorReveal);
                    DrawEmbedEditor(g_embeds[static_cast<size_t>(g_selectedEmbed)], g_selectedEmbed, hwnd);
                    ImGui::PopStyleVar();
                }
            }
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        const bool sending = g_sendInProgress.load();
        if (sending)
        {
            WSUI::Button("Sending message...", ImVec2(-1.0f, 38.0f), WSUI::ButtonPrimary, false);
            const ImVec2 buttonMin = ImGui::GetItemRectMin();
            const ImVec2 buttonMax = ImGui::GetItemRectMax();
            WSUI::Spinner(
                ImVec2(buttonMax.x - 22.0f, (buttonMin.y + buttonMax.y) * 0.5f),
                7.0f,
                IM_COL32(245, 247, 255, 245),
                2.0f);
        }
        else if (WSUI::Button("Send message", ImVec2(-1.0f, 38.0f), WSUI::ButtonPrimary))
        {
            const std::string url = g_webhookBuf;
            const std::string content = g_contentBuf;
            const std::vector<EmbedData> embedsCopy = g_embeds;

            if (url.empty())
            {
                SetStatus("Webhook URL is empty.");
            }
            else
            {
                const std::string validation = ValidateMessage(content, embedsCopy);
                if (!validation.empty())
                    SetStatus(validation);
                else
                    StartWebhookSend(url, content, embedsCopy, g_messageShowPreviewStripe, g_messagePreviewColor);
            }
        }

        const std::string status = GetStatus();
        if (sending || status != "Ready")
        {
            ImGui::Spacing();
            ImGui::BeginChild("##sendStatus", ImVec2(0.0f, 40.0f), true);
            const bool sendSucceeded = status.rfind("Message sent successfully", 0) == 0;
            const ImVec4 statusColor = sending
                ? ImVec4(0.53f, 0.76f, 1.00f, 1.0f)
                : (sendSucceeded
                    ? ImVec4(0.48f, 0.84f, 0.68f, 1.0f)
                    : ImVec4(0.91f, 0.72f, 0.72f, 1.0f));
            ImGui::TextColored(statusColor, "%s", status.c_str());
            ImGui::EndChild();
        }

        ImGui::EndChild();

        ImGui::SameLine();
        DrawPreview(g_embeds, g_contentBuf);

        ImGui::End();
        WSUI::DrawLaunchReveal();
        if (g_closeAnimationActive)
            WSUI::DrawCloseTransition(g_closeAnimationProgress);
        else if (g_minimizeAnimationActive)
            WSUI::DrawMinimizeTransition(g_minimizeAnimationProgress);
        else if (g_restoreAnimationActive)
            WSUI::DrawRestoreTransition(g_restoreAnimationProgress);

        ImGui::Render();
        const float clearColor[4] = { 0.045f, 0.060f, 0.088f, 1.0f };
        if (g_mainRenderTargetView)
        {
            g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
            g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clearColor);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        }
        g_pSwapChain->Present(1, 0);
        PurgeUnusedPreviewTextures();

        if (g_minimizeAnimationActive && g_minimizeAnimationProgress >= 1.0f)
        {
            g_minimizeAnimationActive = false;
            ShowWindow(hwnd, SW_MINIMIZE);
        }
        if (g_restoreAnimationActive && g_restoreAnimationProgress >= 1.0f)
            g_restoreAnimationActive = false;
        if (g_closeAnimationActive && g_closeAnimationProgress >= 1.0f)
        {
            g_closeAnimationActive = false;
            DestroyWindow(hwnd);
            done = true;
        }
    }

    if (g_sendThread.joinable())
        g_sendThread.join();
    if (g_webhookProfileThread.joinable())
        g_webhookProfileThread.join();

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    ClearPreviewTextures();
    DeleteWebhookAvatarTempFiles();
    CleanupDeviceD3D();

    if (IsWindow(hwnd))
        DestroyWindow(hwnd);
    if (icon)
        DestroyIcon(icon);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    if (comInitialized) CoUninitialize();
    return 0;
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{

    if (msg == WM_NCCALCSIZE)
        return 0;
    if (msg == WM_NCPAINT)
        return 0;
    if (msg == WM_NCACTIVATE)
        return TRUE;

    if (msg == WM_NCHITTEST)
    {
        POINT point{};
        point.x = static_cast<LONG>(static_cast<short>(LOWORD(lParam)));
        point.y = static_cast<LONG>(static_cast<short>(HIWORD(lParam)));
        ScreenToClient(hWnd, &point);

        RECT client{};
        GetClientRect(hWnd, &client);
        const int border = 6;

        if (!IsZoomed(hWnd))
        {
            const bool left = point.x < border;
            const bool right = point.x >= client.right - border;
            const bool top = point.y < border;
            const bool bottom = point.y >= client.bottom - border;

            if (top && left) return HTTOPLEFT;
            if (top && right) return HTTOPRIGHT;
            if (bottom && left) return HTBOTTOMLEFT;
            if (bottom && right) return HTBOTTOMRIGHT;
            if (left) return HTLEFT;
            if (right) return HTRIGHT;
            if (top) return HTTOP;
            if (bottom) return HTBOTTOM;
        }

        if (point.y >= border && point.y < 61 && point.x >= border && point.x < client.right - 270)
            return HTCAPTION;
        return HTCLIENT;
    }

    if (msg == WM_KEYDOWN && wParam == VK_F11)
    {
        ShowWindow(hWnd, IsZoomed(hWnd) ? SW_RESTORE : SW_MAXIMIZE);
        return 0;
    }
    if (msg == WM_SYSKEYDOWN && wParam == VK_RETURN && (lParam & (1LL << 29)) != 0)
    {
        ShowWindow(hWnd, IsZoomed(hWnd) ? SW_RESTORE : SW_MAXIMIZE);
        return 0;
    }

    if (msg == WM_CLOSE)
    {
        if (!g_closeAnimationActive)
        {
            g_closeAnimationActive = true;
            g_closeAnimationProgress = 0.0f;
            g_minimizeAnimationActive = false;
        }
        return 0;
    }

    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg)
    {
    case WM_SIZE:
    {
        if (wParam == SIZE_MINIMIZED)
        {
            g_windowWasMinimized = true;
            return 0;
        }
        if (g_windowWasMinimized)
        {
            g_windowWasMinimized = false;
            g_restoreAnimationActive = true;
            g_restoreAnimationProgress = 0.0f;
        }
        const bool zoomedNow = IsZoomed(hWnd) != FALSE;
        if (zoomedNow != g_windowWasZoomed)
        {
            g_windowWasZoomed = zoomedNow;
            g_restoreAnimationActive = true;
            g_restoreAnimationProgress = 0.0f;
        }
        if (g_pd3dDevice && g_pSwapChain && wParam != SIZE_MINIMIZED)
        {
            const UINT width = static_cast<UINT>(LOWORD(lParam));
            const UINT height = static_cast<UINT>(HIWORD(lParam));
            if (width > 0 && height > 0)
            {
                if (g_pd3dDeviceContext)
                    g_pd3dDeviceContext->OMSetRenderTargets(0, nullptr, nullptr);
                CleanupRenderTarget();
                if (SUCCEEDED(g_pSwapChain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0)))
                    CreateRenderTarget();
            }
        }
        return 0;
    }

    case WM_GETMINMAXINFO:
    {
        MINMAXINFO* limits = reinterpret_cast<MINMAXINFO*>(lParam);
        if (limits)
        {
            limits->ptMinTrackSize.x = 980;
            limits->ptMinTrackSize.y = 650;

            HMONITOR monitor = MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
            MONITORINFO monitorInfo{};
            monitorInfo.cbSize = sizeof(monitorInfo);
            if (monitor && GetMonitorInfoW(monitor, &monitorInfo))
            {
                limits->ptMaxPosition.x = monitorInfo.rcWork.left - monitorInfo.rcMonitor.left;
                limits->ptMaxPosition.y = monitorInfo.rcWork.top - monitorInfo.rcMonitor.top;
                limits->ptMaxSize.x = monitorInfo.rcWork.right - monitorInfo.rcWork.left;
                limits->ptMaxSize.y = monitorInfo.rcWork.bottom - monitorInfo.rcWork.top;
            }
        }
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_SYSCOMMAND:
        if ((wParam & 0xFFF0) == SC_KEYMENU)
            return 0;
        if ((wParam & 0xFFF0) == SC_MINIMIZE)
        {
            g_minimizeAnimationActive = true;
            g_minimizeAnimationProgress = 0.0f;
            return 0;
        }
        break;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

bool CreateDeviceD3D(HWND hWnd)
{
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL featureLevel{};
    const D3D_FEATURE_LEVEL featureLevels[] = {
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_0
    };

    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        0,
        featureLevels,
        static_cast<UINT>(sizeof(featureLevels) / sizeof(featureLevels[0])),
        D3D11_SDK_VERSION,
        &sd,
        &g_pSwapChain,
        &g_pd3dDevice,
        &featureLevel,
        &g_pd3dDeviceContext);

    if (FAILED(hr))
    {
        hr = D3D11CreateDeviceAndSwapChain(
            nullptr,
            D3D_DRIVER_TYPE_WARP,
            nullptr,
            0,
            featureLevels,
            static_cast<UINT>(sizeof(featureLevels) / sizeof(featureLevels[0])),
            D3D11_SDK_VERSION,
            &sd,
            &g_pSwapChain,
            &g_pd3dDevice,
            &featureLevel,
            &g_pd3dDeviceContext);
    }

    if (FAILED(hr))
        return false;

    CreateRenderTarget();
    return g_mainRenderTargetView != nullptr;
}

void CleanupDeviceD3D()
{
    CleanupRenderTarget();
    if (g_pSwapChain)
    {
        g_pSwapChain->Release();
        g_pSwapChain = nullptr;
    }
    if (g_pd3dDeviceContext)
    {
        g_pd3dDeviceContext->Release();
        g_pd3dDeviceContext = nullptr;
    }
    if (g_pd3dDevice)
    {
        g_pd3dDevice->Release();
        g_pd3dDevice = nullptr;
    }
}

void CreateRenderTarget()
{
    if (!g_pSwapChain || !g_pd3dDevice)
        return;

    ID3D11Texture2D* backBuffer = nullptr;
    if (SUCCEEDED(g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer))) && backBuffer)
    {
        g_pd3dDevice->CreateRenderTargetView(backBuffer, nullptr, &g_mainRenderTargetView);
        backBuffer->Release();
    }
}

void CleanupRenderTarget()
{
    if (g_mainRenderTargetView)
    {
        g_mainRenderTargetView->Release();
        g_mainRenderTargetView = nullptr;
    }
}