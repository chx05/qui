/*
 * ============================================================================
 *  ModernUIKit — single-file cross-platform C++ + Raylib UI kit
 * ============================================================================
 *  Pure Raylib (Windows / macOS / Linux) replication of the ModernUIKit
 *  demo: borderless floating rounded "card" login window, animated checkbox /
 *  button / modal / tabs, macOS-style traffic lights, drag-to-move, edge
 *  resize, and animated pop transition to the maximizable main panel.
 *
 *  File layout:
 *    SECTION 0 — Includes & configuration
 *    SECTION 1 — Cross-platform Raylib backend (shaders, HiDPI, scissor, window)
 *    SECTION 2 — UI component library                <-- the reusable part
 *    SECTION 3 — Application (this particular login-form demo)
 *    SECTION 4 — Backend implementation (GLSL SDF + Win32 layered presenter)
 *
 *  Build (C++17 + Raylib 5.0+):
 *    Windows (MinGW): g++ -std=c++17 main.cpp -lraylib -lopengl32 -lgdi32 -luser32 -lwinmm -O2 -o app.exe
 *    macOS:           clang++ -std=c++17 main.cpp -lraylib -framework OpenGL -framework Cocoa -framework IOKit -framework CoreVideo -O2 -o app
 *    Linux:           g++ -std=c++17 main.cpp -lraylib -lGL -lm -lpthread -ldl -lrt -lX11 -O2 -o app
 * ============================================================================
 */

 // ============================================================================
 // SECTION 0 — Includes & configuration
 // ============================================================================
#define NOMINMAX
#include "raylib.h"
#include "rlgl.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

// ============================================================================
// SECTION 1 — Cross-platform Raylib backend (forward declarations)
// ============================================================================
namespace Backend {

    struct UiFont {
        Font font = {};
        float ptSize = 16.0f;
        bool ownsFont = false;
    };

    bool Init();
    void Shutdown();

    float GetFbScale();
    float GetUiScale();
    float GetFontDpiScale();

    UiFont LoadUiFont(const char* path, float ptSize, float weight = 0.0f);
    void UnloadUiFont(UiFont& f);
    Vector2 MeasureUiText(const UiFont& f, const char* text, float fontSize, float spacing = 0.0f);
    void DrawUiText(const UiFont& f, const char* text, Vector2 pos, float fontSize, Color tint, float spacing = 0.0f);

    void PushScissor(Rectangle rect);
    void PopScissor();
    bool IsPointInScissor(Vector2 p);

    void DrawSdfRect(Rectangle box, float radius, Color fillColor,
        float borderWidth = 0.0f, Color borderColor = BLANK,
        float shadowSpread = 0.0f, Vector2 shadowOffset = { 0.0f, 0.0f }, Color shadowColor = BLANK,
        Color rimColor = BLANK);
    void DrawSdfLine(Vector2 a, Vector2 b, float thickness, Color color);

    void BeginUiFrame();
    void EndUiFrame();
    void BeginPopPass();
    void EndPopPass(Vector2 center, float alpha, float scale);

    void BeginUiBlend();
    void EndUiBlend();

    // Cross-platform window, input & cursor wrappers
    Vector2 GetScreenMousePos();
    Vector2 GetAppWindowPos();
    void SetAppWindowPos(int x, int y);
    void SetAppWindowSize(int logicalW, int logicalH);
    void CenterWindowOnCurrentMonitor(int logicalW, int logicalH);
    void FitWindowToMonitorWorkArea(int insetLogical);
    void MinimizeAppWindow();
    void MaximizeAppWindow();
    void RestoreAppWindow();
    bool IsAppMaximized();
    bool ShouldCloseApp();
    void ApplyMouseCursor(int cursor);
    bool IsHomeKeyPressed();
    bool IsEndKeyPressed();
    bool IsHomeEndShiftForced();
    bool IsNumLockOn();
    void ClearTransientInput();

    void EnableDpiAwareness();

} // namespace Backend

// ============================================================================
// SECTION 2 — UI component library  (reuse this in any future demo)
// ============================================================================
namespace UI {

    struct RGBA {
        uint8_t r;
        uint8_t g;
        uint8_t b;
        uint8_t a;

        constexpr RGBA(uint8_t r = 0, uint8_t g = 0, uint8_t b = 0, uint8_t a = 255)
            : r(r), g(g), b(b), a(a) {
        }

        static RGBA FromFloat(float r, float g, float b, float a = 1.0f) {
            auto clampByte = [](float v) -> uint8_t {
                return (uint8_t)(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
                };
            return RGBA(clampByte(r), clampByte(g), clampByte(b), clampByte(a));
        }

        Color ToColor() const { return Color{ r, g, b, a }; }

        static RGBA Lerp(RGBA a, RGBA b, float t) {
            t = std::clamp(t, 0.0f, 1.0f);
            return RGBA(
                (uint8_t)(a.r + (b.r - a.r) * t + 0.5f),
                (uint8_t)(a.g + (b.g - a.g) * t + 0.5f),
                (uint8_t)(a.b + (b.b - a.b) * t + 0.5f),
                (uint8_t)(a.a + (b.a - a.a) * t + 0.5f)
            );
        }

        RGBA WithAlpha(float alphaMul) const {
            return RGBA(r, g, b, (uint8_t)std::clamp((float)a * alphaMul, 0.0f, 255.0f));
        }
    };

    inline uint32_t HashId(const char* str) {
        uint32_t h = 2166136261u;
        if (!str) return h;
        while (*str) {
            h ^= (uint8_t)(*str++);
            h *= 16777619u;
        }
        return h;
    }

    inline uint32_t HashIdWithSeed(const char* str, uint32_t seed) {
        uint32_t h = 2166136261u ^ seed;
        if (str) {
            while (*str) {
                h ^= (uint8_t)(*str++);
                h *= 16777619u;
            }
        }
        return h;
    }

    inline float LerpF(float a, float b, float t) { return a + (b - a) * std::clamp(t, 0.0f, 1.0f); }

    // ------------------------------------------------------------------
    // Theme
    // ------------------------------------------------------------------

    enum ColorSlot {
        Col_WindowBg = 0,
        Col_PopupBg,
        Col_Border,
        Col_FrameBg,
        Col_FrameBgHovered,
        Col_FrameBgActive,
        Col_Button,
        Col_ButtonHovered,
        Col_ButtonActive,
        Col_CheckMark,
        Col_Text,
        Col_TextDisabled,
        Col_ScrollbarGrab,
        Col_ScrollbarGrabHovered,
        Col_ScrollbarGrabActive,
        Col_Count
    };

    struct Style {
        float windowRounding = 16.0f;
        float frameRounding = 9.0f;
        float popupRounding = 16.0f;
        Vector2 windowPadding = { 24.0f, 24.0f };
        Vector2 framePadding = { 12.0f, 8.0f };
        Vector2 itemSpacing = { 10.0f, 12.0f };
        Vector2 itemInnerSpacing = { 10.0f, 0.0f };
        float windowBorderSize = 1.0f;
        float frameBorderSize = 1.0f;
        float popupBorderSize = 1.0f;
        float scrollbarSize = 3.0f;
        RGBA colors[Col_Count] = {};
    };

    static Style s_style;
    static std::vector<std::pair<ColorSlot, RGBA>> s_colorStack;
    static std::vector<std::pair<int, float>> s_floatVarStack;

    enum StyleVar {
        Var_WindowRounding = 0,
        Var_PopupRounding,
        Var_ScrollbarSize,
    };

    inline Style& GetStyle() { return s_style; }

    inline void PushStyleColor(ColorSlot slot, RGBA color) {
        s_colorStack.push_back({ slot, s_style.colors[slot] });
        s_style.colors[slot] = color;
    }

    inline void PopStyleColor(int count = 1) {
        while (count-- > 0 && !s_colorStack.empty()) {
            auto [slot, prev] = s_colorStack.back();
            s_colorStack.pop_back();
            s_style.colors[slot] = prev;
        }
    }

    inline void PushStyleVar(StyleVar var, float val) {
        float prev = 0.0f;
        if (var == Var_WindowRounding) { prev = s_style.windowRounding; s_style.windowRounding = val; }
        else if (var == Var_PopupRounding) { prev = s_style.popupRounding; s_style.popupRounding = val; }
        else if (var == Var_ScrollbarSize) { prev = s_style.scrollbarSize; s_style.scrollbarSize = val; }
        s_floatVarStack.push_back({ (int)var, prev });
    }

    inline void PopStyleVar(int count = 1) {
        while (count-- > 0 && !s_floatVarStack.empty()) {
            auto [var, prev] = s_floatVarStack.back();
            s_floatVarStack.pop_back();
            if (var == Var_WindowRounding) s_style.windowRounding = prev;
            else if (var == Var_PopupRounding) s_style.popupRounding = prev;
            else if (var == Var_ScrollbarSize) s_style.scrollbarSize = prev;
        }
    }

    void ApplyTheme(float dpiScale) {
        Style& s = s_style;
        s.windowRounding = 16.0f * dpiScale;
        s.frameRounding = 9.0f * dpiScale;
        s.popupRounding = 16.0f * dpiScale;
        s.windowPadding = { 24.0f * dpiScale, 24.0f * dpiScale };
        s.framePadding = { 12.0f * dpiScale, 8.0f * dpiScale };
        s.itemSpacing = { 10.0f * dpiScale, 12.0f * dpiScale };
        s.itemInnerSpacing = { 10.0f * dpiScale, 0.0f };
        s.windowBorderSize = 1.0f * dpiScale;
        s.frameBorderSize = 1.0f * dpiScale;
        s.popupBorderSize = 1.0f * dpiScale;
        s.scrollbarSize = 3.0f * dpiScale;

        s.colors[Col_WindowBg] = RGBA::FromFloat(0.09f, 0.09f, 0.11f, 1.0f);
        s.colors[Col_PopupBg] = RGBA::FromFloat(0.12f, 0.12f, 0.15f, 1.0f);
        s.colors[Col_Border] = RGBA::FromFloat(0.26f, 0.26f, 0.32f, 0.85f);
        s.colors[Col_FrameBg] = RGBA::FromFloat(0.06f, 0.06f, 0.08f, 1.0f);
        s.colors[Col_FrameBgHovered] = RGBA::FromFloat(0.12f, 0.12f, 0.15f, 1.0f);
        s.colors[Col_FrameBgActive] = RGBA::FromFloat(0.15f, 0.15f, 0.18f, 1.0f);
        s.colors[Col_Button] = RGBA::FromFloat(0.39f, 0.35f, 0.95f, 1.0f);
        s.colors[Col_ButtonHovered] = RGBA::FromFloat(0.45f, 0.42f, 0.98f, 1.0f);
        s.colors[Col_ButtonActive] = RGBA::FromFloat(0.32f, 0.28f, 0.85f, 1.0f);
        s.colors[Col_CheckMark] = RGBA::FromFloat(0.95f, 0.95f, 0.98f, 1.0f);
        s.colors[Col_Text] = RGBA::FromFloat(0.96f, 0.96f, 0.97f, 1.0f);
        s.colors[Col_TextDisabled] = RGBA::FromFloat(0.50f, 0.50f, 0.53f, 1.0f);
        s.colors[Col_ScrollbarGrab] = RGBA::FromFloat(0.39f, 0.35f, 0.95f, 0.4f);
        s.colors[Col_ScrollbarGrabHovered] = RGBA::FromFloat(0.45f, 0.42f, 0.98f, 0.8f);
        s.colors[Col_ScrollbarGrabActive] = RGBA::FromFloat(0.32f, 0.28f, 0.85f, 1.0f);
    }

    // ------------------------------------------------------------------
    // Layout, font, popup & interaction state
    // ------------------------------------------------------------------

    struct LayoutScope {
        Rectangle bounds = {};
        float padX = 0.0f;
        float padY = 0.0f;
        float cursorX = 0.0f;
        float cursorY = 0.0f;
        float prevItemMaxX = 0.0f;
        float prevItemY = 0.0f;
        float prevItemH = 0.0f;
        float maxContentY = 0.0f;
    };

    struct UiContext {
        std::vector<LayoutScope> scopes;
        std::vector<std::pair<const Backend::UiFont*, float>> fontStack;
        const Backend::UiFont* defaultFont = nullptr;
        float defaultFontSize = 16.0f;

        float contentAlpha = 1.0f;
        float nextItemWidth = 0.0f;
        bool sameLinePending = false;
        float sameLineOffsetX = 0.0f;
        float sameLineSpacing = 0.0f;

        Rectangle lastItemRect = {};
        bool anyItemHovered = false;
        bool anyItemActive = false;

        uint32_t focusedInputId = 0;
        uint32_t activeItemId = 0;
        std::vector<uint32_t> inputOrder;
        int requestedCursor = MOUSE_CURSOR_DEFAULT;

        std::unordered_map<uint32_t, bool> openPopups;
        std::unordered_map<uint32_t, bool> popupJustOpened;
        Vector2 nextPopupPos = { 0.0f, 0.0f };
        bool hasNextPopupPos = false;
        bool popupActiveLastFrame = false;
        bool popupActiveThisFrame = false;
        bool bypassPopupBlock = false;
        std::vector<std::function<void()>> deferredOverlays;

        bool draggingWindow = false;
        Vector2 dragStartMouseScreen = {};
        Vector2 dragStartWinPos = {};

        int resizeEdges = 0;
        Vector2 resizeStartMouseScreen = {};
        Vector2 resizeStartWinPos = {};
        Vector2 resizeStartWinSize = {};
    };

    static UiContext s_ctx;

    inline LayoutScope& CurScope() { return s_ctx.scopes.back(); }

    inline const Backend::UiFont* CurrentFont(float* outSize = nullptr) {
        if (!s_ctx.fontStack.empty()) {
            const auto& top = s_ctx.fontStack.back();
            if (outSize) *outSize = (top.second > 0.0f) ? top.second : (top.first ? top.first->ptSize : s_ctx.defaultFontSize);
            return top.first;
        }
        if (outSize) *outSize = s_ctx.defaultFont ? s_ctx.defaultFont->ptSize : s_ctx.defaultFontSize;
        return s_ctx.defaultFont;
    }

    inline void SetDefaultFont(const Backend::UiFont* font, float size = -1.0f) {
        s_ctx.defaultFont = font;
        s_ctx.defaultFontSize = (size > 0.0f) ? size : (font ? font->ptSize : 16.0f);
    }

    inline void PushFont(const Backend::UiFont* font, float size = -1.0f) {
        float sz = (size > 0.0f) ? size : (font ? font->ptSize : s_ctx.defaultFontSize);
        s_ctx.fontStack.push_back({ font, sz });
    }

    inline void PopFont() {
        if (!s_ctx.fontStack.empty()) s_ctx.fontStack.pop_back();
    }

    inline Color ApplyContentAlpha(Color c) {
        if (s_ctx.contentAlpha >= 0.999f) return c;
        c.a = (uint8_t)std::clamp((float)c.a * s_ctx.contentAlpha, 0.0f, 255.0f);
        return c;
    }

    inline void BeginFrame() {
        s_ctx.anyItemHovered = false;
        s_ctx.anyItemActive = false;
        s_ctx.requestedCursor = MOUSE_CURSOR_DEFAULT;
        s_ctx.popupActiveLastFrame = s_ctx.popupActiveThisFrame;
        s_ctx.popupActiveThisFrame = false;
        s_ctx.bypassPopupBlock = false;
        s_ctx.inputOrder.clear();
        s_ctx.deferredOverlays.clear();
        for (auto& kv : s_ctx.popupJustOpened) kv.second = false;
    }

    inline void EndFrame() {
        if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            s_ctx.activeItemId = 0;
        }
        Backend::ClearTransientInput();
        Backend::ApplyMouseCursor(s_ctx.requestedCursor);
    }

    inline bool IsInputBlocked() {
        return s_ctx.popupActiveLastFrame && !s_ctx.bypassPopupBlock;
    }

    inline Rectangle PlaceWidget(float width, float height) {
        LayoutScope& sc = CurScope();
        float x = sc.cursorX;
        float y = sc.cursorY;

        if (s_ctx.sameLinePending) {
            x = (s_ctx.sameLineOffsetX > 0.0f) ? (sc.bounds.x + s_ctx.sameLineOffsetX) : (sc.prevItemMaxX + s_ctx.sameLineSpacing);
            y = sc.prevItemY;
            s_ctx.sameLinePending = false;
        }

        if (width < 0.0f || s_ctx.nextItemWidth < 0.0f) {
            width = std::max(1.0f, (sc.bounds.x + sc.bounds.width - sc.padX) - x);
        }
        else if (s_ctx.nextItemWidth > 0.0f) {
            width = s_ctx.nextItemWidth;
        }
        s_ctx.nextItemWidth = 0.0f;

        Rectangle r = { x, y, width, height };
        sc.prevItemMaxX = x + width;
        sc.prevItemY = y;
        sc.prevItemH = height;
        float bottom = y + height;
        if (bottom > sc.maxContentY) sc.maxContentY = bottom;

        sc.cursorX = sc.bounds.x + sc.padX;
        sc.cursorY = std::max(sc.cursorY, bottom + s_style.itemSpacing.y);
        s_ctx.lastItemRect = r;
        return r;
    }

    inline void SetNextItemWidth(float w) { s_ctx.nextItemWidth = w; }
    inline void SameLine(float offsetFromStartX = 0.0f, float spacing = -1.0f) {
        s_ctx.sameLinePending = true;
        s_ctx.sameLineOffsetX = offsetFromStartX;
        s_ctx.sameLineSpacing = (spacing < 0.0f) ? s_style.itemSpacing.x : spacing;
    }
    inline void Dummy(float w, float h) { PlaceWidget(w, h); }
    inline void Spacing() { CurScope().cursorY += s_style.itemSpacing.y; }
    inline float GetCursorPosY() { return CurScope().cursorY - CurScope().bounds.y; }
    inline void SetCursorPosY(float localY) {
        CurScope().cursorY = CurScope().bounds.y + localY;
        s_ctx.sameLinePending = false;
    }
    inline void SetCursorPos(float localX, float localY) {
        CurScope().cursorX = CurScope().bounds.x + localX;
        CurScope().cursorY = CurScope().bounds.y + localY;
        s_ctx.sameLinePending = false;
    }
    inline float GetWindowWidth() { return CurScope().bounds.width; }
    inline float GetWindowHeight() { return CurScope().bounds.height; }
    inline Rectangle GetWindowRect() { return CurScope().bounds; }
    inline Rectangle GetLastItemRect() { return s_ctx.lastItemRect; }

    inline bool IsRectHovered(Rectangle r) {
        if (IsInputBlocked()) return false;
        if (s_ctx.draggingWindow || s_ctx.resizeEdges != 0) return false;
        Vector2 m = GetMousePosition();
        return Backend::IsPointInScissor(m) && CheckCollisionPointRec(m, r);
    }

    inline void MarkItemInteraction(bool hovered, bool active) {
        if (hovered) s_ctx.anyItemHovered = true;
        if (active) s_ctx.anyItemActive = true;
    }

    inline bool ItemBehavior(uint32_t id, bool hitTest, bool* outHovered, bool* outHeld) {
        bool canInteract = !IsInputBlocked() && !s_ctx.draggingWindow && s_ctx.resizeEdges == 0;
        bool allowHover = (s_ctx.activeItemId == 0 && (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)))
            || (s_ctx.activeItemId == id);
        bool hovered = canInteract && hitTest && allowHover;

        if (hovered && s_ctx.activeItemId == 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            s_ctx.activeItemId = id;
        }

        bool held = canInteract && (s_ctx.activeItemId == id) && hovered && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        bool clicked = canInteract && (s_ctx.activeItemId == id) && hovered && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);

        MarkItemInteraction(hovered, s_ctx.activeItemId == id);

        if (outHovered) *outHovered = hovered;
        if (outHeld) *outHeld = held;
        return clicked;
    }

    inline void OpenPopup(const char* name) {
        uint32_t id = HashId(name);
        s_ctx.openPopups[id] = true;
        s_ctx.popupJustOpened[id] = true;
        s_ctx.popupActiveThisFrame = true;
        s_ctx.focusedInputId = 0;
    }
    inline bool IsPopupOpen(const char* name) {
        auto it = s_ctx.openPopups.find(HashId(name));
        return (it != s_ctx.openPopups.end()) && it->second;
    }
    inline void ClosePopup(const char* name) {
        s_ctx.openPopups[HashId(name)] = false;
    }
    inline void SetNextPopupPos(Vector2 pos) {
        s_ctx.nextPopupPos = pos;
        s_ctx.hasNextPopupPos = true;
    }

    inline void Text(const char* text, ColorSlot colSlot = Col_Text) {
        float fontSize = 16.0f;
        const Backend::UiFont* f = CurrentFont(&fontSize);
        if (!f) return;
        Vector2 sz = Backend::MeasureUiText(*f, text, fontSize);
        Rectangle r = PlaceWidget(sz.x, sz.y);
        Backend::DrawUiText(*f, text, { r.x, r.y }, fontSize, ApplyContentAlpha(s_style.colors[colSlot].ToColor()));
    }

    inline void TextDisabled(const char* text) {
        Text(text, Col_TextDisabled);
    }

    inline void TextWrapped(const char* text, ColorSlot colSlot = Col_Text) {
        float fontSize = 16.0f;
        const Backend::UiFont* f = CurrentFont(&fontSize);
        if (!f || !text) return;

        LayoutScope& sc = CurScope();
        float maxW = std::max(10.0f, (sc.bounds.x + sc.bounds.width - sc.padX) - sc.cursorX);
        float lineH = fontSize * 1.25f;

        std::vector<std::string> lines;
        std::string currentLine;
        const char* p = text;

        while (*p) {
            if (*p == '\n') {
                lines.push_back(currentLine);
                currentLine.clear();
                ++p;
                continue;
            }
            const char* wordStart = p;
            while (*p && *p != ' ' && *p != '\n') ++p;
            std::string word(wordStart, (size_t)(p - wordStart));
            if (*p == ' ') ++p;

            std::string candidate = currentLine.empty() ? word : (currentLine + " " + word);
            if (!currentLine.empty() && Backend::MeasureUiText(*f, candidate.c_str(), fontSize).x > maxW) {
                lines.push_back(currentLine);
                currentLine = word;
            }
            else {
                currentLine = candidate;
            }
        }
        if (!currentLine.empty() || lines.empty()) lines.push_back(currentLine);

        float totalH = (float)lines.size() * lineH;
        Rectangle r = PlaceWidget(maxW, totalH);
        Color c = ApplyContentAlpha(s_style.colors[colSlot].ToColor());
        for (size_t i = 0; i < lines.size(); ++i) {
            Backend::DrawUiText(*f, lines[i].c_str(), { r.x, r.y + (float)i * lineH }, fontSize, c);
        }
    }

    // ------------------------------------------------------------------
    // SceneTransition
    // ------------------------------------------------------------------

    struct SceneTransition {
        enum Phase { Phase_Idle, Phase_PoppingOut, Phase_PoppingIn };

        void Show(int startScene) {
            scene = startScene;
            phase = Phase_PoppingIn;
            progress = 0.0f;
            t = 0.0f;
            skipFrames = 1;
        }

        void SwitchTo(int newScene) {
            if (scene == newScene || phase != Phase_Idle) return;
            pending = newScene;
            phase = Phase_PoppingOut;
            progress = 0.0f;
        }

        void Update(float dt, float outDuration = 0.16f, float inDuration = 0.22f) {
            if (skipFrames > 0) {
                --skipFrames;
                return;
            }
            float safeDt = std::clamp(dt, 0.0f, 1.0f / 30.0f);

            if (phase == Phase_PoppingOut) {
                progress = std::min(1.0f, progress + safeDt / std::max(0.01f, outDuration));
                t = 1.0f - (progress * progress);

                if (progress >= 1.0f) {
                    t = 0.0f;
                    progress = 0.0f;
                    scene = pending;
                    justSwapped = true;
                    skipFrames = 1;
                    phase = Phase_PoppingIn;
                }
            }
            else if (phase == Phase_PoppingIn) {
                progress = std::min(1.0f, progress + safeDt / std::max(0.01f, inDuration));
                float inv = 1.0f - progress;
                t = 1.0f - inv * inv * inv;

                if (progress >= 1.0f) {
                    t = 1.0f;
                    phase = Phase_Idle;
                }
            }
        }

        bool ConsumeJustSwapped() {
            bool v = justSwapped;
            justSwapped = false;
            return v;
        }

        int   Current()      const { return scene; }
        float Alpha()        const { return std::clamp(t, 0.0f, 1.0f); }
        float ContentAlpha() const { return std::clamp((t - 0.15f) / 0.85f, 0.0f, 1.0f); }
        float Scale()        const { return 0.86f + 0.14f * std::clamp(t, 0.0f, 1.0f); }
        bool  IsAnimating()  const { return phase != Phase_Idle; }

    private:
        int   scene = -1;
        int   pending = -1;
        Phase phase = Phase_Idle;
        float progress = 0.0f;
        float t = 0.0f;
        int   skipFrames = 0;
        bool  justSwapped = false;
    };

    // ------------------------------------------------------------------
    // Basic widgets
    // ------------------------------------------------------------------

    bool CircleButton(const char* id, RGBA color, float radius) {
        uint32_t wid = HashId(id);
        Rectangle r = PlaceWidget(radius * 2.0f, radius * 2.0f);
        Vector2 center = { r.x + radius, r.y + radius };
        Vector2 mouse = GetMousePosition();
        float dx = mouse.x - center.x;
        float dy = mouse.y - center.y;
        bool hitTest = Backend::IsPointInScissor(mouse) &&
            (dx * dx + dy * dy <= (radius + 2.0f) * (radius + 2.0f));

        bool hovered = false;
        bool held = false;
        bool clicked = ItemBehavior(wid, hitTest, &hovered, &held);

        color.a = (hovered || held) ? 180 : 100;

        Backend::DrawSdfRect({ r.x - 1.0f, r.y, (radius + 1.0f) * 2.0f, (radius + 1.0f) * 2.0f },
            radius + 1.0f, BLANK, 2.0f, ApplyContentAlpha(Color{ 200, 200, 200, 60 }));
        Backend::DrawSdfRect(r, radius, ApplyContentAlpha(color.ToColor()),
            1.5f, ApplyContentAlpha(Color{ 255, 255, 255, 40 }));

        return clicked;
    }

    bool Checkbox(const char* label, bool* v, float dpiScale = 1.0f) {
        (void)dpiScale;
        uint32_t id = HashId(label);
        struct AnimState { float check; float hover; };
        static std::unordered_map<uint32_t, AnimState> anims;
        if (anims.find(id) == anims.end()) anims[id] = AnimState{ *v ? 1.0f : 0.0f, 0.0f };
        AnimState& anim = anims[id];

        float fontSize = 16.0f;
        const Backend::UiFont* f = CurrentFont(&fontSize);
        float h = fontSize + s_style.framePadding.y * 2.0f;
        Vector2 textSz = f ? Backend::MeasureUiText(*f, label, fontSize) : Vector2{ 0.0f, fontSize };
        float totalW = h + s_style.itemInnerSpacing.x + textSz.x;

        Rectangle r = PlaceWidget(totalW, h);
        bool hovered = false;
        bool active = false;
        bool changed = ItemBehavior(id, IsRectHovered(r), &hovered, &active);
        if (changed) *v = !(*v);

        float dt = std::min(GetFrameTime(), 0.05f);
        anim.check += ((*v ? 1.0f : 0.0f) - anim.check) * std::clamp(dt * 14.0f, 0.0f, 1.0f);
        anim.hover += ((hovered ? 1.0f : 0.0f) - anim.hover) * std::clamp(dt * 10.0f, 0.0f, 1.0f);

        Vector2 center = { r.x + h * 0.5f, r.y + h * 0.5f };
        float scale = 1.0f - (active ? 0.08f : (anim.hover * 0.02f));
        float halfSz = (h * 0.5f) * scale;
        Rectangle box = { center.x - halfSz, center.y - halfSz, halfSz * 2.0f, halfSz * 2.0f };

        RGBA bgUnchecked = RGBA::Lerp(s_style.colors[Col_FrameBg], s_style.colors[Col_FrameBgHovered], anim.hover);
        RGBA bgChecked = RGBA::Lerp(s_style.colors[Col_Button], s_style.colors[Col_ButtonHovered], anim.hover);
        RGBA bgCol = RGBA::Lerp(bgUnchecked, bgChecked, anim.check);
        RGBA borderCol = RGBA::Lerp(s_style.colors[Col_Border], s_style.colors[Col_Button], anim.check);
        float rounding = std::min(s_style.frameRounding, h * 0.35f) * scale;

        Backend::DrawSdfRect(box, rounding, ApplyContentAlpha(bgCol.ToColor()),
            s_style.frameBorderSize, ApplyContentAlpha(borderCol.ToColor()));

        if (anim.check > 0.01f) {
            Vector2 p2 = { center.x - 0.08f * h, center.y + 0.18f * h };
            Vector2 p1 = { p2.x - 0.18f * h, p2.y - 0.18f * h };
            Vector2 p3 = { p2.x + 0.36f * h, p2.y - 0.36f * h };
            Color checkCol = ApplyContentAlpha(s_style.colors[Col_CheckMark].WithAlpha(std::clamp(anim.check * 2.0f, 0.0f, 1.0f)).ToColor());
            float strokeW = std::max(2.0f, h * 0.11f);

            if (anim.check <= 0.333f) {
                float segT = anim.check / 0.333f;
                Vector2 mid = { LerpF(p1.x, p2.x, segT), LerpF(p1.y, p2.y, segT) };
                Backend::DrawSdfLine(p1, mid, strokeW, checkCol);
            }
            else {
                float segT = (anim.check - 0.333f) / 0.667f;
                Vector2 mid = { LerpF(p2.x, p3.x, segT), LerpF(p2.y, p3.y, segT) };
                Backend::DrawSdfLine(p1, p2, strokeW, checkCol);
                Backend::DrawSdfLine(p2, mid, strokeW, checkCol);
            }
        }

        if (f) {
            Vector2 textPos = { r.x + h + s_style.itemInnerSpacing.x, r.y + (h - textSz.y) * 0.5f };
            Backend::DrawUiText(*f, label, textPos, fontSize, ApplyContentAlpha(s_style.colors[Col_Text].ToColor()));
        }
        return changed;
    }

    bool Button(const char* label, Vector2 size = { 0.0f, 0.0f }) {
        uint32_t id = HashId(label);
        static std::unordered_map<uint32_t, float> anims;
        float& t = anims[id];

        float fontSize = 16.0f;
        const Backend::UiFont* f = CurrentFont(&fontSize);
        Vector2 textSz = f ? Backend::MeasureUiText(*f, label, fontSize) : Vector2{ 40.0f, fontSize };

        float w = (size.x == 0.0f) ? (textSz.x + s_style.framePadding.x * 2.0f) : size.x;
        float h = (size.y <= 0.0f) ? (fontSize + s_style.framePadding.y * 2.0f) : size.y;

        Rectangle r = PlaceWidget(w, h);
        bool hovered = false;
        bool active = false;
        bool clicked = ItemBehavior(id, IsRectHovered(r), &hovered, &active);

        float target = hovered ? 1.0f : 0.0f;
        t += (target - t) * std::clamp(std::min(GetFrameTime(), 0.05f) * 12.0f, 0.0f, 1.0f);
        if (t < 0.001f) t = 0.0f;
        if (t > 0.999f) t = 1.0f;

        Vector2 center = { r.x + r.width * 0.5f, r.y + r.height * 0.5f };
        float scale = 1.0f - (0.03f * t + (active ? 0.01f : 0.0f));
        Rectangle box = {
            center.x - r.width * 0.5f * scale,
            center.y - r.height * 0.5f * scale,
            r.width * scale,
            r.height * scale
        };

        RGBA col = active
            ? s_style.colors[Col_ButtonActive]
            : RGBA::Lerp(s_style.colors[Col_Button], s_style.colors[Col_ButtonHovered], t);

        Backend::DrawSdfRect(box, s_style.frameRounding * scale, ApplyContentAlpha(col.ToColor()),
            s_style.frameBorderSize, ApplyContentAlpha(s_style.colors[Col_Border].ToColor()));

        if (f) {
            Vector2 textPos = { center.x - textSz.x * 0.5f, center.y - textSz.y * 0.5f };
            Backend::DrawUiText(*f, label, textPos, fontSize, ApplyContentAlpha(s_style.colors[Col_Text].ToColor()));
        }
        return clicked;
    }

    bool InputTextWithHint(const char* idLabel, const char* hint, char* buf, size_t bufSize,
        bool isPassword = false, float dpiScale = 1.0f) {
        (void)dpiScale;
        uint32_t id = HashId(idLabel);
        s_ctx.inputOrder.push_back(id);

        struct InputState {
            int cursor = 0;
            int selAnchor = 0;
            float scrollX = 0.0f;
            float blinkTimer = 0.0f;
            float hoverAnim = 0.0f;
            float focusAnim = 0.0f;
            bool dragging = false;
        };
        static std::unordered_map<uint32_t, InputState> states;
        InputState& st = states[id];

        float fontSize = 16.0f;
        const Backend::UiFont* f = CurrentFont(&fontSize);
        float h = fontSize + s_style.framePadding.y * 2.0f;
        Rectangle r = PlaceWidget(-1.0f, h);

        bool allowHover = (s_ctx.activeItemId == 0 && (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)))
            || (s_ctx.activeItemId == id);
        bool hovered = allowHover && IsRectHovered(r);
        if (hovered || st.dragging) s_ctx.requestedCursor = MOUSE_CURSOR_IBEAM;

        if (!IsInputBlocked() && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (hovered && s_ctx.activeItemId == 0) {
                s_ctx.focusedInputId = id;
                s_ctx.activeItemId = id;
                st.blinkTimer = 0.0f;
                st.dragging = true;
            }
            else if (s_ctx.focusedInputId == id) {
                s_ctx.focusedInputId = 0;
            }
        }
        if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) || !IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            st.dragging = false;
        }

        bool focused = (s_ctx.focusedInputId == id) && !IsInputBlocked();
        MarkItemInteraction(hovered, focused || st.dragging || s_ctx.activeItemId == id);

        int len = (int)std::strlen(buf);
        st.cursor = std::clamp(st.cursor, 0, len);
        st.selAnchor = std::clamp(st.selAnchor, 0, len);

        auto prevCharPos = [&](int pos) -> int {
            if (pos <= 0) return 0;
            int p = pos - 1;
            while (p > 0 && (((uint8_t)buf[p] & 0xC0) == 0x80)) --p;
            return p;
            };
        auto nextCharPos = [&](int pos) -> int {
            if (pos >= len) return len;
            int p = pos + 1;
            while (p < len && (((uint8_t)buf[p] & 0xC0) == 0x80)) ++p;
            return p;
            };
        auto isSpaceAt = [&](int pos) -> bool {
            if (pos < 0 || pos >= len) return false;
            unsigned char ch = (unsigned char)buf[pos];
            return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
            };
        auto isWordCharAt = [&](int pos) -> bool {
            if (pos < 0 || pos >= len) return false;
            unsigned char ch = (unsigned char)buf[pos];
            if (ch >= 0x80) return true;
            return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                (ch >= '0' && ch <= '9') || ch == '_';
            };
        auto prevWordPos = [&](int pos) -> int {
            int p = pos;
            while (p > 0 && isSpaceAt(prevCharPos(p))) p = prevCharPos(p);
            if (p <= 0) return 0;
            int q = prevCharPos(p);
            if (isWordCharAt(q)) {
                while (p > 0 && isWordCharAt(prevCharPos(p))) p = prevCharPos(p);
            }
            else {
                while (p > 0) {
                    int prev = prevCharPos(p);
                    if (isSpaceAt(prev) || isWordCharAt(prev)) break;
                    p = prev;
                }
            }
            return p;
            };
        auto nextWordPos = [&](int pos) -> int {
            int p = pos;
            while (p < len && isSpaceAt(p)) p = nextCharPos(p);
            if (p >= len) return len;
            if (isWordCharAt(p)) {
                while (p < len && isWordCharAt(p)) p = nextCharPos(p);
            }
            else {
                while (p < len && !isSpaceAt(p) && !isWordCharAt(p)) p = nextCharPos(p);
            }
            return p;
            };

        std::string displayStr;
        std::vector<int> byteToDisp((size_t)len + 1, 0);
        auto rebuildDisplay = [&]() {
            displayStr.clear();
            byteToDisp.assign((size_t)len + 1, 0);
            if (isPassword) {
                int p = 0;
                while (p < len) {
                    byteToDisp[p] = (int)displayStr.size();
                    displayStr += "\xE2\x80\xA2";
                    int nxt = nextCharPos(p);
                    for (int k = p + 1; k < nxt; ++k) byteToDisp[k] = byteToDisp[p];
                    p = nxt;
                }
                byteToDisp[len] = (int)displayStr.size();
            }
            else {
                displayStr.assign(buf, (size_t)len);
                for (int k = 0; k <= len; ++k) byteToDisp[k] = k;
            }
            };
        rebuildDisplay();

        auto measureDisplayPrefix = [&](int byteIdx) -> float {
            if (!f || byteIdx <= 0) return 0.0f;
            int dispIdx = byteToDisp[std::clamp(byteIdx, 0, len)];
            std::string sub = displayStr.substr(0, (size_t)dispIdx);
            return Backend::MeasureUiText(*f, sub.c_str(), fontSize).x;
            };

        auto byteFromLocalX = [&](float targetX) -> int {
            int bestByte = 0;
            float bestDist = fabsf(targetX);
            int p = 0;
            while (p <= len) {
                float px = measureDisplayPrefix(p);
                float d = fabsf(px - targetX);
                if (d <= bestDist) { bestDist = d; bestByte = p; }
                if (p == len) break;
                p = nextCharPos(p);
            }
            return bestByte;
            };

        float padX = s_style.framePadding.x;
        float textAreaW = std::max(10.0f, r.width - padX * 2.0f);

        if (focused && (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || (st.dragging && IsMouseButtonDown(MOUSE_BUTTON_LEFT)))) {
            float localX = (GetMousePosition().x - (r.x + padX)) + st.scrollX;
            int hit = byteFromLocalX(localX);
            st.cursor = hit;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !IsKeyDown(KEY_LEFT_SHIFT) && !IsKeyDown(KEY_RIGHT_SHIFT)) {
                st.selAnchor = hit;
            }
            st.blinkTimer = 0.0f;
        }

        bool submitted = false;
        if (focused) {
            auto deleteSelection = [&]() -> bool {
                if (st.cursor == st.selAnchor) return false;
                int a = std::min(st.cursor, st.selAnchor);
                int b = std::max(st.cursor, st.selAnchor);
                std::memmove(buf + a, buf + b, (size_t)(len - b + 1));
                len -= (b - a);
                st.cursor = st.selAnchor = a;
                return true;
                };

            auto insertBytes = [&](const char* str, int addLen) {
                deleteSelection();
                int avail = (int)bufSize - 1 - len;
                int copyLen = std::min(addLen, avail);
                if (copyLen <= 0) return;
                std::memmove(buf + st.cursor + copyLen, buf + st.cursor, (size_t)(len - st.cursor + 1));
                std::memcpy(buf + st.cursor, str, (size_t)copyLen);
                len += copyLen;
                st.cursor += copyLen;
                st.selAnchor = st.cursor;
                st.blinkTimer = 0.0f;
                };

            bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
            bool alt = IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT);
            bool super = IsKeyDown(KEY_LEFT_SUPER) || IsKeyDown(KEY_RIGHT_SUPER);
            bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
#ifdef __APPLE__
            bool cmdMod = super;
            bool wordMod = alt;
#else
            bool cmdMod = ctrl;
            bool wordMod = ctrl;
#endif

            bool sawChar7 = false;
            bool sawChar1 = false;
            int cp = 0;
            while ((cp = GetCharPressed()) > 0) {
                if (cp == '7') sawChar7 = true;
                if (cp == '1') sawChar1 = true;
                if (cp >= 32 && !(cmdMod && !alt)) {
                    int utf8Len = 0;
                    const char* utf8 = CodepointToUTF8(cp, &utf8Len);
                    if (utf8 && utf8Len > 0) insertBytes(utf8, utf8Len);
                }
            }

            if (cmdMod && IsKeyPressed(KEY_A)) {
                st.selAnchor = 0;
                st.cursor = len;
            }
            if (cmdMod && (IsKeyPressed(KEY_C) || IsKeyPressed(KEY_X)) && !isPassword && st.cursor != st.selAnchor) {
                int a = std::min(st.cursor, st.selAnchor);
                int b = std::max(st.cursor, st.selAnchor);
                std::string sel(buf + a, (size_t)(b - a));
                SetClipboardText(sel.c_str());
                if (IsKeyPressed(KEY_X)) deleteSelection();
            }
            if (cmdMod && IsKeyPressed(KEY_V)) {
                const char* clip = GetClipboardText();
                if (clip) {
                    std::string clean;
                    for (const char* c = clip; *c; ++c) {
                        if (*c != '\r' && *c != '\n') clean.push_back(*c);
                    }
                    insertBytes(clean.c_str(), (int)clean.size());
                }
            }

            if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) {
                if (!deleteSelection() && st.cursor > 0) {
                    int prev = wordMod ? prevWordPos(st.cursor) : prevCharPos(st.cursor);
#ifdef __APPLE__
                    if (cmdMod) prev = 0;
#endif
                    std::memmove(buf + prev, buf + st.cursor, (size_t)(len - st.cursor + 1));
                    len -= (st.cursor - prev);
                    st.cursor = st.selAnchor = prev;
                }
                st.blinkTimer = 0.0f;
            }
            if (IsKeyPressed(KEY_DELETE) || IsKeyPressedRepeat(KEY_DELETE)) {
                if (!deleteSelection() && st.cursor < len) {
                    int nxt = nextCharPos(st.cursor);
                    std::memmove(buf + st.cursor, buf + nxt, (size_t)(len - nxt + 1));
                    len -= (nxt - st.cursor);
                }
                st.blinkTimer = 0.0f;
            }

            bool kp7AsHome = (IsKeyPressed(KEY_KP_7) || IsKeyPressedRepeat(KEY_KP_7)) && !sawChar7 && !Backend::IsNumLockOn();
            bool kp1AsEnd = (IsKeyPressed(KEY_KP_1) || IsKeyPressedRepeat(KEY_KP_1)) && !sawChar1 && !Backend::IsNumLockOn();
            bool goHome = IsKeyPressed(KEY_HOME) || IsKeyPressedRepeat(KEY_HOME) || Backend::IsHomeKeyPressed() || kp7AsHome;
            bool goEnd = IsKeyPressed(KEY_END) || IsKeyPressedRepeat(KEY_END) || Backend::IsEndKeyPressed() || kp1AsEnd;
#ifdef __APPLE__
            if (cmdMod && (IsKeyPressed(KEY_LEFT) || IsKeyPressedRepeat(KEY_LEFT))) goHome = true;
            if (cmdMod && (IsKeyPressed(KEY_RIGHT) || IsKeyPressedRepeat(KEY_RIGHT))) goEnd = true;
#endif

            if (!goHome && (IsKeyPressed(KEY_LEFT) || IsKeyPressedRepeat(KEY_LEFT))) {
                if (st.cursor != st.selAnchor && !shift && !wordMod) {
                    st.cursor = std::min(st.cursor, st.selAnchor);
                }
                else {
                    st.cursor = wordMod ? prevWordPos(st.cursor) : prevCharPos(st.cursor);
                }
                if (!shift) st.selAnchor = st.cursor;
                st.blinkTimer = 0.0f;
            }
            if (!goEnd && (IsKeyPressed(KEY_RIGHT) || IsKeyPressedRepeat(KEY_RIGHT))) {
                if (st.cursor != st.selAnchor && !shift && !wordMod) {
                    st.cursor = std::max(st.cursor, st.selAnchor);
                }
                else {
                    st.cursor = wordMod ? nextWordPos(st.cursor) : nextCharPos(st.cursor);
                }
                if (!shift) st.selAnchor = st.cursor;
                st.blinkTimer = 0.0f;
            }

            bool effectiveShift = shift || Backend::IsHomeEndShiftForced();
            if (goHome) {
                st.cursor = 0;
                if (!effectiveShift) st.selAnchor = st.cursor;
                st.blinkTimer = 0.0f;
            }
            if (goEnd) {
                st.cursor = len;
                if (!effectiveShift) st.selAnchor = st.cursor;
                st.blinkTimer = 0.0f;
            }
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
                submitted = true;
            }

            rebuildDisplay();
        }

        float cursorX = measureDisplayPrefix(st.cursor);
        if (cursorX - st.scrollX > textAreaW - 2.0f) st.scrollX = cursorX - textAreaW + 2.0f;
        if (cursorX - st.scrollX < 0.0f) st.scrollX = cursorX;
        float totalW = measureDisplayPrefix(len);
        st.scrollX = std::clamp(st.scrollX, 0.0f, std::max(0.0f, totalW - textAreaW + 2.0f));

        float dt = std::min(GetFrameTime(), 0.05f);
        st.hoverAnim += ((hovered ? 1.0f : 0.0f) - st.hoverAnim) * std::clamp(dt * 12.0f, 0.0f, 1.0f);
        st.focusAnim += ((focused ? 1.0f : 0.0f) - st.focusAnim) * std::clamp(dt * 14.0f, 0.0f, 1.0f);
        st.blinkTimer += dt;
        if (st.blinkTimer > 1.06f) st.blinkTimer -= 1.06f;

        RGBA bg = RGBA::Lerp(s_style.colors[Col_FrameBg], s_style.colors[Col_FrameBgHovered], st.hoverAnim);
        bg = RGBA::Lerp(bg, s_style.colors[Col_FrameBgActive], st.focusAnim);
        RGBA border = RGBA::Lerp(s_style.colors[Col_Border], s_style.colors[Col_Button], st.focusAnim * 0.85f);

        Backend::DrawSdfRect(r, s_style.frameRounding, ApplyContentAlpha(bg.ToColor()),
            s_style.frameBorderSize, ApplyContentAlpha(border.ToColor()));

        Backend::PushScissor({ r.x + padX, r.y, textAreaW, r.height });
        float textY = r.y + (r.height - fontSize) * 0.5f;

        if (focused && st.cursor != st.selAnchor) {
            float x0 = r.x + padX - st.scrollX + measureDisplayPrefix(std::min(st.cursor, st.selAnchor));
            float x1 = r.x + padX - st.scrollX + measureDisplayPrefix(std::max(st.cursor, st.selAnchor));
            Backend::DrawSdfRect({ x0, r.y + 5.0f, std::max(1.0f, x1 - x0), r.height - 10.0f },
                3.0f, ApplyContentAlpha(s_style.colors[Col_Button].WithAlpha(0.45f).ToColor()));
        }

        if (f) {
            if (len == 0 && hint && hint[0]) {
                Backend::DrawUiText(*f, hint, { r.x + padX, textY }, fontSize,
                    ApplyContentAlpha(s_style.colors[Col_TextDisabled].ToColor()));
            }
            else if (!displayStr.empty()) {
                Backend::DrawUiText(*f, displayStr.c_str(), { r.x + padX - st.scrollX, textY },
                    fontSize, ApplyContentAlpha(s_style.colors[Col_Text].ToColor()));
            }
        }

        if (focused && st.blinkTimer < 0.53f) {
            float cx = r.x + padX - st.scrollX + cursorX;
            Backend::DrawSdfLine({ cx, r.y + 6.0f }, { cx, r.y + r.height - 6.0f },
                1.5f, ApplyContentAlpha(s_style.colors[Col_Text].ToColor()));
        }
        Backend::PopScissor();

        return submitted;
    }

    inline void HandleInputTabNavigation() {
        if (IsInputBlocked() || s_ctx.inputOrder.empty()) return;
        if (IsKeyPressed(KEY_TAB)) {
            bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
            int idx = -1;
            for (int i = 0; i < (int)s_ctx.inputOrder.size(); ++i) {
                if (s_ctx.inputOrder[i] == s_ctx.focusedInputId) { idx = i; break; }
            }
            if (idx < 0) s_ctx.focusedInputId = s_ctx.inputOrder.front();
            else {
                int n = (int)s_ctx.inputOrder.size();
                s_ctx.focusedInputId = s_ctx.inputOrder[(idx + (shift ? n - 1 : 1)) % n];
            }
        }
    }

    float NoticeModal(const char* name, const char* title, const char* message,
        const Backend::UiFont* fontTitle, float dpiScale = 1.0f) {
        uint32_t id = HashId(name);
        struct AnimState { float t = 0.0f; bool closing = false; };
        static std::unordered_map<uint32_t, AnimState> anims;
        AnimState& anim = anims[id];

        bool open = IsPopupOpen(name);
        if (!open && !anim.closing) {
            anim.t = 0.0f;
            return 0.0f;
        }

        s_ctx.popupActiveThisFrame = true;
        float dt = std::min(GetFrameTime(), 0.05f);
        float target = anim.closing ? 0.0f : 1.0f;
        anim.t += (target - anim.t) * std::clamp(dt * 14.0f, 0.0f, 1.0f);

        float titleSize = fontTitle ? fontTitle->ptSize : (24.0f * dpiScale);
        const Backend::UiFont* bodyFont = CurrentFont();
        float bodySize = s_ctx.defaultFontSize;

        float modalW = 260.0f * dpiScale;
        Vector2 titleSz = fontTitle ? Backend::MeasureUiText(*fontTitle, title, titleSize) : Vector2{ 100.0f, titleSize };
        Vector2 msgSz = bodyFont ? Backend::MeasureUiText(*bodyFont, message, bodySize) : Vector2{ 100.0f, bodySize };
        float btnH = 38.0f * dpiScale;
        float pad = s_style.windowPadding.x;
        float gap = 5.0f * dpiScale;
        float modalH = pad + titleSz.y + s_style.itemSpacing.y + msgSz.y + s_style.itemSpacing.y + gap + btnH + pad;

        Rectangle parentRect = CurScope().bounds;
        float centerX = parentRect.x + parentRect.width * 0.5f;
        float centerY = parentRect.y + parentRect.height * 0.5f;
        float scale = 0.80f + 0.20f * anim.t;

        Rectangle modalRect = { centerX - modalW * 0.5f, centerY - modalH * 0.5f, modalW, modalH };
        Rectangle okRect = {
            modalRect.x + pad,
            modalRect.y + modalH - pad - btnH,
            modalW - pad * 2.0f,
            btnH
        };

        s_ctx.bypassPopupBlock = true;
        bool justOpened = s_ctx.popupJustOpened[id];
        uint32_t okId = HashIdWithSeed(name, 0x9E3779B9u);
        bool okHovered = false;
        bool okActive = false;
        bool okClicked = ItemBehavior(okId, !justOpened && !anim.closing && IsRectHovered(okRect), &okHovered, &okActive);
        if (!justOpened && !anim.closing && (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))) {
            okClicked = true;
        }
        if (okClicked) anim.closing = true;
        s_ctx.bypassPopupBlock = false;

        static std::unordered_map<uint32_t, float> okHoverAnims;
        float& okHover = okHoverAnims[id];
        okHover += ((okHovered ? 1.0f : 0.0f) - okHover) * std::clamp(dt * 12.0f, 0.0f, 1.0f);

        float alpha = std::clamp(anim.t, 0.0f, 1.0f);
        float okScale = 1.0f - (0.03f * okHover + (okActive ? 0.01f : 0.0f));

        s_ctx.deferredOverlays.push_back([=]() {
            if (alpha < 0.001f) return;

            Rectangle scaledModal = {
                centerX - (modalW * 0.5f) * scale,
                centerY - (modalH * 0.5f) * scale,
                modalW * scale,
                modalH * scale
            };
            Backend::DrawSdfRect(
                scaledModal,
                s_style.popupRounding * scale,
                s_style.colors[Col_PopupBg].WithAlpha(alpha).ToColor(),
                s_style.popupBorderSize,
                s_style.colors[Col_Border].WithAlpha(alpha).ToColor(),
                22.0f * dpiScale * scale,
                { 0.0f, 6.0f * dpiScale * scale },
                Color{ 0, 0, 0, (uint8_t)(95 * alpha) }
            );

            float y = scaledModal.y + pad * scale;
            float x = scaledModal.x + pad * scale;
            if (fontTitle) {
                Backend::DrawUiText(*fontTitle, title, { x, y }, titleSize * scale,
                    s_style.colors[Col_Text].WithAlpha(alpha).ToColor());
            }
            y += (titleSz.y + s_style.itemSpacing.y) * scale;

            if (bodyFont) {
                Backend::DrawUiText(*bodyFont, message, { x, y }, bodySize * scale,
                    s_style.colors[Col_TextDisabled].WithAlpha(alpha).ToColor());
            }

            Rectangle scaledOk = {
                scaledModal.x + pad * scale + (okRect.width * scale) * 0.5f * (1.0f - okScale),
                scaledModal.y + (modalH - pad - btnH) * scale + (btnH * scale) * 0.5f * (1.0f - okScale),
                okRect.width * scale * okScale,
                btnH * scale * okScale
            };
            RGBA btnCol = okActive
                ? RGBA(201, 52, 52, 255)
                : RGBA::Lerp(RGBA(176, 40, 40, 255), RGBA(184, 48, 48, 255), okHover);
            Backend::DrawSdfRect(scaledOk, s_style.frameRounding * scale * okScale, btnCol.WithAlpha(alpha).ToColor(),
                s_style.frameBorderSize, s_style.colors[Col_Border].WithAlpha(alpha).ToColor());

            if (bodyFont) {
                Vector2 okSz = Backend::MeasureUiText(*bodyFont, "OK", bodySize * scale);
                Backend::DrawUiText(*bodyFont, "OK",
                    { scaledOk.x + (scaledOk.width - okSz.x) * 0.5f, scaledOk.y + (scaledOk.height - okSz.y) * 0.5f },
                    bodySize * scale, s_style.colors[Col_Text].WithAlpha(alpha).ToColor());
            }
            });

        if (anim.closing && anim.t < 0.01f) {
            ClosePopup(name);
            anim.closing = false;
            anim.t = 0.0f;
        }

        return anim.t;
    }

    // ------------------------------------------------------------------
    // Frameless "card" / "panel" windows + traffic lights
    // ------------------------------------------------------------------

    enum TrafficLightAction {
        TL_None = 0,
        TL_Close = 1 << 0,
        TL_Minimize = 1 << 1,
        TL_Maximize = 1 << 2,
    };

    int TrafficLights(float dpiScale) {
        int result = TL_None;
        float btnRadius = 6.0f * dpiScale;
        float spacing = 8.0f * dpiScale;
        float totalWidth = (btnRadius * 2.0f) * 3.0f + spacing * 2.0f;

        SetCursorPos(GetWindowWidth() - totalWidth - s_style.windowPadding.x, s_style.windowPadding.y);

        if (CircleButton("##min", RGBA(254, 188, 46, 100), btnRadius)) result |= TL_Minimize;
        SameLine(0.0f, spacing);
        if (CircleButton("##max", RGBA(40, 200, 64, 100), btnRadius)) result |= TL_Maximize;
        SameLine(0.0f, spacing);
        if (CircleButton("##close", RGBA(255, 95, 87, 100), btnRadius)) result |= TL_Close;

        return result;
    }

    void HandleWindowDrag(bool maximized) {
        if (maximized || s_ctx.resizeEdges != 0) return;

        if (!IsInputBlocked() && !s_ctx.anyItemHovered && !s_ctx.anyItemActive &&
            CheckCollisionPointRec(GetMousePosition(), CurScope().bounds) &&
            IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            s_ctx.draggingWindow = true;
            s_ctx.dragStartMouseScreen = Backend::GetScreenMousePos();
            s_ctx.dragStartWinPos = Backend::GetAppWindowPos();
        }

        if (s_ctx.draggingWindow) {
            if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                Vector2 curScreen = Backend::GetScreenMousePos();
                int targetX = (int)roundf(s_ctx.dragStartWinPos.x + (curScreen.x - s_ctx.dragStartMouseScreen.x));
                int targetY = (int)roundf(s_ctx.dragStartWinPos.y + (curScreen.y - s_ctx.dragStartMouseScreen.y));
                Backend::SetAppWindowPos(targetX, targetY);
            }
            else {
                s_ctx.draggingWindow = false;
            }
        }
    }

    static void HandlePanelEdgeResize(Rectangle panelRect, bool maximized, float dpiScale) {
        if (maximized || s_ctx.draggingWindow || IsInputBlocked()) {
            if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) s_ctx.resizeEdges = 0;
            return;
        }

        const float margin = 6.0f * dpiScale;
        Vector2 m = GetMousePosition();

        if (s_ctx.resizeEdges == 0) {
            Rectangle outer = {
                panelRect.x - margin, panelRect.y - margin,
                panelRect.width + margin * 2.0f, panelRect.height + margin * 2.0f
            };
            if (!CheckCollisionPointRec(m, outer)) return;

            int edges = 0;
            if (m.x <= panelRect.x + margin) edges |= 1;
            else if (m.x >= panelRect.x + panelRect.width - margin) edges |= 2;
            if (m.y <= panelRect.y + margin) edges |= 4;
            else if (m.y >= panelRect.y + panelRect.height - margin) edges |= 8;

            if (edges != 0) {
                if ((edges == (1 | 4)) || (edges == (2 | 8))) s_ctx.requestedCursor = MOUSE_CURSOR_RESIZE_NWSE;
                else if ((edges == (2 | 4)) || (edges == (1 | 8))) s_ctx.requestedCursor = MOUSE_CURSOR_RESIZE_NESW;
                else if (edges & (1 | 2)) s_ctx.requestedCursor = MOUSE_CURSOR_RESIZE_EW;
                else if (edges & (4 | 8)) s_ctx.requestedCursor = MOUSE_CURSOR_RESIZE_NS;

                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                    s_ctx.resizeEdges = edges;
                    s_ctx.resizeStartMouseScreen = Backend::GetScreenMousePos();
                    s_ctx.resizeStartWinPos = Backend::GetAppWindowPos();
                    s_ctx.resizeStartWinSize = { (float)GetScreenWidth(), (float)GetScreenHeight() };
                }
            }
        }
        else if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            int edges = s_ctx.resizeEdges;
            if ((edges == (1 | 4)) || (edges == (2 | 8))) s_ctx.requestedCursor = MOUSE_CURSOR_RESIZE_NWSE;
            else if ((edges == (2 | 4)) || (edges == (1 | 8))) s_ctx.requestedCursor = MOUSE_CURSOR_RESIZE_NESW;
            else if (edges & (1 | 2)) s_ctx.requestedCursor = MOUSE_CURSOR_RESIZE_EW;
            else if (edges & (4 | 8)) s_ctx.requestedCursor = MOUSE_CURSOR_RESIZE_NS;

            float fb = Backend::GetFbScale();
            Vector2 curScreen = Backend::GetScreenMousePos();
            float dx = (curScreen.x - s_ctx.resizeStartMouseScreen.x) / fb;
            float dy = (curScreen.y - s_ctx.resizeStartMouseScreen.y) / fb;

            float minW = 460.0f * dpiScale;
            float minH = 320.0f * dpiScale;
            float newX = s_ctx.resizeStartWinPos.x;
            float newY = s_ctx.resizeStartWinPos.y;
            float newW = s_ctx.resizeStartWinSize.x;
            float newH = s_ctx.resizeStartWinSize.y;

            if (edges & 2) newW = std::max(minW, s_ctx.resizeStartWinSize.x + dx);
            if (edges & 8) newH = std::max(minH, s_ctx.resizeStartWinSize.y + dy);
            if (edges & 1) {
                float w = std::max(minW, s_ctx.resizeStartWinSize.x - dx);
                newX += (s_ctx.resizeStartWinSize.x - w) * fb;
                newW = w;
            }
            if (edges & 4) {
                float h = std::max(minH, s_ctx.resizeStartWinSize.y - dy);
                newY += (s_ctx.resizeStartWinSize.y - h) * fb;
                newH = h;
            }

            Backend::SetAppWindowPos((int)roundf(newX), (int)roundf(newY));
            Backend::SetAppWindowSize((int)roundf(newW), (int)roundf(newH));
        }
        else {
            s_ctx.resizeEdges = 0;
        }
    }

    struct PopTransformState {
        uint32_t id = 0;
        bool isCard = false;
        Vector2 center = {};
        float alpha = 1.0f;
        float scale = 1.0f;
        float shadowPad = 0.0f;
        float dpiScale = 1.0f;
        bool usingPopPass = false;
        bool roundingPushed = false;
    };
    static std::vector<PopTransformState> s_popStack;
    static std::unordered_map<uint32_t, float> s_cardHeights;

    bool BeginCard(const char* name, float width, float dpiScale,
        float popAlpha = 1.0f, float popScale = 1.0f, float contentAlpha = 1.0f) {
        BeginFrame();
        s_ctx.contentAlpha = contentAlpha;

        uint32_t id = HashId(name);
        float pad = 38.0f * dpiScale;
        float cardW = width * dpiScale;
        float cardH = (s_cardHeights.count(id)) ? s_cardHeights[id] : (400.0f * dpiScale);
        Rectangle cardRect = { pad, pad, cardW, cardH };
        Vector2 center = { cardRect.x + cardRect.width * 0.5f, cardRect.y + cardRect.height * 0.5f };

        bool usingPopPass = (popAlpha < 0.999f || fabsf(popScale - 1.0f) > 0.001f);
        Backend::BeginUiFrame();
        if (usingPopPass) Backend::BeginPopPass();
        Backend::BeginUiBlend();

        Backend::DrawSdfRect(
            cardRect,
            s_style.windowRounding,
            s_style.colors[Col_WindowBg].ToColor(),
            s_style.windowBorderSize,
            s_style.colors[Col_Border].ToColor(),
            27.0f * dpiScale,
            { 0.0f, 6.0f * dpiScale },
            Color{ 0, 0, 0, 92 },
            Color{ 255, 255, 255, 24 }
        );

        LayoutScope sc;
        sc.bounds = cardRect;
        sc.padX = s_style.windowPadding.x;
        sc.padY = s_style.windowPadding.y;
        sc.cursorX = cardRect.x + sc.padX;
        sc.cursorY = cardRect.y + sc.padY;
        sc.maxContentY = sc.cursorY;
        s_ctx.scopes.push_back(sc);

        s_popStack.push_back(PopTransformState{ id, true, center, popAlpha, popScale, pad, dpiScale, usingPopPass, false });
        return true;
    }

    void EndCard() {
        HandleInputTabNavigation();
        HandleWindowDrag(false);

        PopTransformState st = s_popStack.back();
        s_popStack.pop_back();

        LayoutScope sc = s_ctx.scopes.back();
        s_ctx.scopes.pop_back();

        float measuredH = std::max(100.0f, (sc.maxContentY - sc.bounds.y) + sc.padY);
        float& cachedH = s_cardHeights[st.id];
        if (fabsf(measuredH - cachedH) > 1.0f) {
            cachedH = measuredH;
            int targetW = (int)roundf(sc.bounds.width + st.shadowPad * 2.0f);
            int targetH = (int)roundf(measuredH + st.shadowPad * 2.0f);
            if (!Backend::IsAppMaximized()) {
                Backend::SetAppWindowSize(targetW, targetH);
            }
        }

        for (auto& drawFn : s_ctx.deferredOverlays) drawFn();
        s_ctx.deferredOverlays.clear();

        Backend::EndUiBlend();
        if (st.usingPopPass) Backend::EndPopPass(st.center, st.alpha, st.scale);
        Backend::EndUiFrame();

        s_ctx.contentAlpha = 1.0f;
        EndFrame();
    }

    bool BeginPanel(const char* name, float dpiScale,
        float popAlpha = 1.0f, float popScale = 1.0f, float contentAlpha = 1.0f) {
        BeginFrame();
        s_ctx.contentAlpha = contentAlpha;

        uint32_t id = HashId(name);
        bool maximized = Backend::IsAppMaximized();
        float pad = maximized ? 0.0f : (38.0f * dpiScale);

        Rectangle panelRect = {
            pad, pad,
            std::max(100.0f, (float)GetScreenWidth() - pad * 2.0f),
            std::max(100.0f, (float)GetScreenHeight() - pad * 2.0f)
        };
        Vector2 center = { panelRect.x + panelRect.width * 0.5f, panelRect.y + panelRect.height * 0.5f };

        if (maximized) PushStyleVar(Var_WindowRounding, 0.0f);

        bool usingPopPass = (popAlpha < 0.999f || fabsf(popScale - 1.0f) > 0.001f);
        Backend::BeginUiFrame();
        if (usingPopPass) Backend::BeginPopPass();
        Backend::BeginUiBlend();

        Backend::DrawSdfRect(
            panelRect,
            s_style.windowRounding,
            s_style.colors[Col_WindowBg].ToColor(),
            s_style.windowBorderSize,
            s_style.colors[Col_Border].ToColor(),
            maximized ? 0.0f : (27.0f * dpiScale),
            { 0.0f, maximized ? 0.0f : (6.0f * dpiScale) },
            Color{ 0, 0, 0, 92 },
            maximized ? BLANK : Color{ 255, 255, 255, 24 }
        );

        //HandlePanelEdgeResize(panelRect, maximized, dpiScale);

        LayoutScope sc;
        sc.bounds = panelRect;
        sc.padX = s_style.windowPadding.x;
        sc.padY = s_style.windowPadding.y;
        sc.cursorX = panelRect.x + sc.padX;
        sc.cursorY = panelRect.y + sc.padY;
        sc.maxContentY = sc.cursorY;
        s_ctx.scopes.push_back(sc);

        s_popStack.push_back(PopTransformState{ id, false, center, popAlpha, popScale, pad, dpiScale, usingPopPass, maximized });
        return true;
    }

    void EndPanel() {
        HandleInputTabNavigation();

        PopTransformState st = s_popStack.back();
        s_popStack.pop_back();

        s_ctx.scopes.pop_back();

        for (auto& drawFn : s_ctx.deferredOverlays) drawFn();
        s_ctx.deferredOverlays.clear();

        Backend::EndUiBlend();
        if (st.usingPopPass) Backend::EndPopPass(st.center, st.alpha, st.scale);
        Backend::EndUiFrame();

        if (st.roundingPushed) PopStyleVar();
        s_ctx.contentAlpha = 1.0f;
        EndFrame();
    }

    bool BeginPanelHeader(float height) {
        LayoutScope& parent = CurScope();
        LayoutScope header;
        header.bounds = { parent.bounds.x, parent.bounds.y, parent.bounds.width, height };
        header.padX = s_style.windowPadding.x;
        header.padY = s_style.windowPadding.y;
        header.cursorX = header.bounds.x + header.padX;
        header.cursorY = header.bounds.y + header.padY;
        header.maxContentY = header.cursorY;
        s_ctx.scopes.push_back(header);
        return true;
    }

    void EndPanelHeader(bool maximized) {
        Rectangle headerBounds = CurScope().bounds;
        if (!IsInputBlocked() && !s_ctx.anyItemHovered && !s_ctx.anyItemActive &&
            s_ctx.resizeEdges == 0 && CheckCollisionPointRec(GetMousePosition(), headerBounds))
        {
            static double lastClickTime = -10.0;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                double now = GetTime();
                if (now - lastClickTime <= 0.35) {
                    lastClickTime = -10.0;
                    s_ctx.draggingWindow = false;
                    if (maximized) Backend::RestoreAppWindow();
                    else Backend::MaximizeAppWindow();
                }
                else {
                    lastClickTime = now;
                }
            }
        }

        HandleWindowDrag(maximized);

        s_ctx.scopes.pop_back();
        LayoutScope& parent = CurScope();
        parent.cursorX = parent.bounds.x + parent.padX;
        parent.cursorY = headerBounds.y + headerBounds.height + s_style.itemSpacing.y;
        parent.maxContentY = std::max(parent.maxContentY, parent.cursorY);
        s_ctx.sameLinePending = false;
    }

    // ------------------------------------------------------------------
    // Scrollable horizontal tab bar & dropdown
    // ------------------------------------------------------------------

    struct TabScrollState {
        Rectangle rect = {};
        float scrollX = 0.0f;
        float contentW = 0.0f;
        bool draggingBar = false;
        float dragOffset = 0.0f;
    };
    static std::unordered_map<uint32_t, TabScrollState> s_tabScrolls;
    static std::vector<uint32_t> s_scrollIdStack;

    bool BeginHorizontalScrollArea(const char* idLabel, float width, float height) {
        uint32_t id = HashId(idLabel);
        TabScrollState& st = s_tabScrolls[id];
        Rectangle r = PlaceWidget(width, height);
        st.rect = r;

        if (IsRectHovered(r)) {
            float wheel = GetMouseWheelMove();
            if (wheel != 0.0f) st.scrollX -= wheel * 40.0f;
        }

        float maxScroll = std::max(0.0f, st.contentW - r.width);
        st.scrollX = std::clamp(st.scrollX, 0.0f, maxScroll);

        LayoutScope child;
        child.bounds = { r.x - st.scrollX, r.y, std::max(r.width, st.contentW), r.height };
        child.padX = 0.0f;
        child.padY = 0.0f;
        child.cursorX = child.bounds.x;
        child.cursorY = child.bounds.y;
        child.maxContentY = child.bounds.y;
        s_ctx.scopes.push_back(child);
        s_scrollIdStack.push_back(id);

        Backend::PushScissor(r);
        return true;
    }

    void EndHorizontalScrollArea(bool scrollToEnd = false) {
        Backend::PopScissor();

        uint32_t id = s_scrollIdStack.back();
        s_scrollIdStack.pop_back();
        LayoutScope child = s_ctx.scopes.back();
        s_ctx.scopes.pop_back();

        TabScrollState& st = s_tabScrolls[id];
        st.contentW = std::max(0.0f, child.prevItemMaxX - child.bounds.x);
        float maxScroll = std::max(0.0f, st.contentW - st.rect.width);
        if (scrollToEnd) st.scrollX = maxScroll;
        st.scrollX = std::clamp(st.scrollX, 0.0f, maxScroll);

        if (maxScroll > 1.0f) {
            float barH = s_style.scrollbarSize;
            float trackW = st.rect.width;
            float thumbW = std::max(24.0f, trackW * (st.rect.width / st.contentW));
            float thumbX = st.rect.x + (trackW - thumbW) * (st.scrollX / maxScroll);
            Rectangle thumbRect = { thumbX, st.rect.y + st.rect.height - barH, thumbW, barH };

            uint32_t barId = HashIdWithSeed("HScrollBar", id);
            bool barAllowHover = (s_ctx.activeItemId == 0 && (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)))
                || (s_ctx.activeItemId == barId);
            bool thumbHovered = barAllowHover && IsRectHovered({ thumbRect.x, thumbRect.y - 4.0f, thumbRect.width, thumbRect.height + 6.0f });
            if (thumbHovered && s_ctx.activeItemId == 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                st.draggingBar = true;
                st.dragOffset = GetMousePosition().x - thumbX;
                s_ctx.activeItemId = barId;
            }
            if (st.draggingBar) {
                if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                    float newThumbX = std::clamp(GetMousePosition().x - st.dragOffset, st.rect.x, st.rect.x + trackW - thumbW);
                    st.scrollX = ((newThumbX - st.rect.x) / std::max(1.0f, trackW - thumbW)) * maxScroll;
                }
                else {
                    st.draggingBar = false;
                }
            }
            MarkItemInteraction(thumbHovered, st.draggingBar);

            RGBA grabCol = st.draggingBar
                ? s_style.colors[Col_ScrollbarGrabActive]
                : (thumbHovered ? s_style.colors[Col_ScrollbarGrabHovered] : s_style.colors[Col_ScrollbarGrab]);
            Backend::DrawSdfRect(thumbRect, barH * 0.5f, ApplyContentAlpha(grabCol.ToColor()));
        }
    }

    bool TabItem(int id, const char* label, bool selected, bool canClose, bool* outClosed, float dpiScale) {
        struct TabAnim { float hover = 0.0f; float active = 0.0f; float closeHover = 0.0f; };
        static std::unordered_map<int, TabAnim> anims;
        TabAnim& anim = anims[id];

        float dt = std::min(GetFrameTime(), 0.05f);
        anim.active += ((selected ? 1.0f : 0.0f) - anim.active) * std::clamp(dt * 14.0f, 0.0f, 1.0f);

        float fontSize = 16.0f;
        const Backend::UiFont* f = CurrentFont(&fontSize);
        Vector2 textSz = f ? Backend::MeasureUiText(*f, label, fontSize) : Vector2{ 60.0f, fontSize };

        float h = 28.0f * dpiScale;
        float closeBtnW = canClose ? (18.0f * dpiScale) : 0.0f;
        float padX = 12.0f * dpiScale;
        float w = textSz.x + padX * 2.0f + closeBtnW;

        Rectangle r = PlaceWidget(w, h);
        bool inTabRect = IsRectHovered(r);

        Vector2 closeCenter = { r.x + r.width - padX * 0.5f - 6.0f * dpiScale, r.y + h * 0.5f };
        float closeRadius = 7.0f * dpiScale;
        bool inCloseCircle = false;
        if (canClose && inTabRect) {
            Vector2 m = GetMousePosition();
            float dx = m.x - closeCenter.x;
            float dy = m.y - closeCenter.y;
            float hitR = closeRadius + 3.0f * dpiScale;
            inCloseCircle = (dx * dx + dy * dy <= hitR * hitR);
        }

        uint32_t tabWid = HashIdWithSeed("TabItem", (uint32_t)id);
        uint32_t closeWid = HashIdWithSeed("TabClose", (uint32_t)id);

        bool closeHovered = false;
        bool closeHeld = false;
        bool closeClicked = canClose ? ItemBehavior(closeWid, inCloseCircle, &closeHovered, &closeHeld) : false;

        bool tabHovered = false;
        bool tabHeld = false;
        bool clicked = ItemBehavior(tabWid, inTabRect && !inCloseCircle, &tabHovered, &tabHeld);

        anim.hover += (((tabHovered || closeHovered) ? 1.0f : 0.0f) - anim.hover) * std::clamp(dt * 12.0f, 0.0f, 1.0f);

        if (canClose) {
            anim.closeHover += ((closeHovered ? 1.0f : 0.0f) - anim.closeHover) * std::clamp(dt * 14.0f, 0.0f, 1.0f);
            if (closeClicked) {
                if (outClosed) *outClosed = true;
                clicked = false;
            }
        }

        RGBA colInactive = RGBA::FromFloat(0.12f, 0.12f, 0.15f, 0.0f);
        RGBA colHover = RGBA::FromFloat(0.18f, 0.18f, 0.22f, 0.65f);
        RGBA colActive = RGBA::FromFloat(0.22f, 0.22f, 0.26f, 1.0f);
        RGBA bgCol = RGBA::Lerp(RGBA::Lerp(colInactive, colHover, anim.hover), colActive, anim.active);
        float rounding = 7.0f * dpiScale;

        Backend::DrawSdfRect(
            r, rounding, ApplyContentAlpha(bgCol.ToColor()),
            (anim.active > 0.01f) ? (1.0f * dpiScale) : 0.0f,
            ApplyContentAlpha(RGBA::FromFloat(1.0f, 1.0f, 1.0f, 0.08f * anim.active).ToColor()),
            (anim.active > 0.01f) ? (4.0f * dpiScale) : 0.0f,
            { 0.0f, 1.0f * dpiScale },
            ApplyContentAlpha(RGBA::FromFloat(0.0f, 0.0f, 0.0f, 0.35f * anim.active).ToColor())
        );

        if (f) {
            RGBA textCol = RGBA::Lerp(RGBA::FromFloat(0.60f, 0.60f, 0.65f, 1.0f),
                RGBA::FromFloat(0.98f, 0.98f, 1.0f, 1.0f),
                std::max(anim.hover, anim.active));
            Backend::DrawUiText(*f, label, { r.x + padX, r.y + (h - textSz.y) * 0.5f }, fontSize,
                ApplyContentAlpha(textCol.ToColor()));
        }

        if (canClose) {
            if (anim.closeHover > 0.01f) {
                Backend::DrawSdfRect(
                    { closeCenter.x - closeRadius, closeCenter.y - closeRadius, closeRadius * 2.0f, closeRadius * 2.0f },
                    closeRadius,
                    ApplyContentAlpha(RGBA::FromFloat(1.0f, 1.0f, 1.0f, anim.closeHover * 0.15f).ToColor())
                );
            }
            float cr = 3.5f * dpiScale;
            Color xCol = ApplyContentAlpha(RGBA::Lerp(RGBA::FromFloat(0.55f, 0.55f, 0.60f, 0.8f),
                RGBA::FromFloat(1.0f, 1.0f, 1.0f, 1.0f), anim.closeHover).ToColor());
            Backend::DrawSdfLine({ closeCenter.x - cr, closeCenter.y - cr },
                { closeCenter.x + cr, closeCenter.y + cr }, 1.4f * dpiScale, xCol);
            Backend::DrawSdfLine({ closeCenter.x + cr, closeCenter.y - cr },
                { closeCenter.x - cr, closeCenter.y + cr }, 1.4f * dpiScale, xCol);
        }

        return clicked;
    }

    bool TabPlusButton(float dpiScale) {
        static float hover = 0.0f;
        uint32_t id = HashId("##TabPlusButton");
        float size = 28.0f * dpiScale;
        Rectangle r = PlaceWidget(size, size);

        bool hovered = false;
        bool held = false;
        bool clicked = ItemBehavior(id, IsRectHovered(r), &hovered, &held);

        hover += ((hovered ? 1.0f : 0.0f) - hover) * std::clamp(std::min(GetFrameTime(), 0.05f) * 12.0f, 0.0f, 1.0f);
        RGBA col = RGBA::Lerp(RGBA::FromFloat(0.12f, 0.12f, 0.15f, 0.25f),
            RGBA::FromFloat(0.18f, 0.18f, 0.22f, 0.85f), hover);
        Backend::DrawSdfRect(r, 7.0f * dpiScale, ApplyContentAlpha(col.ToColor()));

        Vector2 center = { r.x + size * 0.5f, r.y + size * 0.5f };
        float arm = 4.5f * dpiScale;
        Color plusCol = ApplyContentAlpha(RGBA::Lerp(RGBA::FromFloat(0.6f, 0.6f, 0.65f, 0.8f),
            RGBA::FromFloat(0.98f, 0.98f, 1.0f, 1.0f), hover).ToColor());
        Backend::DrawSdfLine({ center.x - arm, center.y }, { center.x + arm, center.y }, 1.5f * dpiScale, plusCol);
        Backend::DrawSdfLine({ center.x, center.y - arm }, { center.x, center.y + arm }, 1.5f * dpiScale, plusCol);
        return clicked;
    }

    int TabDropdownMenu(const char* popupId, const char* const items[], int itemCount,
        float dpiScale, bool animated = true) {
        uint32_t id = HashId(popupId);
        struct DropdownAnim { float t = 0.0f; Vector2 anchorPos = { 0.0f, 0.0f }; };
        static std::unordered_map<uint32_t, DropdownAnim> anims;
        static std::unordered_map<uint64_t, float> hAnims;
        DropdownAnim& anim = anims[id];

        if (!IsPopupOpen(popupId)) {
            anim.t = 0.0f;
            return -1;
        }

        s_ctx.popupActiveThisFrame = true;
        if (s_ctx.hasNextPopupPos) {
            anim.anchorPos = s_ctx.nextPopupPos;
            s_ctx.hasNextPopupPos = false;
        }

        float dt = std::min(GetFrameTime(), 0.05f);
        if (animated) anim.t += (1.0f - anim.t) * std::clamp(dt * 18.0f, 0.0f, 1.0f);
        else anim.t = 1.0f;

        float pad = 6.0f * dpiScale;
        float spacing = 3.0f * dpiScale;
        float itemW = 145.0f * dpiScale;
        float itemH = 28.0f * dpiScale;
        float menuW = itemW + pad * 2.0f;
        float menuH = pad * 2.0f + itemCount * itemH + std::max(0, itemCount - 1) * spacing;
        Rectangle menuRect = { anim.anchorPos.x, anim.anchorPos.y, menuW, menuH };

        s_ctx.bypassPopupBlock = true;
        int selectedIndex = -1;
        Vector2 m = GetMousePosition();
        bool justOpened = s_ctx.popupJustOpened[id];
        bool mouseInMenu = CheckCollisionPointRec(m, menuRect);

        std::vector<float> itemHoverCopy((size_t)itemCount, 0.0f);
        for (int i = 0; i < itemCount; ++i) {
            Rectangle itemRect = {
                menuRect.x + pad,
                menuRect.y + pad + (float)i * (itemH + spacing),
                itemW,
                itemH
            };
            uint32_t itemWid = HashIdWithSeed(popupId, (uint32_t)(i + 1));
            bool hovered = false;
            bool held = false;
            if (ItemBehavior(itemWid, !justOpened && CheckCollisionPointRec(m, itemRect), &hovered, &held)) {
                selectedIndex = i;
                ClosePopup(popupId);
            }
            uint64_t itemKey = ((uint64_t)id << 32) | (uint32_t)i;
            float& h = hAnims[itemKey];
            if (animated) h += ((hovered ? 1.0f : 0.0f) - h) * std::clamp(dt * 14.0f, 0.0f, 1.0f);
            else h = hovered ? 1.0f : 0.0f;
            itemHoverCopy[(size_t)i] = h;
        }

        if (!justOpened && ((!mouseInMenu && s_ctx.activeItemId == 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || IsKeyPressed(KEY_ESCAPE))) {
            ClosePopup(popupId);
        }
        s_ctx.bypassPopupBlock = false;

        float alpha = std::clamp(anim.t, 0.0f, 1.0f);
        float scale = animated ? (0.90f + 0.10f * alpha) : 1.0f;
        const Backend::UiFont* bodyFont = CurrentFont();
        float bodySize = s_ctx.defaultFontSize;

        std::vector<std::string> itemLabels;
        itemLabels.reserve((size_t)itemCount);
        for (int i = 0; i < itemCount; ++i) itemLabels.emplace_back(items[i]);

        s_ctx.deferredOverlays.push_back([=]() {
            Rectangle scaledMenu = {
                menuRect.x,
                menuRect.y,
                menuRect.width * scale,
                menuRect.height * scale
            };
            Backend::DrawSdfRect(
                scaledMenu,
                10.0f * dpiScale * scale,
                s_style.colors[Col_PopupBg].WithAlpha(alpha).ToColor(),
                s_style.popupBorderSize,
                s_style.colors[Col_Border].WithAlpha(alpha).ToColor(),
                14.0f * dpiScale * scale,
                { 0.0f, 4.0f * dpiScale * scale },
                Color{ 0, 0, 0, (uint8_t)(80 * alpha) }
            );

            for (int i = 0; i < itemCount; ++i) {
                float h = itemHoverCopy[(size_t)i];
                Rectangle itemRect = {
                    scaledMenu.x + pad * scale,
                    scaledMenu.y + (pad + (float)i * (itemH + spacing)) * scale,
                    itemW * scale,
                    itemH * scale
                };

                if (h > 0.01f) {
                    RGBA col = s_style.colors[Col_Button].WithAlpha(alpha * h);
                    Backend::DrawSdfRect(itemRect, 6.0f * dpiScale * scale, col.ToColor());
                }

                if (bodyFont) {
                    RGBA textCol = RGBA::Lerp(RGBA::FromFloat(0.70f, 0.70f, 0.75f, 1.0f),
                        RGBA::FromFloat(1.0f, 1.0f, 1.0f, 1.0f), h).WithAlpha(alpha);
                    Vector2 textPos = {
                        itemRect.x + 10.0f * dpiScale * scale,
                        itemRect.y + (itemRect.height - bodySize * scale) * 0.5f
                    };
                    Backend::DrawUiText(*bodyFont, itemLabels[(size_t)i].c_str(), textPos, bodySize * scale, textCol.ToColor());
                }
            }
            });

        return selectedIndex;
    }

} // namespace UI

// ============================================================================
// SECTION 3 — Application (this particular login-form demo)
// ============================================================================

struct AppTab {
    int id;
    std::string title;
};

static std::vector<AppTab> s_tabs = { { 1, "Dashboard" } };
static int s_activeTabId = 1;
static int s_nextTabId = 2;
static bool s_scrollToEnd = false;

static const char* kAvailableTabs[] = {
    "Dashboard", "Customers", "Services", "Documents", "Invoices"
};

enum AppState {
    AppState_Login = 0,
    AppState_Main = 1,
};

static const char* kValidUser = "";
static const char* kValidPass = "";

void ResizeWindowForState(AppState state, float dpiScale) {
    if (Backend::IsAppMaximized()) Backend::RestoreAppWindow();

    if (state == AppState_Main) {
        Backend::FitWindowToMonitorWorkArea((int)(48.0f * dpiScale));
    }
    else {
        int loginW = (int)((320.0f + 76.0f) * dpiScale);
        int loginH = (int)((400.0f + 76.0f) * dpiScale);
        Backend::CenterWindowOnCurrentMonitor(loginW, loginH);
    }
}

int main() {
    Backend::EnableDpiAwareness();

#if defined(_WIN32)
    SetConfigFlags(FLAG_WINDOW_UNDECORATED | FLAG_WINDOW_HIDDEN);
#elif defined(__APPLE__)
    SetConfigFlags(FLAG_WINDOW_UNDECORATED | FLAG_WINDOW_TRANSPARENT | FLAG_WINDOW_HIGHDPI | FLAG_VSYNC_HINT);
#else
    SetConfigFlags(FLAG_WINDOW_UNDECORATED | FLAG_WINDOW_TRANSPARENT | FLAG_VSYNC_HINT);
#endif

    InitWindow(800, 1000, "Sign In");
    SetExitKey(KEY_NULL);

#ifdef _WIN32
    int hz = GetMonitorRefreshRate(GetCurrentMonitor());
    SetTargetFPS(hz > 0 ? hz : 60);
#else
    SetTargetFPS(0);
#endif

    if (!Backend::Init()) {
        CloseWindow();
        return 1;
    }

    float dpiScale = Backend::GetUiScale() * 1.20;
    ResizeWindowForState(AppState_Login, dpiScale);

    Backend::UiFont fontRegular = Backend::LoadUiFont("Regular.ttf", 16.0f * dpiScale, 0.40f);
    Backend::UiFont fontSuperRegular = Backend::LoadUiFont("Regular.ttf", 20.0f * dpiScale);
    Backend::UiFont fontTitle = Backend::LoadUiFont("Bold.ttf", 24.0f * dpiScale);
    Backend::UiFont fontSuperTitle = Backend::LoadUiFont("Bold.ttf", 28.0f * dpiScale);

    UI::ApplyTheme(dpiScale);
    UI::SetDefaultFont(&fontRegular);

    char username[64] = "";
    char password[64] = "";
    bool rememberMe = false;
    bool running = true;

    UI::SceneTransition transition;
    transition.Show(AppState_Login);

    while (running && !Backend::ShouldCloseApp()) {
        transition.Update(GetFrameTime());
        if (transition.ConsumeJustSwapped()) {
            ResizeWindowForState((AppState)transition.Current(), dpiScale);
        }

        BeginDrawing();
        ClearBackground(BLANK);

        float popAlpha = transition.Alpha();
        float popScale = transition.Scale();
        float contentAlpha = transition.ContentAlpha();
        AppState state = (AppState)transition.Current();

        if (state == AppState_Login) {
            if (UI::BeginCard("##LoginCard", 320.0f, dpiScale, popAlpha, popScale, contentAlpha)) {
                UI::SetCursorPosY(UI::GetCursorPosY() - 5.0f * dpiScale);
                UI::PushFont(&fontTitle);
                UI::TextDisabled("Sign In");
                UI::PopFont();

                int tlAction = UI::TrafficLights(dpiScale);
                if (tlAction & UI::TL_Close)    running = false;
                if (tlAction & UI::TL_Minimize) Backend::MinimizeAppWindow();

                UI::Dummy(0.0f, 20.0f * dpiScale);

                UI::Text("Username");
                bool enterUser = UI::InputTextWithHint("##user", "name@domain.com", username, sizeof(username), false, dpiScale);

                UI::Spacing();
                UI::Text("Password");
                bool enterPass = UI::InputTextWithHint("##pass", "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2", password, sizeof(password), true, dpiScale);

                UI::Spacing();
                UI::Checkbox("Remember me", &rememberMe, dpiScale);
                UI::Dummy(0.0f, 10.0f * dpiScale);

                if (UI::Button("Log In", { -FLT_MIN, 42.0f * dpiScale }) || enterUser || enterPass) {
                    if (std::strcmp(username, kValidUser) == 0 && std::strcmp(password, kValidPass) == 0) {
                        transition.SwitchTo(AppState_Main);
                    }
                    else {
                        UI::OpenPopup("##LoginPopup");
                    }
                }

                static float modalAlpha = 0.0f;
                if (modalAlpha > 0.001f) {
                    Rectangle cardRect = UI::GetWindowRect();
                    Backend::DrawSdfRect(cardRect, UI::GetStyle().windowRounding,
                        Color{ 0, 0, 0, (uint8_t)(130.0f * modalAlpha) });
                }

                modalAlpha = UI::NoticeModal("##LoginPopup", "Sign In Failed", "Incorrect credentials",
                    &fontTitle, dpiScale);
            }
            UI::EndCard();
        }
        else {
            if (UI::BeginPanel("##MainPanel", dpiScale, popAlpha, popScale, contentAlpha)) {
                bool maximized = Backend::IsAppMaximized();

                UI::BeginPanelHeader(60.0f * dpiScale);
                {
                    float trafficLightsWidth = (6.0f * 2.0f * 3.0f + 8.0f * 2.0f) * dpiScale;
                    float scrollWidth = UI::GetWindowWidth() - trafficLightsWidth - (100.0f * dpiScale);

                    UI::PushStyleVar(UI::Var_ScrollbarSize, 3.0f * dpiScale);
                    UI::BeginHorizontalScrollArea("##TabBarScroll", scrollWidth, 32.0f * dpiScale);

                    for (int i = 0; i < (int)s_tabs.size(); ++i) {
                        if (i > 0) UI::SameLine(0.0f, 4.0f * dpiScale);
                        bool closed = false;
                        bool canClose = (s_tabs.size() > 1);

                        if (UI::TabItem(s_tabs[i].id, s_tabs[i].title.c_str(), s_tabs[i].id == s_activeTabId, canClose, &closed, dpiScale)) {
                            s_activeTabId = s_tabs[i].id;
                        }

                        if (closed) {
                            if (s_activeTabId == s_tabs[i].id) {
                                if (i + 1 < (int)s_tabs.size()) s_activeTabId = s_tabs[i + 1].id;
                                else if (i > 0)                 s_activeTabId = s_tabs[i - 1].id;
                            }
                            s_tabs.erase(s_tabs.begin() + i);
                            --i;
                        }
                    }

                    static Rectangle s_plusBtnRect = {};
                    bool openDropdown = false;

                    UI::SameLine(0.0f, 4.0f * dpiScale);
                    if (UI::TabPlusButton(dpiScale)) {
                        openDropdown = true;
                        s_plusBtnRect = UI::GetLastItemRect();
                    }

                    UI::EndHorizontalScrollArea(s_scrollToEnd);
                    s_scrollToEnd = false;
                    UI::PopStyleVar();

                    if (openDropdown) {
                        UI::OpenPopup("##NewTabDropdown");
                        UI::SetNextPopupPos({ s_plusBtnRect.x, s_plusBtnRect.y + s_plusBtnRect.height + 4.0f * dpiScale });
                    }

                    int chosen = UI::TabDropdownMenu("##NewTabDropdown", kAvailableTabs,
                        (int)(sizeof(kAvailableTabs) / sizeof(kAvailableTabs[0])), dpiScale, false);
                    if (chosen >= 0) {
                        s_tabs.push_back({ s_nextTabId++, kAvailableTabs[chosen] });
                        s_activeTabId = s_tabs.back().id;
                        s_scrollToEnd = true;
                    }

                    int tlAction = UI::TrafficLights(dpiScale);
                    if (tlAction & UI::TL_Close)    running = false;
                    if (tlAction & UI::TL_Minimize) Backend::MinimizeAppWindow();
                    if (tlAction & UI::TL_Maximize) {
                        if (maximized) Backend::RestoreAppWindow();
                        else Backend::MaximizeAppWindow();
                    }
                }
                UI::EndPanelHeader(maximized);

                UI::Dummy(0.0f, 10.0f * dpiScale);

                const char* curTabTitle = "None";
                for (const auto& tab : s_tabs) {
                    if (tab.id == s_activeTabId) {
                        curTabTitle = tab.title.c_str();
                        break;
                    }
                }

                UI::PushFont(&fontSuperTitle);
                UI::Text(curTabTitle);
                UI::PopFont();
                UI::Dummy(0.0f, 6.0f * dpiScale);

                char tabDesc[256];
                std::snprintf(tabDesc, sizeof(tabDesc),
                    "Viewing %s tab content. You can add more tabs via the + button, close them with the 'x', or scroll horizontally when overflowing.",
                    curTabTitle);
                UI::PushFont(&fontSuperRegular);
                UI::TextWrapped(tabDesc);
                UI::PopFont();
                UI::Dummy(0.0f, 20.0f * dpiScale);

                if (UI::Button("Log Out", { 100.0f * dpiScale, 38.0f * dpiScale })) {
                    username[0] = '\0';
                    password[0] = '\0';
                    rememberMe = false;
                    transition.SwitchTo(AppState_Login);
                }
            }
            UI::EndPanel();
        }

        EndDrawing();
    }

    Backend::UnloadUiFont(fontRegular);
    Backend::UnloadUiFont(fontSuperRegular);
    Backend::UnloadUiFont(fontTitle);
    Backend::UnloadUiFont(fontSuperTitle);
    Backend::Shutdown();
    CloseWindow();
    return 0;
}

// ============================================================================
// SECTION 4 — Backend implementation (GLSL SDF + Win32 layered presenter)
// ============================================================================
#ifdef _WIN32
#define Rectangle    W32_Rectangle
#define CloseWindow  W32_CloseWindow
#define ShowCursor   W32_ShowCursor
#define LoadImage    W32_LoadImage
#define DrawText     W32_DrawText
#define DrawTextEx   W32_DrawTextEx
#define PlaySound    W32_PlaySound
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <GL/gl.h>
#undef Rectangle
#undef CloseWindow
#undef ShowCursor
#undef LoadImage
#undef DrawText
#undef DrawTextEx
#undef PlaySound
#ifndef GL_BGRA
#define GL_BGRA 0x80E1
#endif
#ifdef _MSC_VER
#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#endif
#endif

namespace Backend {

#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
    static const char* kSdfRectFrag = R"(
        #version 100
        precision mediump float;
        varying vec2 fragTexCoord;
        varying vec4 fragColor;
        uniform vec2  uSize;
        uniform vec2  uBoxOffset;
        uniform vec2  uBoxSize;
        uniform float uRadius;
        uniform float uBorderWidth;
        uniform vec4  uFillColor;
        uniform vec4  uBorderColor;
        uniform vec2  uShadowOffset;
        uniform float uShadowSpread;
        uniform vec4  uShadowColor;
        uniform vec4  uRimColor;

        float sdRoundedBox(vec2 p, vec2 halfSize, float r) {
            float rad = clamp(r, 0.0, min(halfSize.x, halfSize.y));
            vec2 q = abs(p) - halfSize + vec2(rad);
            return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - rad;
        }
        vec4 over(vec4 fg, vec4 bg) {
            float a = fg.a + bg.a * (1.0 - fg.a);
            vec3 rgb = (a > 0.0001) ? (fg.rgb * fg.a + bg.rgb * bg.a * (1.0 - fg.a)) / a : vec3(0.0);
            return vec4(rgb, a);
        }
        void main() {
            vec2 p = fragTexCoord * uSize;
            vec2 center = uBoxOffset + uBoxSize * 0.5;
            vec2 halfSize = uBoxSize * 0.5;
            float d = sdRoundedBox(p - center, halfSize, uRadius);
            float aa = 0.75;
            vec4 col = vec4(0.0);
            if (uShadowSpread > 0.01 && uShadowColor.a > 0.001) {
                float ds = sdRoundedBox(p - (center + uShadowOffset), halfSize, uRadius);
                float t = clamp(1.0 - max(ds, 0.0) / uShadowSpread, 0.0, 1.0);
                col = vec4(uShadowColor.rgb, pow(t, 2.35) * uShadowColor.a);
            }
            if (uRimColor.a > 0.001) {
                float rimMask = clamp((1.0 - smoothstep(1.0 - aa, 1.0 + aa, d)) * smoothstep(-aa, aa, d), 0.0, 1.0);
                if (rimMask > 0.001) col = over(vec4(uRimColor.rgb, uRimColor.a * rimMask), col);
            }
            float fillMask = 1.0 - smoothstep(-aa, aa, d);
            if (fillMask > 0.001 && uFillColor.a > 0.001) col = over(vec4(uFillColor.rgb, uFillColor.a * fillMask), col);
            if (uBorderWidth > 0.001 && uBorderColor.a > 0.001) {
                float borderMask = clamp((1.0 - smoothstep(-aa, aa, d)) * smoothstep(-uBorderWidth - aa, -uBorderWidth + aa, d), 0.0, 1.0);
                if (borderMask > 0.001) col = over(vec4(uBorderColor.rgb, uBorderColor.a * borderMask), col);
            }
            if (col.a < 0.001) discard;
            gl_FragColor = vec4(col.rgb, col.a * fragColor.a);
        }
    )";
    static const char* kSdfLineFrag = R"(
        #version 100
        precision mediump float;
        varying vec2 fragTexCoord;
        varying vec4 fragColor;
        uniform vec2  uSize;
        uniform vec2  uA;
        uniform vec2  uB;
        uniform float uThickness;
        uniform vec4  uColor;
        void main() {
            vec2 p = fragTexCoord * uSize;
            vec2 pa = p - uA, ba = uB - uA;
            float denom = dot(ba, ba);
            float h = (denom > 0.00001) ? clamp(dot(pa, ba) / denom, 0.0, 1.0) : 0.0;
            float d = length(pa - ba * h) - uThickness * 0.5;
            float alpha = 1.0 - smoothstep(-0.75, 0.75, d);
            if (alpha < 0.001) discard;
            gl_FragColor = vec4(uColor.rgb, uColor.a * alpha * fragColor.a);
        }
    )";
#else
    static const char* kSdfRectFrag = R"(
        #version 330
        in vec2 fragTexCoord;
        in vec4 fragColor;
        uniform vec2  uSize;
        uniform vec2  uBoxOffset;
        uniform vec2  uBoxSize;
        uniform float uRadius;
        uniform float uBorderWidth;
        uniform vec4  uFillColor;
        uniform vec4  uBorderColor;
        uniform vec2  uShadowOffset;
        uniform float uShadowSpread;
        uniform vec4  uShadowColor;
        uniform vec4  uRimColor;
        out vec4 finalColor;

        float sdRoundedBox(vec2 p, vec2 halfSize, float r) {
            float rad = clamp(r, 0.0, min(halfSize.x, halfSize.y));
            vec2 q = abs(p) - halfSize + vec2(rad);
            return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - rad;
        }
        vec4 over(vec4 fg, vec4 bg) {
            float a = fg.a + bg.a * (1.0 - fg.a);
            vec3 rgb = (a > 0.0001) ? (fg.rgb * fg.a + bg.rgb * bg.a * (1.0 - fg.a)) / a : vec3(0.0);
            return vec4(rgb, a);
        }
        void main() {
            vec2 p = fragTexCoord * uSize;
            vec2 center = uBoxOffset + uBoxSize * 0.5;
            vec2 halfSize = uBoxSize * 0.5;
            float d = sdRoundedBox(p - center, halfSize, uRadius);
            float aa = max(length(vec2(dFdx(d), dFdy(d))) * 0.75, 0.001);
            vec4 col = vec4(0.0);
            if (uShadowSpread > 0.01 && uShadowColor.a > 0.001) {
                float ds = sdRoundedBox(p - (center + uShadowOffset), halfSize, uRadius);
                float t = clamp(1.0 - max(ds, 0.0) / uShadowSpread, 0.0, 1.0);
                col = vec4(uShadowColor.rgb, pow(t, 2.35) * uShadowColor.a);
            }
            if (uRimColor.a > 0.001) {
                float rimMask = clamp((1.0 - smoothstep(1.0 - aa, 1.0 + aa, d)) * smoothstep(-aa, aa, d), 0.0, 1.0);
                if (rimMask > 0.001) col = over(vec4(uRimColor.rgb, uRimColor.a * rimMask), col);
            }
            float fillMask = 1.0 - smoothstep(-aa, aa, d);
            if (fillMask > 0.001 && uFillColor.a > 0.001) col = over(vec4(uFillColor.rgb, uFillColor.a * fillMask), col);
            if (uBorderWidth > 0.001 && uBorderColor.a > 0.001) {
                float borderMask = clamp((1.0 - smoothstep(-aa, aa, d)) * smoothstep(-uBorderWidth - aa, -uBorderWidth + aa, d), 0.0, 1.0);
                if (borderMask > 0.001) col = over(vec4(uBorderColor.rgb, uBorderColor.a * borderMask), col);
            }
            if (col.a < 0.001) discard;
            finalColor = vec4(col.rgb, col.a * fragColor.a);
        }
    )";
    static const char* kSdfLineFrag = R"(
        #version 330
        in vec2 fragTexCoord;
        in vec4 fragColor;
        uniform vec2  uSize;
        uniform vec2  uA;
        uniform vec2  uB;
        uniform float uThickness;
        uniform vec4  uColor;
        out vec4 finalColor;
        void main() {
            vec2 p = fragTexCoord * uSize;
            vec2 pa = p - uA, ba = uB - uA;
            float denom = dot(ba, ba);
            float h = (denom > 0.00001) ? clamp(dot(pa, ba) / denom, 0.0, 1.0) : 0.0;
            float d = length(pa - ba * h) - uThickness * 0.5;
            float aa = max(length(vec2(dFdx(d), dFdy(d))) * 0.75, 0.001);
            float alpha = 1.0 - smoothstep(-aa, aa, d);
            if (alpha < 0.001) discard;
            finalColor = vec4(uColor.rgb, uColor.a * alpha * fragColor.a);
        }
    )";
#endif

    struct BackendState {
        Texture2D whiteTex = {};

        Shader rectShader = {};
        int locRectSize = -1, locRectBoxOffset = -1, locRectBoxSize = -1;
        int locRectRadius = -1, locRectBorderW = -1, locRectFillCol = -1;
        int locRectBorderCol = -1, locRectShadowOff = -1, locRectShadowSpr = -1;
        int locRectShadowCol = -1, locRectRimCol = -1;

        Shader lineShader = {};
        int locLineSize = -1, locLineA = -1, locLineB = -1, locLineThick = -1, locLineColor = -1;

        RenderTexture2D popRt = {};
        int popRtW = 0, popRtH = 0;
        bool inPopRt = false;

        std::vector<Rectangle> scissorStack;
        bool homePressed = false;
        bool endPressed = false;
        bool homeEndForceShift = false;

#ifdef _WIN32
        RenderTexture2D winRt = {};
        int winRtW = 0, winRtH = 0;
        bool inWinRt = false;

        HWND glfwHwnd = nullptr;
        HWND layerHwnd = nullptr;
        bool layerShown = false;
        bool isMaximized = false;
        bool closeRequested = false;
        bool syncingFromApp = false;
        int requestedCursor = MOUSE_CURSOR_DEFAULT;

        HDC memDc = nullptr;
        HBITMAP dibBmp = nullptr;
        HGDIOBJ oldBmp = nullptr;
        void* dibBits = nullptr;
        int dibW = 0, dibH = 0;
#endif
    };
    static BackendState s_bk;

#ifdef _WIN32
    static HCURSOR CursorForRaylibId(int cursorId) {
        LPCWSTR name = IDC_ARROW;
        switch (cursorId) {
        case MOUSE_CURSOR_IBEAM:       name = IDC_IBEAM; break;
        case MOUSE_CURSOR_POINTING_HAND: name = IDC_HAND; break;
        case MOUSE_CURSOR_RESIZE_EW:   name = IDC_SIZEWE; break;
        case MOUSE_CURSOR_RESIZE_NS:   name = IDC_SIZENS; break;
        case MOUSE_CURSOR_RESIZE_NWSE: name = IDC_SIZENWSE; break;
        case MOUSE_CURSOR_RESIZE_NESW: name = IDC_SIZENESW; break;
        case MOUSE_CURSOR_RESIZE_ALL:  name = IDC_SIZEALL; break;
        case MOUSE_CURSOR_NOT_ALLOWED: name = IDC_NO; break;
        default: name = IDC_ARROW; break;
        }
        return LoadCursorW(nullptr, name);
    }

    static LRESULT CALLBACK LayerWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        switch (msg) {
        case WM_CLOSE:
            s_bk.closeRequested = true;
            return 0;
        case WM_GETMINMAXINFO: {
            LPMINMAXINFO mmi = (LPMINMAXINFO)lParam;
            HMONITOR hMon = MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi = { sizeof(mi) };
            GetMonitorInfoW(hMon, &mi);
            mmi->ptMaxPosition.x = mi.rcWork.left - mi.rcMonitor.left;
            mmi->ptMaxPosition.y = mi.rcWork.top - mi.rcMonitor.top;
            mmi->ptMaxSize.x = mi.rcWork.right - mi.rcWork.left;
            mmi->ptMaxSize.y = mi.rcWork.bottom - mi.rcWork.top;
            return 0;
        }
        case WM_SIZE:
            if (wParam == SIZE_MAXIMIZED) s_bk.isMaximized = true;
            else if (wParam == SIZE_RESTORED) s_bk.isMaximized = false;
            if (wParam != SIZE_MINIMIZED && s_bk.glfwHwnd && !s_bk.syncingFromApp) {
                RECT rc = {};
                GetWindowRect(hWnd, &rc);
                SetWindowPos(s_bk.glfwHwnd, nullptr, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                    SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
            }
            return 0;
        case WM_MOVE:
            if (!IsIconic(hWnd) && s_bk.glfwHwnd && !s_bk.syncingFromApp) {
                RECT rc = {};
                GetWindowRect(hWnd, &rc);
                SetWindowPos(s_bk.glfwHwnd, nullptr, rc.left, rc.top, 0, 0,
                    SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
            }
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lParam) == HTCLIENT) {
                SetCursor(CursorForRaylibId(s_bk.requestedCursor));
                return TRUE;
            }
            break;
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN:
            SetFocus(hWnd);
            if (s_bk.glfwHwnd) SendMessageW(s_bk.glfwHwnd, msg, wParam, lParam);
            SetCapture(hWnd);
            return 0;
        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
        case WM_MBUTTONUP:
            if (GetCapture() == hWnd) ReleaseCapture();
            if (s_bk.glfwHwnd) SendMessageW(s_bk.glfwHwnd, msg, wParam, lParam);
            return 0;
        case WM_MOUSEMOVE:
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
            if (s_bk.glfwHwnd) SendMessageW(s_bk.glfwHwnd, msg, wParam, lParam);
            return 0;
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            if (wParam == VK_HOME) {
                s_bk.homePressed = true;
                if (!(HIWORD(lParam) & KF_EXTENDED) && (GetAsyncKeyState(VK_SHIFT) & 0x8000)) {
                    s_bk.homeEndForceShift = true;
                }
            }
            else if (wParam == VK_END) {
                s_bk.endPressed = true;
                if (!(HIWORD(lParam) & KF_EXTENDED) && (GetAsyncKeyState(VK_SHIFT) & 0x8000)) {
                    s_bk.homeEndForceShift = true;
                }
            }
            if (s_bk.glfwHwnd) SendMessageW(s_bk.glfwHwnd, msg, wParam, lParam);
            return 0;
        case WM_KEYUP:
        case WM_SYSKEYUP:
        case WM_CHAR:
            if (s_bk.glfwHwnd) SendMessageW(s_bk.glfwHwnd, msg, wParam, lParam);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            ValidateRect(hWnd, nullptr);
            return 0;
        }
        return DefWindowProcW(hWnd, msg, wParam, lParam);
    }

    static void EnsureWin32Dib(int w, int h) {
        if (s_bk.dibBmp && s_bk.dibW == w && s_bk.dibH == h) return;
        if (s_bk.dibBmp) {
            SelectObject(s_bk.memDc, s_bk.oldBmp);
            DeleteObject(s_bk.dibBmp);
            s_bk.dibBmp = nullptr;
            s_bk.dibBits = nullptr;
        }
        if (!s_bk.memDc) s_bk.memDc = CreateCompatibleDC(nullptr);

        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = w;
        bmi.bmiHeader.biHeight = h; // bottom-up DIB matches OpenGL glReadPixels directly
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;

        s_bk.dibBmp = CreateDIBSection(s_bk.memDc, &bmi, DIB_RGB_COLORS, &s_bk.dibBits, nullptr, 0);
        s_bk.oldBmp = SelectObject(s_bk.memDc, s_bk.dibBmp);
        s_bk.dibW = w;
        s_bk.dibH = h;
    }
#endif

    static void ColorToVec4(Color c, float out[4]) {
        out[0] = (float)c.r / 255.0f;
        out[1] = (float)c.g / 255.0f;
        out[2] = (float)c.b / 255.0f;
        out[3] = (float)c.a / 255.0f;
    }

    bool Init() {
        Image img = GenImageColor(1, 1, WHITE);
        s_bk.whiteTex = LoadTextureFromImage(img);
        UnloadImage(img);
        SetTextureFilter(s_bk.whiteTex, TEXTURE_FILTER_POINT);

        s_bk.rectShader = LoadShaderFromMemory(nullptr, kSdfRectFrag);
        s_bk.locRectSize = GetShaderLocation(s_bk.rectShader, "uSize");
        s_bk.locRectBoxOffset = GetShaderLocation(s_bk.rectShader, "uBoxOffset");
        s_bk.locRectBoxSize = GetShaderLocation(s_bk.rectShader, "uBoxSize");
        s_bk.locRectRadius = GetShaderLocation(s_bk.rectShader, "uRadius");
        s_bk.locRectBorderW = GetShaderLocation(s_bk.rectShader, "uBorderWidth");
        s_bk.locRectFillCol = GetShaderLocation(s_bk.rectShader, "uFillColor");
        s_bk.locRectBorderCol = GetShaderLocation(s_bk.rectShader, "uBorderColor");
        s_bk.locRectShadowOff = GetShaderLocation(s_bk.rectShader, "uShadowOffset");
        s_bk.locRectShadowSpr = GetShaderLocation(s_bk.rectShader, "uShadowSpread");
        s_bk.locRectShadowCol = GetShaderLocation(s_bk.rectShader, "uShadowColor");
        s_bk.locRectRimCol = GetShaderLocation(s_bk.rectShader, "uRimColor");

        s_bk.lineShader = LoadShaderFromMemory(nullptr, kSdfLineFrag);
        s_bk.locLineSize = GetShaderLocation(s_bk.lineShader, "uSize");
        s_bk.locLineA = GetShaderLocation(s_bk.lineShader, "uA");
        s_bk.locLineB = GetShaderLocation(s_bk.lineShader, "uB");
        s_bk.locLineThick = GetShaderLocation(s_bk.lineShader, "uThickness");
        s_bk.locLineColor = GetShaderLocation(s_bk.lineShader, "uColor");

#ifdef _WIN32
        s_bk.glfwHwnd = (HWND)GetWindowHandle();
        if (s_bk.glfwHwnd) {
            // Keep GLFW's hidden OpenGL window off the taskbar
            LONG_PTR ex = GetWindowLongPtrW(s_bk.glfwHwnd, GWL_EXSTYLE);
            SetWindowLongPtrW(s_bk.glfwHwnd, GWL_EXSTYLE, (ex & ~WS_EX_APPWINDOW) | WS_EX_TOOLWINDOW);

            HINSTANCE hInst = GetModuleHandleW(nullptr);
            WNDCLASSEXW wc = {};
            wc.cbSize = sizeof(wc);
            wc.style = CS_DBLCLKS;
            wc.lpfnWndProc = LayerWndProc;
            wc.hInstance = hInst;
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            wc.lpszClassName = L"ModernUIKitLayer";
            RegisterClassExW(&wc);

            RECT rc = {};
            GetWindowRect(s_bk.glfwHwnd, &rc);
            s_bk.layerHwnd = CreateWindowExW(
                WS_EX_LAYERED | WS_EX_APPWINDOW,
                L"ModernUIKitLayer", L"Sign In",
                WS_POPUP | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU,
                rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                nullptr, nullptr, hInst, nullptr
            );
        }
#endif
        return IsShaderValid(s_bk.rectShader) && IsShaderValid(s_bk.lineShader);
    }

    void Shutdown() {
#ifdef _WIN32
        if (s_bk.layerHwnd) {
            DestroyWindow(s_bk.layerHwnd);
            s_bk.layerHwnd = nullptr;
            UnregisterClassW(L"ModernUIKitLayer", GetModuleHandleW(nullptr));
        }
        if (s_bk.dibBmp) {
            SelectObject(s_bk.memDc, s_bk.oldBmp);
            DeleteObject(s_bk.dibBmp);
        }
        if (s_bk.memDc) DeleteDC(s_bk.memDc);
        if (s_bk.winRt.id > 0) UnloadRenderTexture(s_bk.winRt);
#endif
        if (s_bk.popRt.id > 0) UnloadRenderTexture(s_bk.popRt);
        UnloadShader(s_bk.rectShader);
        UnloadShader(s_bk.lineShader);
        UnloadTexture(s_bk.whiteTex);
    }

    float GetFbScale() {
        int sw = std::max(1, GetScreenWidth());
        int rw = std::max(1, GetRenderWidth());
        return (float)rw / (float)sw;
    }

    float GetUiScale() {
        Vector2 dpi = GetWindowScaleDPI();
        float fb = GetFbScale();
        if (fb > 1.05f) return 1.0f;
        return std::max(1.0f, dpi.x);
    }

    float GetFontDpiScale() {
        return GetFbScale();
    }

    UiFont LoadUiFont(const char* path, float ptSize, float weight) {
        UiFont out;
        float fb = GetFbScale();
        int pxSize = std::max(8, (int)roundf(ptSize * fb));
        out.ptSize = (float)pxSize / fb;

        if (FileExists(path)) {
            std::vector<int> cps;
            for (int c = 32; c <= 126; ++c) cps.push_back(c);
            for (int c = 160; c <= 255; ++c) cps.push_back(c);
            cps.push_back(0x2022);

            Font f = LoadFontEx(path, pxSize, cps.data(), (int)cps.size());
            if (f.texture.id > 0) {
                if (weight > 0.001f) {
                    Image atlas = LoadImageFromTexture(f.texture);
                    ImageFormat(&atlas, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
                    Color* px = (Color*)atlas.data;
                    int w = atlas.width;
                    int h = atlas.height;
                    std::vector<uint8_t> origA((size_t)(w * h));
                    for (int i = 0; i < w * h; ++i) origA[i] = px[i].a;

                    float gamma = 1.0f / (1.0f + weight * 0.65f);
                    float dilate = std::clamp(weight * 0.45f, 0.0f, 0.55f);

                    for (int y = 0; y < h; ++y) {
                        for (int x = 0; x < w; ++x) {
                            float a = (float)origA[y * w + x] / 255.0f;
                            float leftA = (x > 0) ? ((float)origA[y * w + (x - 1)] / 255.0f) : 0.0f;
                            float combined = std::min(1.0f, std::max(a, a + leftA * dilate * (1.0f - a)));
                            float boosted = (combined > 0.001f) ? powf(combined, gamma) : 0.0f;
                            px[y * w + x] = Color{ 255, 255, 255, (uint8_t)std::clamp(boosted * 255.0f + 0.5f, 0.0f, 255.0f) };
                        }
                    }

                    UnloadTexture(f.texture);
                    f.texture = LoadTextureFromImage(atlas);
                    UnloadImage(atlas);
                }
                SetTextureFilter(f.texture, TEXTURE_FILTER_POINT);
                out.font = f;
                out.ownsFont = true;
            }
        }
        if (!out.ownsFont) {
            out.font = GetFontDefault();
            out.ownsFont = false;
        }
        return out;
    }

    void UnloadUiFont(UiFont& f) {
        if (f.ownsFont) {
            UnloadFont(f.font);
            f.ownsFont = false;
        }
        f.font = {};
    }

    Vector2 MeasureUiText(const UiFont& f, const char* text, float fontSize, float spacing) {
        return MeasureTextEx(f.font, text ? text : "", fontSize, spacing);
    }

    void DrawUiText(const UiFont& f, const char* text, Vector2 pos, float fontSize, Color tint, float spacing) {
        if (!text || !text[0]) return;
        float fb = GetFbScale();
        Vector2 snapped = { roundf(pos.x * fb) / fb, roundf(pos.y * fb) / fb };
        DrawTextEx(f.font, text, snapped, fontSize, spacing, tint);
    }

    static Rectangle IntersectRect(Rectangle a, Rectangle b) {
        float x1 = std::max(a.x, b.x);
        float y1 = std::max(a.y, b.y);
        float x2 = std::min(a.x + a.width, b.x + b.width);
        float y2 = std::min(a.y + a.height, b.y + b.height);
        return { x1, y1, std::max(0.0f, x2 - x1), std::max(0.0f, y2 - y1) };
    }

    static void ApplyPhysicalScissor(Rectangle logicalRect) {
        rlDrawRenderBatchActive();
        float fb = GetFbScale();
        int sx = (int)floorf(logicalRect.x * fb);
        int sw = std::max(0, (int)ceilf((logicalRect.x + logicalRect.width) * fb) - sx);
        int targetH = s_bk.inPopRt ? s_bk.popRtH :
#ifdef _WIN32
        (s_bk.inWinRt ? s_bk.winRtH : GetRenderHeight());
#else
            GetRenderHeight();
#endif
        int syTop = (int)floorf(logicalRect.y * fb);
        int sh = std::max(0, (int)ceilf((logicalRect.y + logicalRect.height) * fb) - syTop);
        int glY = targetH - (syTop + sh);
        rlEnableScissorTest();
        rlScissor(sx, glY, sw, sh);
    }

    void PushScissor(Rectangle rect) {
        Rectangle clipped = rect;
        if (!s_bk.scissorStack.empty()) clipped = IntersectRect(s_bk.scissorStack.back(), rect);
        s_bk.scissorStack.push_back(clipped);
        ApplyPhysicalScissor(clipped);
    }

    void PopScissor() {
        if (s_bk.scissorStack.empty()) return;
        s_bk.scissorStack.pop_back();
        if (s_bk.scissorStack.empty()) {
            rlDrawRenderBatchActive();
            rlDisableScissorTest();
        }
        else {
            ApplyPhysicalScissor(s_bk.scissorStack.back());
        }
    }

    bool IsPointInScissor(Vector2 p) {
        if (s_bk.scissorStack.empty()) return true;
        return CheckCollisionPointRec(p, s_bk.scissorStack.back());
    }

    void DrawSdfRect(Rectangle box, float radius, Color fillColor,
        float borderWidth, Color borderColor,
        float shadowSpread, Vector2 shadowOffset, Color shadowColor,
        Color rimColor) {
        float padL = (shadowSpread > 0.01f) ? (shadowSpread + std::max(0.0f, -shadowOffset.x) + 2.0f) : 2.0f;
        float padR = (shadowSpread > 0.01f) ? (shadowSpread + std::max(0.0f, shadowOffset.x) + 2.0f) : 2.0f;
        float padT = (shadowSpread > 0.01f) ? (shadowSpread + std::max(0.0f, -shadowOffset.y) + 2.0f) : 2.0f;
        float padB = (shadowSpread > 0.01f) ? (shadowSpread + std::max(0.0f, shadowOffset.y) + 2.0f) : 2.0f;

        Rectangle quad = { box.x - padL, box.y - padT, box.width + padL + padR, box.height + padT + padB };
        float sizeV[2] = { quad.width, quad.height };
        float boxOffV[2] = { padL, padT };
        float boxSizeV[2] = { box.width, box.height };
        float shadowOffV[2] = { shadowOffset.x, shadowOffset.y };
        float fillV[4], borderV[4], shadowV[4], rimV[4];
        ColorToVec4(fillColor, fillV);
        ColorToVec4(borderColor, borderV);
        ColorToVec4(shadowColor, shadowV);
        ColorToVec4(rimColor, rimV);

        SetShaderValue(s_bk.rectShader, s_bk.locRectSize, sizeV, SHADER_UNIFORM_VEC2);
        SetShaderValue(s_bk.rectShader, s_bk.locRectBoxOffset, boxOffV, SHADER_UNIFORM_VEC2);
        SetShaderValue(s_bk.rectShader, s_bk.locRectBoxSize, boxSizeV, SHADER_UNIFORM_VEC2);
        SetShaderValue(s_bk.rectShader, s_bk.locRectRadius, &radius, SHADER_UNIFORM_FLOAT);
        SetShaderValue(s_bk.rectShader, s_bk.locRectBorderW, &borderWidth, SHADER_UNIFORM_FLOAT);
        SetShaderValue(s_bk.rectShader, s_bk.locRectFillCol, fillV, SHADER_UNIFORM_VEC4);
        SetShaderValue(s_bk.rectShader, s_bk.locRectBorderCol, borderV, SHADER_UNIFORM_VEC4);
        SetShaderValue(s_bk.rectShader, s_bk.locRectShadowOff, shadowOffV, SHADER_UNIFORM_VEC2);
        SetShaderValue(s_bk.rectShader, s_bk.locRectShadowSpr, &shadowSpread, SHADER_UNIFORM_FLOAT);
        SetShaderValue(s_bk.rectShader, s_bk.locRectShadowCol, shadowV, SHADER_UNIFORM_VEC4);
        SetShaderValue(s_bk.rectShader, s_bk.locRectRimCol, rimV, SHADER_UNIFORM_VEC4);

        BeginShaderMode(s_bk.rectShader);
        DrawTexturePro(s_bk.whiteTex, { 0.0f, 0.0f, 1.0f, 1.0f }, quad, { 0.0f, 0.0f }, 0.0f, WHITE);
        EndShaderMode();
    }

    void DrawSdfLine(Vector2 a, Vector2 b, float thickness, Color color) {
        float pad = thickness + 2.0f;
        float minX = std::min(a.x, b.x) - pad;
        float minY = std::min(a.y, b.y) - pad;
        float maxX = std::max(a.x, b.x) + pad;
        float maxY = std::max(a.y, b.y) + pad;
        Rectangle quad = { minX, minY, maxX - minX, maxY - minY };

        float sizeV[2] = { quad.width, quad.height };
        float aLocal[2] = { a.x - minX, a.y - minY };
        float bLocal[2] = { b.x - minX, b.y - minY };
        float colV[4];
        ColorToVec4(color, colV);

        SetShaderValue(s_bk.lineShader, s_bk.locLineSize, sizeV, SHADER_UNIFORM_VEC2);
        SetShaderValue(s_bk.lineShader, s_bk.locLineA, aLocal, SHADER_UNIFORM_VEC2);
        SetShaderValue(s_bk.lineShader, s_bk.locLineB, bLocal, SHADER_UNIFORM_VEC2);
        SetShaderValue(s_bk.lineShader, s_bk.locLineThick, &thickness, SHADER_UNIFORM_FLOAT);
        SetShaderValue(s_bk.lineShader, s_bk.locLineColor, colV, SHADER_UNIFORM_VEC4);

        BeginShaderMode(s_bk.lineShader);
        DrawTexturePro(s_bk.whiteTex, { 0.0f, 0.0f, 1.0f, 1.0f }, quad, { 0.0f, 0.0f }, 0.0f, WHITE);
        EndShaderMode();
    }

    void BeginUiFrame() {
#ifdef _WIN32
        int rw = std::max(1, GetRenderWidth());
        int rh = std::max(1, GetRenderHeight());
        if (s_bk.winRt.id == 0 || s_bk.winRtW != rw || s_bk.winRtH != rh) {
            if (s_bk.winRt.id > 0) UnloadRenderTexture(s_bk.winRt);
            s_bk.winRt = LoadRenderTexture(rw, rh);
            SetTextureFilter(s_bk.winRt.texture, TEXTURE_FILTER_POINT);
            s_bk.winRtW = rw;
            s_bk.winRtH = rh;
        }
        BeginTextureMode(s_bk.winRt);
        ClearBackground(BLANK);
        s_bk.inWinRt = true;
        float fb = GetFbScale();
        if (fabsf(fb - 1.0f) > 0.001f) {
            Camera2D cam = {};
            cam.zoom = fb;
            BeginMode2D(cam);
        }
#endif
    }

    void EndUiFrame() {
#ifdef _WIN32
        if (!s_bk.inWinRt) return;
        float fb = GetFbScale();
        if (fabsf(fb - 1.0f) > 0.001f) EndMode2D();
        rlDrawRenderBatchActive();

        if (s_bk.layerHwnd && !IsIconic(s_bk.layerHwnd) && s_bk.winRtW > 0 && s_bk.winRtH > 0) {
            EnsureWin32Dib(s_bk.winRtW, s_bk.winRtH);
            if (s_bk.dibBits) {
                glReadPixels(0, 0, s_bk.winRtW, s_bk.winRtH, GL_BGRA, GL_UNSIGNED_BYTE, s_bk.dibBits);

                RECT rc = {};
                GetWindowRect(s_bk.layerHwnd, &rc);
                POINT ptDst = { rc.left, rc.top };
                POINT ptSrc = { 0, 0 };
                SIZE sz = { s_bk.winRtW, s_bk.winRtH };
                BLENDFUNCTION bf = {};
                bf.BlendOp = AC_SRC_OVER;
                bf.SourceConstantAlpha = 255;
                bf.AlphaFormat = AC_SRC_ALPHA;

                HDC hdcScreen = GetDC(nullptr);
                UpdateLayeredWindow(s_bk.layerHwnd, hdcScreen, &ptDst, &sz, s_bk.memDc, &ptSrc, 0, &bf, ULW_ALPHA);
                ReleaseDC(nullptr, hdcScreen);

                if (!s_bk.layerShown) {
                    s_bk.layerShown = true;
                    ShowWindow(s_bk.layerHwnd, SW_SHOW);
                    SetForegroundWindow(s_bk.layerHwnd);
                }
            }
        }
        EndTextureMode();
        s_bk.inWinRt = false;
#endif
    }

    void BeginPopPass() {
#ifdef _WIN32
        if (s_bk.inWinRt) {
            float fb = GetFbScale();
            if (fabsf(fb - 1.0f) > 0.001f) EndMode2D();
            EndTextureMode();
            s_bk.inWinRt = false;
        }
#endif
        int rw = std::max(1, GetRenderWidth());
        int rh = std::max(1, GetRenderHeight());
        if (s_bk.popRt.id == 0 || s_bk.popRtW != rw || s_bk.popRtH != rh) {
            if (s_bk.popRt.id > 0) UnloadRenderTexture(s_bk.popRt);
            s_bk.popRt = LoadRenderTexture(rw, rh);
            SetTextureFilter(s_bk.popRt.texture, TEXTURE_FILTER_BILINEAR);
            s_bk.popRtW = rw;
            s_bk.popRtH = rh;
        }
        BeginTextureMode(s_bk.popRt);
        ClearBackground(BLANK);
        s_bk.inPopRt = true;

        float fb = GetFbScale();
        if (fabsf(fb - 1.0f) > 0.001f) {
            Camera2D cam = {};
            cam.zoom = fb;
            BeginMode2D(cam);
        }
    }

    void EndPopPass(Vector2 center, float alpha, float scale) {
        float fb = GetFbScale();
        if (fabsf(fb - 1.0f) > 0.001f) EndMode2D();
        EndTextureMode();
        s_bk.inPopRt = false;

#ifdef _WIN32
        BeginTextureMode(s_bk.winRt);
        s_bk.inWinRt = true;
        if (fabsf(fb - 1.0f) > 0.001f) {
            Camera2D cam = {};
            cam.zoom = fb;
            BeginMode2D(cam);
        }
#endif
        if (alpha <= 0.002f) return;

        float sw = (float)GetScreenWidth();
        float sh = (float)GetScreenHeight();
        Rectangle src = { 0.0f, 0.0f, (float)s_bk.popRt.texture.width, -(float)s_bk.popRt.texture.height };
        Rectangle dst = {
            center.x - center.x * scale,
            center.y - center.y * scale,
            sw * scale,
            sh * scale
        };

        rlSetBlendFactors(RL_ONE, RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD);
        BeginBlendMode(BLEND_CUSTOM);
        uint8_t aByte = (uint8_t)std::clamp(alpha * 255.0f, 0.0f, 255.0f);
        DrawTexturePro(s_bk.popRt.texture, src, dst, { 0.0f, 0.0f }, 0.0f, Color{ aByte, aByte, aByte, aByte });
        EndBlendMode();
    }

    void BeginUiBlend() {
        rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ONE, RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD);
        BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    }

    void EndUiBlend() {
        EndBlendMode();
    }

    Vector2 GetScreenMousePos() {
#ifdef _WIN32
        POINT pt = {};
        GetCursorPos(&pt);
        return { (float)pt.x, (float)pt.y };
#else
        Vector2 win = GetWindowPosition();
        Vector2 m = GetMousePosition();
        float fb = GetUiScale();
        return { win.x + m.x * fb, win.y + m.y * fb };
#endif
    }

    Vector2 GetAppWindowPos() {
#ifdef _WIN32
        if (s_bk.layerHwnd) {
            RECT rc = {};
            GetWindowRect(s_bk.layerHwnd, &rc);
            return { (float)rc.left, (float)rc.top };
        }
#endif
        return GetWindowPosition();
    }

    void SetAppWindowPos(int x, int y) {
#ifdef _WIN32
        if (s_bk.layerHwnd) {
            s_bk.syncingFromApp = true;
            SetWindowPos(s_bk.layerHwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            if (s_bk.glfwHwnd) {
                SetWindowPos(s_bk.glfwHwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
            }
            s_bk.syncingFromApp = false;
            return;
        }
#endif
        SetWindowPosition(x, y);
    }

    void SetAppWindowSize(int logicalW, int logicalH) {
#ifdef _WIN32
        s_bk.syncingFromApp = true;
        SetWindowSize(logicalW, logicalH);
        if (s_bk.layerHwnd) {
            float fb = GetFbScale();
            int physW = (int)roundf((float)logicalW * fb);
            int physH = (int)roundf((float)logicalH * fb);
            SetWindowPos(s_bk.layerHwnd, nullptr, 0, 0, physW, physH, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        s_bk.syncingFromApp = false;
#else
        SetWindowSize(logicalW, logicalH);
#endif
    }

    void CenterWindowOnCurrentMonitor(int logicalW, int logicalH) {
        float uiScale = GetUiScale();
#ifdef _WIN32
        if (s_bk.layerHwnd) {
            HMONITOR mon = MonitorFromWindow(s_bk.layerHwnd, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi = { sizeof(mi) };
            GetMonitorInfoW(mon, &mi);
            float fb = GetFbScale();
            int physW = (int)roundf((float)logicalW * fb);
            int physH = (int)roundf((float)logicalH * fb);
            int x = mi.rcWork.left + ((mi.rcWork.right - mi.rcWork.left) - physW) / 2;
            int y = mi.rcWork.top + ((mi.rcWork.bottom - mi.rcWork.top) - physH) / 2;
            s_bk.syncingFromApp = true;
            SetWindowSize(logicalW, logicalH);
            SetWindowPosition(x, y);
            SetWindowPos(s_bk.layerHwnd, nullptr, x, y, physW, physH, SWP_NOZORDER | SWP_NOACTIVATE);
            s_bk.syncingFromApp = false;
            return;
        }
#endif
        int mon = GetCurrentMonitor();
        Vector2 monPos = GetMonitorPosition(mon);
        int monW = GetMonitorWidth(mon);
        int monH = GetMonitorHeight(mon);
        int physW = (int)roundf((float)logicalW * uiScale);
        int physH = (int)roundf((float)logicalH * uiScale);
        int x = (int)roundf(monPos.x + (float)(monW - physW) * 0.5f);
        int y = (int)roundf(monPos.y + (float)(monH - physH) * 0.5f);
        SetWindowSize(logicalW, logicalH);
        SetWindowPosition(x, y);
    }

    void FitWindowToMonitorWorkArea(int insetLogical) {
        float uiScale = GetUiScale();
#ifdef _WIN32
        if (s_bk.layerHwnd) {
            HMONITOR mon = MonitorFromWindow(s_bk.layerHwnd, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi = { sizeof(mi) };
            GetMonitorInfoW(mon, &mi);
            float fb = GetFbScale();
            int insetPhys = (int)roundf((float)insetLogical * fb);
            int physW = std::max(480, (int)(mi.rcWork.right - mi.rcWork.left) - insetPhys * 2);
            int physH = std::max(340, (int)(mi.rcWork.bottom - mi.rcWork.top) - insetPhys * 2);
            int logW = (int)roundf((float)physW / fb);
            int logH = (int)roundf((float)physH / fb);
            int x = mi.rcWork.left + insetPhys;
            int y = mi.rcWork.top + insetPhys;
            s_bk.syncingFromApp = true;
            SetWindowSize(logW, logH);
            SetWindowPosition(x, y);
            SetWindowPos(s_bk.layerHwnd, nullptr, x, y, physW, physH, SWP_NOZORDER | SWP_NOACTIVATE);
            s_bk.syncingFromApp = false;
            return;
        }
#endif
        int mon = GetCurrentMonitor();
        Vector2 monPos = GetMonitorPosition(mon);
        int monW = GetMonitorWidth(mon);
        int monH = GetMonitorHeight(mon);
        int insetPhys = (int)roundf((float)insetLogical * uiScale);
        int bottomSafePhys = (int)roundf(44.0f * uiScale);
        int targetW = std::max(480, (int)roundf((float)(monW - insetPhys * 2) / uiScale));
        int targetH = std::max(340, (int)roundf((float)(monH - insetPhys * 2 - bottomSafePhys) / uiScale));

        SetWindowSize(targetW, targetH);
        SetWindowPosition((int)roundf(monPos.x) + insetPhys, (int)roundf(monPos.y) + insetPhys);
    }

    void MinimizeAppWindow() {
#ifdef _WIN32
        if (s_bk.layerHwnd) { ShowWindow(s_bk.layerHwnd, SW_MINIMIZE); return; }
#endif
        MinimizeWindow();
    }

    void MaximizeAppWindow() {
#ifdef _WIN32
        if (s_bk.layerHwnd) { ShowWindow(s_bk.layerHwnd, SW_MAXIMIZE); return; }
#endif
        MaximizeWindow();
    }

    void RestoreAppWindow() {
#ifdef _WIN32
        if (s_bk.layerHwnd) { ShowWindow(s_bk.layerHwnd, SW_RESTORE); return; }
#endif
        RestoreWindow();
    }

    bool IsAppMaximized() {
#ifdef _WIN32
        if (s_bk.layerHwnd) return IsZoomed(s_bk.layerHwnd) != FALSE || s_bk.isMaximized;
#endif
        return IsWindowState(FLAG_WINDOW_MAXIMIZED);
    }

    bool ShouldCloseApp() {
#ifdef _WIN32
        if (s_bk.closeRequested) return true;
#endif
        return WindowShouldClose();
    }

    void ApplyMouseCursor(int cursor) {
#ifdef _WIN32
        if (s_bk.requestedCursor != cursor) {
            s_bk.requestedCursor = cursor;
            SetCursor(CursorForRaylibId(cursor));
        }
#else
        SetMouseCursor(cursor);
#endif
    }

    bool IsHomeKeyPressed() {
        return s_bk.homePressed;
    }

    bool IsEndKeyPressed() {
        return s_bk.endPressed;
    }

    bool IsHomeEndShiftForced() {
        return s_bk.homeEndForceShift;
    }

    bool IsNumLockOn() {
#ifdef _WIN32
        return (GetKeyState(VK_NUMLOCK) & 1) != 0;
#else
        return false;
#endif
    }

    void ClearTransientInput() {
        s_bk.homePressed = false;
        s_bk.endPressed = false;
        s_bk.homeEndForceShift = false;
    }

    void EnableDpiAwareness() {
#ifdef _WIN32
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        if (!user32) user32 = LoadLibraryW(L"user32.dll");
        if (user32) {
            using SetDpiCtxFn = BOOL(WINAPI*)(HANDLE);
            auto fn = (SetDpiCtxFn)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
            if (fn) fn((HANDLE)-4); // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
        }
#endif
    }

} // namespace Backend