#pragma once
#include "window.inl"
#include <string>

namespace qui::detail {
    using Microsoft::WRL::ComPtr;
    inline constexpr auto surface_format = SG_PIXELFORMAT_BGRA8;

    // One premultiplied composition surface covers the interior, rim and shadow.
    // DXGI owns presentation. No mapped textures or CPU readback are needed.
    struct Composition {
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> context;
        ComPtr<IDXGISwapChain1> chain;
        ComPtr<ID3D11RenderTargetView> target;
        ComPtr<IDCompositionDevice> compositor;
        ComPtr<IDCompositionTarget> window;
        ComPtr<IDCompositionVisual> visual;
        int width = 0, height = 0;
        bool synced = true;
        std::string name = "Sokol / Direct3D 11";

        bool create(sg_environment& env, bool vsync) {
            synced = vsync;
            constexpr D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
            const auto create_device = [&](D3D_DRIVER_TYPE type) {
                return D3D11CreateDevice(nullptr, type, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                    levels, 2, D3D11_SDK_VERSION, &device, nullptr, &context);
            };
            if (FAILED(create_device(D3D_DRIVER_TYPE_HARDWARE)) &&
                FAILED(create_device(D3D_DRIVER_TYPE_WARP))) return false;

            ComPtr<IDXGIDevice> dxgi;
            ComPtr<IDXGIAdapter> adapter;
            ComPtr<IDXGIFactory2> factory;
            if (FAILED(device.As(&dxgi)) || FAILED(dxgi->GetAdapter(&adapter)) ||
                FAILED(adapter->GetParent(IID_PPV_ARGS(&factory)))) return false;

            DXGI_ADAPTER_DESC info{};
            char description[512]{};
            if (SUCCEEDED(adapter->GetDesc(&info)) &&
                WideCharToMultiByte(CP_UTF8, 0, info.Description, -1, description, sizeof(description), nullptr, nullptr)) {
                name += " / ";
                name += description;
            }

            DXGI_SWAP_CHAIN_DESC1 desc{};
            desc.Width = width = g_bk.fb_width;
            desc.Height = height = g_bk.fb_height;
            desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            desc.BufferCount = 2;
            desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
            desc.Scaling = DXGI_SCALING_STRETCH;
            desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
            if (FAILED(factory->CreateSwapChainForComposition(device.Get(), &desc, nullptr, &chain)) ||
                FAILED(DCompositionCreateDevice(dxgi.Get(), IID_PPV_ARGS(&compositor))) ||
                FAILED(compositor->CreateTargetForHwnd(hwnd, TRUE, &window)) ||
                FAILED(compositor->CreateVisual(&visual)) ||
                FAILED(visual->SetContent(chain.Get())) ||
                FAILED(window->SetRoot(visual.Get())) || FAILED(compositor->Commit())) return false;
            env.d3d11.device = device.Get();
            env.d3d11.device_context = context.Get();
            return true;
        }

        bool acquire(sg_swapchain& frame) {
            if (width != frame.width || height != frame.height) {
                context->OMSetRenderTargets(0, nullptr, nullptr);
                target.Reset();
                if (FAILED(chain->ResizeBuffers(0, frame.width, frame.height, DXGI_FORMAT_UNKNOWN, 0))) return false;
                width = frame.width;
                height = frame.height;
                sg_reset_state_cache();
            }
            if (!target) {
                ComPtr<ID3D11Texture2D> texture;
                if (FAILED(chain->GetBuffer(0, IID_PPV_ARGS(&texture))) ||
                    FAILED(device->CreateRenderTargetView(texture.Get(), nullptr, &target))) return false;
            }
            frame.d3d11.render_view = target.Get();
            return true;
        }

        bool present() {
            if (FAILED(chain->Present(synced ? 1 : 0, 0))) return false;
            if (!shown) {
                ShowWindow(hwnd, SW_SHOW);
                shown = true;
            }
            return true;
        }
    };
    inline Composition surface;
    const char* renderer_name() { return surface.name.c_str(); }
}
