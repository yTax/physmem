#pragma once

#include <dcomp.h>

namespace overlay
{
	namespace context
	{
		ID3D11Device* device = NULL;
		ID3D11DeviceContext* context = NULL;
		IDXGISwapChain1* swap_chain = NULL;
		ID3D11RenderTargetView* render_target_view = NULL;
		IDCompositionDevice* dcomp_device = NULL;
		IDCompositionTarget* dcomp_target = NULL;
		IDCompositionVisual* dcomp_visual = NULL;
	}

	namespace utils
	{
		POINT cursor_last_position;

		float menu_tick;

		ImGuiIO* io;

		math::vector::vector_2 overlay_size;

		ImFont* overlay_font;
		ImFont* name_font;
		ImFont* esp_icon_font;

		bool menu_opened = false, menu_init;
	}

	namespace defs
	{
		auto create_render_target() -> void
		{
			ID3D11Texture2D* back_buffer;

			overlay::context::swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer));
			overlay::context::device->CreateRenderTargetView(back_buffer, NULL, &overlay::context::render_target_view);

			back_buffer->Release();
		}

		auto init_d3d(HWND window) -> bool
		{
			const D3D_FEATURE_LEVEL feature_level_array[2] =
			{
				D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0,
			};

			UINT create_device_flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
			D3D_FEATURE_LEVEL feature_level;

			HRESULT res = D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, create_device_flags,
				feature_level_array, 2, D3D11_SDK_VERSION,
				&overlay::context::device, &feature_level, &overlay::context::context);

			if (FAILED(res))
			{
				DEV_LOG("init_d3d: D3D11CreateDevice(HARDWARE) hr=%08lx", (unsigned long)res);
				res = D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_WARP, NULL, create_device_flags,
					feature_level_array, 2, D3D11_SDK_VERSION,
					&overlay::context::device, &feature_level, &overlay::context::context);
			}
			if (FAILED(res))
			{
				DEV_LOG("init_d3d: D3D11CreateDevice(WARP) hr=%08lx", (unsigned long)res);
				return false;
			}

			IDXGIDevice* dxgi_device = nullptr;
			IDXGIAdapter* adapter = nullptr;
			IDXGIFactory2* factory = nullptr;
			if (FAILED(overlay::context::device->QueryInterface(IID_PPV_ARGS(&dxgi_device))) ||
				FAILED(dxgi_device->GetAdapter(&adapter)) ||
				FAILED(adapter->GetParent(IID_PPV_ARGS(&factory))))
			{
				DEV_LOG("init_d3d: DXGI device/adapter/factory query failed");
				if (factory) factory->Release();
				if (adapter) adapter->Release();
				if (dxgi_device) dxgi_device->Release();
				return false;
			}

			DXGI_SWAP_CHAIN_DESC1 sd = {};
			// CreateSwapChainForComposition has no output window to infer a
			// size from; Width/Height == 0 returns DXGI_ERROR_INVALID_CALL
			// (0x887A0001). Use the overlay client area, then the stored size,
			// then the monitor.
			int swap_w = (int)overlay::utils::overlay_size.x;
			int swap_h = (int)overlay::utils::overlay_size.y;
			RECT client{};
			if (window && GetClientRect(window, &client))
			{
				const int cw = client.right - client.left;
				const int ch = client.bottom - client.top;
				if (cw > 0 && ch > 0)
				{
					swap_w = cw;
					swap_h = ch;
				}
			}
			if (swap_w <= 0 || swap_h <= 0)
			{
				swap_w = GetSystemMetrics(SM_CXSCREEN);
				swap_h = GetSystemMetrics(SM_CYSCREEN);
			}
			sd.Width = (UINT)swap_w;
			sd.Height = (UINT)swap_h;
			sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			sd.Stereo = FALSE;
			sd.SampleDesc.Count = 1;
			sd.SampleDesc.Quality = 0;
			sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
			sd.BufferCount = 2;
			sd.Scaling = DXGI_SCALING_STRETCH;
			sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
			sd.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
			sd.Flags = 0;

			res = factory->CreateSwapChainForComposition(overlay::context::device, &sd, nullptr,
				&overlay::context::swap_chain);
			factory->Release();
			adapter->Release();

			if (FAILED(res))
			{
				DEV_LOG("init_d3d: CreateSwapChainForComposition hr=%08lx", (unsigned long)res);
				dxgi_device->Release();
				return false;
			}

			res = DCompositionCreateDevice(dxgi_device, IID_PPV_ARGS(&overlay::context::dcomp_device));
			dxgi_device->Release();
			if (FAILED(res))
			{
				DEV_LOG("init_d3d: DCompositionCreateDevice hr=%08lx", (unsigned long)res);
				return false;
			}

			res = overlay::context::dcomp_device->CreateTargetForHwnd(window, TRUE, &overlay::context::dcomp_target);
			if (FAILED(res))
			{
				DEV_LOG("init_d3d: CreateTargetForHwnd hr=%08lx", (unsigned long)res);
				return false;
			}
			res = overlay::context::dcomp_device->CreateVisual(&overlay::context::dcomp_visual);
			if (FAILED(res))
			{
				DEV_LOG("init_d3d: CreateVisual hr=%08lx", (unsigned long)res);
				return false;
			}
			res = overlay::context::dcomp_visual->SetContent(overlay::context::swap_chain);
			if (FAILED(res))
			{
				DEV_LOG("init_d3d: SetContent hr=%08lx", (unsigned long)res);
				return false;
			}
			res = overlay::context::dcomp_target->SetRoot(overlay::context::dcomp_visual);
			if (FAILED(res))
			{
				DEV_LOG("init_d3d: SetRoot hr=%08lx", (unsigned long)res);
				return false;
			}
			res = overlay::context::dcomp_device->Commit();
			if (FAILED(res))
			{
				DEV_LOG("init_d3d: Commit hr=%08lx", (unsigned long)res);
				return false;
			}

			overlay::defs::create_render_target();
			DEV_LOG("init_d3d: ok");
			return true;
		}

		auto cleanup_render_target() -> void
		{
			if (overlay::context::render_target_view)
			{
				overlay::context::render_target_view->Release();
				overlay::context::render_target_view = NULL;
			}
		}

		auto cleanup_device() -> void
		{
			overlay::defs::cleanup_render_target();

			if (overlay::context::dcomp_visual) { overlay::context::dcomp_visual->Release(); overlay::context::dcomp_visual = NULL; }
			if (overlay::context::dcomp_target) { overlay::context::dcomp_target->Release(); overlay::context::dcomp_target = NULL; }
			if (overlay::context::dcomp_device) { overlay::context::dcomp_device->Release(); overlay::context::dcomp_device = NULL; }
			if (overlay::context::swap_chain) { overlay::context::swap_chain->Release(); overlay::context::swap_chain = NULL; }
			if (overlay::context::context) { overlay::context::context->Release(); overlay::context::context = NULL; }
			if (overlay::context::device) { overlay::context::device->Release(); overlay::context::device = NULL; }
		}
	}

	auto ft_im(float* color) -> ImU32
	{
		if (color == nullptr) return 0xFFFFFFFF;

		return ImGui::ColorConvertFloat4ToU32(ImVec4(color[0], color[1], color[2], color[3]));
	}
}
