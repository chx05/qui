#pragma once

#include "state.hpp"

#include <algorithm>

namespace qui::detail {

    inline void color_to_vec4(Color c, float out[4]) {
        out[0] = static_cast<float>(c.r) / 255.0f;
        out[1] = static_cast<float>(c.g) / 255.0f;
        out[2] = static_cast<float>(c.b) / 255.0f;
        out[3] = static_cast<float>(c.a) / 255.0f;
    }

    inline void draw_sdf_rect(Rectangle box, float radius, Color fill_color,
        float border_width = 0.0f, Color border_color = BLANK,
        float shadow_spread = 0.0f, Vector2 shadow_offset = { 0.0f, 0.0f }, Color shadow_color = BLANK,
        Color rim_color = BLANK) {
        const float pad_l = (shadow_spread > 0.01f) ? (shadow_spread + std::max(0.0f, -shadow_offset.x) + 2.0f) : 2.0f;
        const float pad_r = (shadow_spread > 0.01f) ? (shadow_spread + std::max(0.0f, shadow_offset.x) + 2.0f) : 2.0f;
        const float pad_t = (shadow_spread > 0.01f) ? (shadow_spread + std::max(0.0f, -shadow_offset.y) + 2.0f) : 2.0f;
        const float pad_b = (shadow_spread > 0.01f) ? (shadow_spread + std::max(0.0f, shadow_offset.y) + 2.0f) : 2.0f;

        const Rectangle quad = { box.x - pad_l, box.y - pad_t, box.width + pad_l + pad_r, box.height + pad_t + pad_b };
        const float size_v[2] = { quad.width, quad.height };
        const float box_off_v[2] = { pad_l, pad_t };
        const float box_size_v[2] = { box.width, box.height };
        const float shadow_off_v[2] = { shadow_offset.x, shadow_offset.y };
        float fill_v[4], border_v[4], shadow_v[4], rim_v[4];
        color_to_vec4(fill_color, fill_v);
        color_to_vec4(border_color, border_v);
        color_to_vec4(shadow_color, shadow_v);
        color_to_vec4(rim_color, rim_v);

        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_size, size_v, SHADER_UNIFORM_VEC2);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_box_offset, box_off_v, SHADER_UNIFORM_VEC2);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_box_size, box_size_v, SHADER_UNIFORM_VEC2);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_radius, &radius, SHADER_UNIFORM_FLOAT);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_border_w, &border_width, SHADER_UNIFORM_FLOAT);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_fill_col, fill_v, SHADER_UNIFORM_VEC4);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_border_col, border_v, SHADER_UNIFORM_VEC4);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_shadow_off, shadow_off_v, SHADER_UNIFORM_VEC2);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_shadow_spr, &shadow_spread, SHADER_UNIFORM_FLOAT);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_shadow_col, shadow_v, SHADER_UNIFORM_VEC4);
        SetShaderValue(g_bk.rect_shader, g_bk.loc_rect_rim_col, rim_v, SHADER_UNIFORM_VEC4);

        BeginShaderMode(g_bk.rect_shader);
        DrawTexturePro(g_bk.white_tex, { 0.0f, 0.0f, 1.0f, 1.0f }, quad, { 0.0f, 0.0f }, 0.0f, WHITE);
        EndShaderMode();
    }

    inline void draw_sdf_line(Vector2 a, Vector2 b, float thickness, Color color) {
        const float pad = thickness + 2.0f;
        const float min_x = std::min(a.x, b.x) - pad;
        const float min_y = std::min(a.y, b.y) - pad;
        const float max_x = std::max(a.x, b.x) + pad;
        const float max_y = std::max(a.y, b.y) + pad;
        const Rectangle quad = { min_x, min_y, max_x - min_x, max_y - min_y };

        const float size_v[2] = { quad.width, quad.height };
        const float a_local[2] = { a.x - min_x, a.y - min_y };
        const float b_local[2] = { b.x - min_x, b.y - min_y };
        float col_v[4];
        color_to_vec4(color, col_v);

        SetShaderValue(g_bk.line_shader, g_bk.loc_line_size, size_v, SHADER_UNIFORM_VEC2);
        SetShaderValue(g_bk.line_shader, g_bk.loc_line_a, a_local, SHADER_UNIFORM_VEC2);
        SetShaderValue(g_bk.line_shader, g_bk.loc_line_b, b_local, SHADER_UNIFORM_VEC2);
        SetShaderValue(g_bk.line_shader, g_bk.loc_line_thick, &thickness, SHADER_UNIFORM_FLOAT);
        SetShaderValue(g_bk.line_shader, g_bk.loc_line_color, col_v, SHADER_UNIFORM_VEC4);

        BeginShaderMode(g_bk.line_shader);
        DrawTexturePro(g_bk.white_tex, { 0.0f, 0.0f, 1.0f, 1.0f }, quad, { 0.0f, 0.0f }, 0.0f, WHITE);
        EndShaderMode();
    }

} // namespace qui::detail
