#pragma once

namespace qui::detail {

#if defined(__EMSCRIPTEN__) || defined(__ANDROID__)
    inline constexpr const char* k_sdf_rect_frag = R"(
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
    inline constexpr const char* k_sdf_line_frag = R"(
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
    inline constexpr const char* k_sdf_rect_frag = R"(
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
    inline constexpr const char* k_sdf_line_frag = R"(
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

} // namespace qui::detail
