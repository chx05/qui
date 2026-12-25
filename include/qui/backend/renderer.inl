#pragma once
#include "frame.hpp"
#include "dpi.hpp"
#include "shaders.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace qui::detail {
    struct Texture {
        sg_image image{};
        sg_view texture{}, attachment{};
        int width = 0, height = 0;

        void reset() {
            if (attachment.id) sg_destroy_view(attachment);
            if (texture.id) sg_destroy_view(texture);
            if (image.id) sg_destroy_image(image);
            *this = {};
        }
        bool create(int w, int h, const unsigned char* pixels = nullptr) {
            reset();
            sg_image_desc desc{};
            desc.width = width = w;
            desc.height = height = h;
            desc.pixel_format = pixels ? SG_PIXELFORMAT_R8 : surface_format;
            if (pixels) desc.data = {pixels, std::size_t(w) * h};
            else desc.usage.color_attachment = true;
            image = sg_make_image(desc);
            if (sg_query_image_state(image) != SG_RESOURCESTATE_VALID) return false;
            sg_view_desc view{};
            view.texture.image = image;
            texture = sg_make_view(view);
            if (!pixels) {
                sg_view_desc target{};
                target.color_attachment.image = image;
                attachment = sg_make_view(target);
                if (sg_query_view_state(attachment) != SG_RESOURCESTATE_VALID) return false;
            }
            return sg_query_view_state(texture) == SG_RESOURCESTATE_VALID;
        }
    };

    struct Renderer {
        sg_shader shader{};
        sg_pipeline pipeline{};
        sg_sampler point{}, linear{};
        sg_buffer stream{};
        std::size_t capacity = 0;
        Texture mask, pop;

        bool setup() {
            shader = sg_make_shader(qui_ui_shader_desc(sg_query_backend()));
            if (sg_query_shader_state(shader) != SG_RESOURCESTATE_VALID) return false;
            sg_pipeline_desc desc{};
            desc.shader = shader;
            desc.primitive_type = SG_PRIMITIVETYPE_TRIANGLE_STRIP;
            desc.layout.buffers[0].step_func = SG_VERTEXSTEP_PER_INSTANCE;
            desc.layout.buffers[0].stride = sizeof(Instance);
            static_assert(sizeof(Instance) == 8 * sizeof(Float4));
            for (int i = 0; i < 8; ++i) {
                desc.layout.attrs[i].format = SG_VERTEXFORMAT_FLOAT4;
                desc.layout.attrs[i].offset = i * sizeof(Float4);
            }
            auto& blend = desc.colors[0].blend;
            blend.enabled = true;
            blend.src_factor_rgb = blend.src_factor_alpha = SG_BLENDFACTOR_ONE;
            blend.dst_factor_rgb = blend.dst_factor_alpha = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            pipeline = sg_make_pipeline(desc);
            sg_sampler_desc samp{};
            samp.wrap_u = samp.wrap_v = SG_WRAP_CLAMP_TO_EDGE;
            samp.min_filter = samp.mag_filter = SG_FILTER_NEAREST;
            point = sg_make_sampler(samp);
            samp.min_filter = samp.mag_filter = SG_FILTER_LINEAR;
            linear = sg_make_sampler(samp);
            return sg_query_pipeline_state(pipeline) == SG_RESOURCESTATE_VALID &&
                sg_query_sampler_state(point) == SG_RESOURCESTATE_VALID &&
                sg_query_sampler_state(linear) == SG_RESOURCESTATE_VALID;
        }

        bool upload() {
            if (atlas.dirty) {
                if (!mask.create(atlas.width, atlas.height, atlas.pixels.data())) return false;
                atlas.dirty = false;
            }
            auto& items = g_bk.instances;
            if (items.empty()) return true;
            if (capacity < items.size()) {
                if (stream.id) sg_destroy_buffer(stream);
                capacity = std::max<std::size_t>(1024, items.size() * 2);
                sg_buffer_desc desc{};
                desc.size = capacity * sizeof(Instance);
                desc.usage.vertex_buffer = true;
                desc.usage.write_transient = true;
                stream = sg_make_buffer(desc);
                if (sg_query_buffer_state(stream) != SG_RESOURCESTATE_VALID) return false;
            }
            sg_write_buffer_desc write{};
            write.src.data = {items.data(), items.size() * sizeof(Instance)};
            write.dst.buffer = stream;
            sg_write_buffer_transient(write);
            return true;
        }

        void draw(sg_pass pass, bool composite) {
            auto& target = pass.action.colors[0];
            target.load_action = SG_LOADACTION_CLEAR;
            target.clear_value = {0, 0, 0, 0};
            target.store_action = SG_STOREACTION_STORE;
            sg_begin_pass(pass);
            sg_apply_pipeline(pipeline);
            const screen_t uniforms{{float(g_bk.width), float(g_bk.height), float(atlas.width), float(atlas.height)}};
            sg_apply_uniforms(UB_screen, SG_RANGE(uniforms));
            sg_bindings bindings{};
            bindings.vertex_buffers[0] = stream;
            bindings.views[VIEW_tex] = composite ? pop.texture : mask.texture;
            bindings.samplers[SMP_smp] = composite ? linear : point;

            const auto render = [&](int first, int count) {
                bindings.vertex_buffer_offsets[0] = int(first * sizeof(Instance));
                sg_apply_bindings(bindings);
                sg_draw(0, 4, count);
            };
            if (composite) render(int(g_bk.instances.size()) - 1, 1);
            else for (const auto& batch : g_bk.batches) {
                const auto& c = batch.clip;
                const float fb = get_fb_scale();
                const int x = std::max(0, int(std::floor(c.x * fb)));
                const int y = std::max(0, int(std::floor(c.y * fb)));
                const int r = std::min(g_bk.fb_width, int(std::ceil((c.x + c.width) * fb)));
                const int b = std::min(g_bk.fb_height, int(std::ceil((c.y + c.height) * fb)));
                if (x >= r || y >= b) continue;
                sg_apply_scissor_rect(x, y, r - x, b - y, true);
                render(batch.first, batch.count);
            }
            sg_end_pass();
        }

        bool present() {
            sg_pass display{};
            auto& frame = display.swapchain;
            frame.width = g_bk.fb_width;
            frame.height = g_bk.fb_height;
            frame.color_format = surface_format;
            frame.depth_format = SG_PIXELFORMAT_NONE;
            frame.sample_count = 1;
            if (!surface.acquire(frame)) return false;
            const bool animating = g_bk.alpha < 1 || g_bk.scale != 1;
            if (animating) {
                if ((pop.width != frame.width || pop.height != frame.height) &&
                    !pop.create(frame.width, frame.height)) return false;
                const float s = g_bk.scale;
                const Float4 uv = sg_query_features().origin_top_left ?
                    Float4{0, 0, 1, 1} : Float4{0, 1, 1, -1};
                g_bk.instances.push_back({
                    {g_bk.center.x * (1 - s), g_bk.center.y * (1 - s), g_bk.width * s, g_bk.height * s},
                    uv, {0, 0, 0, 3}, {}, {1, 1, 1, g_bk.alpha}, {}, {}, {}
                });
            } else if (pop.image.id) pop.reset();
            if (!upload()) return false;
            if (animating) {
                sg_pass offscreen{};
                offscreen.attachments.colors[0] = pop.attachment;
                draw(offscreen, false);
            }
            draw(display, animating);
            sg_commit();
            return surface.present();
        }
    };
    inline Renderer renderer;

    void end_ui_frame() {
        if (!renderer.present()) {
            std::fprintf(stderr, "QUI: Cannot present the frame\n");
            g_bk.close_requested = true;
        }
    }
}
