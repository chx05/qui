#pragma once

#include <cstdint>

// These PODs also occur in application-defined Component overrides.
struct Vector2 { float x, y; };
struct Rectangle { float x, y, width, height; };
struct Color { std::uint8_t r, g, b, a; };
inline constexpr Color BLANK = {};
inline constexpr Color WHITE = {255,255,255,255};

enum MouseButton { MOUSE_BUTTON_LEFT, MOUSE_BUTTON_RIGHT };
enum MouseCursor {
    MOUSE_CURSOR_DEFAULT, MOUSE_CURSOR_ARROW, MOUSE_CURSOR_IBEAM,
    MOUSE_CURSOR_CROSSHAIR, MOUSE_CURSOR_POINTING_HAND, MOUSE_CURSOR_RESIZE_EW,
    MOUSE_CURSOR_RESIZE_NS, MOUSE_CURSOR_RESIZE_NWSE, MOUSE_CURSOR_RESIZE_NESW,
    MOUSE_CURSOR_RESIZE_ALL, MOUSE_CURSOR_NOT_ALLOWED
};
enum KeyboardKey {
    KEY_A = 65, KEY_C = 67, KEY_V = 86, KEY_X = 88,
    KEY_ESCAPE = 256, KEY_ENTER, KEY_TAB, KEY_BACKSPACE,
    KEY_DELETE = 261, KEY_RIGHT, KEY_LEFT, KEY_HOME = 268, KEY_END,
    KEY_KP_1 = 321, KEY_KP_7 = 327, KEY_KP_ENTER = 335,
    KEY_LEFT_SHIFT = 340, KEY_LEFT_CONTROL, KEY_LEFT_ALT, KEY_LEFT_SUPER,
    KEY_RIGHT_SHIFT, KEY_RIGHT_CONTROL, KEY_RIGHT_ALT, KEY_RIGHT_SUPER
};

namespace qui {
    inline bool CheckCollisionPointRec(Vector2 p, Rectangle r) {
        return p.x >= r.x && p.x < r.x + r.width && p.y >= r.y && p.y < r.y + r.height;
    }

    inline int GetCodepointNext(const char* text, int* bytes) {
        *bytes = 1;
        const auto* s = reinterpret_cast<const unsigned char*>(text);
        if (*s < 128) return *s;
        if (*s < 0xc2 || *s > 0xf4) return '?';
        const int n = *s < 0xe0 ? 2 : (*s < 0xf0 ? 3 : 4);
        int cp = *s & (127 >> n);
        for (int i = 1; i < n; ++i) {
            if ((s[i] & 0xc0) != 0x80) return '?';
            cp = (cp << 6) | (s[i] & 63);
        }
        if ((n == 3 && cp < 0x800) || (n == 4 && cp < 0x10000) ||
            (cp >= 0xd800 && cp <= 0xdfff) || cp > 0x10ffff) return '?';
        *bytes = n;
        return cp;
    }

    inline const char* CodepointToUTF8(int cp, int* bytes) {
        static thread_local char buf[5];
        if (cp < 0 || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) cp = '?';
        const int n = cp < 128 ? 1 : (cp < 2048 ? 2 : (cp < 65536 ? 3 : 4));
        *bytes = n;
        buf[n] = 0;
        for (int i = n - 1; i > 0; --i) {
            buf[i] = static_cast<char>(128 | (cp & 63));
            cp >>= 6;
        }
        buf[0] = static_cast<char>(cp | (n == 1 ? 0 : (0xff << (8 - n))));
        return buf;
    }

    double GetTime();
    float GetFrameTime();
    int GetFPS();
    int GetScreenWidth();
    int GetScreenHeight();
    int GetRenderWidth();
    int GetRenderHeight();
    Vector2 GetMousePosition();
    float GetMouseWheelMove();
    bool IsKeyDown(int key);
    bool IsKeyPressed(int key);
    bool IsKeyPressedRepeat(int key);
    bool IsMouseButtonDown(MouseButton button);
    bool IsMouseButtonPressed(MouseButton button);
    bool IsMouseButtonReleased(MouseButton button);
    int GetCharPressed();
    const char* GetClipboardText();
    void SetClipboardText(const char* text);
}
