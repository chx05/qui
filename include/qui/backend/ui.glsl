@vs ui_vs
layout(binding=0) uniform screen {
    vec4 extent;
};
layout(location=0) in vec4 bounds;
layout(location=1) in vec4 source;
layout(location=2) in vec4 params;
layout(location=3) in vec4 offset;
layout(location=4) in vec4 fill;
layout(location=5) in vec4 border;
layout(location=6) in vec4 shadow;
layout(location=7) in vec4 rim;

out vec2 pos;
out vec4 src;
out vec4 style;
out vec2 shift;
out vec4 ink;
out vec4 outline;
out vec4 shade;
out vec4 highlight;

void main() {
    vec2 corner = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1);
    vec2 p = bounds.xy + corner * bounds.zw;
    gl_Position = vec4(p / extent.xy * vec2(2,-2) + vec2(-1,1), 0, 1);
    pos = corner * bounds.zw;
    if (params.w == 2) pos = (source.xy + corner * source.zw) / extent.zw;
    if (params.w == 3) pos = source.xy + corner * source.zw;
    src = source;
    style = params;
    shift = offset.xy;
    ink = fill;
    outline = border;
    shade = shadow;
    highlight = rim;
}
@end

@fs ui_fs
layout(binding=0) uniform texture2D tex;
layout(binding=0) uniform sampler smp;
in vec2 pos;
in vec4 src;
in vec4 style;
in vec2 shift;
in vec4 ink;
in vec4 outline;
in vec4 shade;
in vec4 highlight;
out vec4 color;

float rounded_box(vec2 p, vec2 half_size, float radius) {
    float r = clamp(radius, 0.0, min(half_size.x, half_size.y));
    vec2 q = abs(p) - half_size + vec2(r);
    return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;
}
vec4 premul(vec4 c, float mask) {
    return vec4(c.rgb, 1.0) * (c.a * mask);
}
vec4 over(vec4 fg, vec4 bg) {
    return fg + bg * (1.0 - fg.a);
}
float edge(float d) {
    return max(length(vec2(dFdx(d), dFdy(d))) * 0.75, 0.001);
}
void main() {
    if (style.w > 2.5) {
        color = texture(sampler2D(tex, smp), pos) * ink.a;
    } else if (style.w > 1.5) {
        color = premul(ink, texture(sampler2D(tex, smp), pos).r);
    } else if (style.w > 0.5) {
        vec2 pa = pos - src.xy, ba = src.zw - src.xy;
        float h = clamp(dot(pa, ba) / max(dot(ba, ba), 0.00001), 0.0, 1.0);
        float d = length(pa - ba * h) - style.x * 0.5;
        float aa = edge(d);
        color = premul(ink, 1.0 - smoothstep(-aa, aa, d));
    } else {
        vec2 half_size = src.zw * 0.5;
        vec2 p = pos - (src.xy + half_size);
        float d = rounded_box(p, half_size, style.x);
        float aa = edge(d);
        color = vec4(0);
        if (style.z > 0.01 && shade.a > 0.001) {
            float ds = rounded_box(p - shift, half_size, style.x);
            float t = clamp(1.0 - max(ds, 0.0) / style.z, 0.0, 1.0);
            color = premul(shade, pow(t, 2.35));
        }
        float outside = smoothstep(-aa, aa, d);
        float rim_mask = (1.0 - smoothstep(1.0 - aa, 1.0 + aa, d)) * outside;
        color = over(premul(highlight, rim_mask), color);
        color = over(premul(ink, 1.0 - outside), color);
        if (style.y > 0.001) {
            float mask = (1.0 - outside) * smoothstep(-style.y - aa, -style.y + aa, d);
            color = over(premul(outline, mask), color);
        }
    }
}
@end

@program qui_ui ui_vs ui_fs
