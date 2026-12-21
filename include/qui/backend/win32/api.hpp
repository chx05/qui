#pragma once

#include "../raylib_api.hpp"

// Keep Win32 macros and function declarations from hiding raylib names.
#ifdef _WIN32
#define Rectangle    W32_Rectangle
#define CloseWindow  W32_CloseWindow
#define ShowCursor   W32_ShowCursor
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
