#pragma once
#include "../pch.h"

class GraphicDevice 
{
public:
	bool CreateDevice(HWND hWnd);
	ID3D11Device* GetDevice() const  { return m_device.Get(); }
	ID3D11DeviceContext* GetContext() const { return m_context.Get(); }
	void BeginFrame();
	void EndFrame();
private:
	Microsoft::WRL::ComPtr<ID3D11Device>           m_device;
	Microsoft::WRL::ComPtr<ID3D11DeviceContext>    m_context;
	Microsoft::WRL::ComPtr<IDXGISwapChain>         m_swap_chain;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_depth_stencil_view;
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_render_target;   // the MSAA colour target everything draws into
	// MSAA: the flip-model swap chain can't be multisampled, so the frame is drawn into a multisampled texture and
	// resolved (each pixel's samples averaged) into the back buffer just before Present.
	static constexpr UINT kMsaaSamples = 4;
	UINT m_sampleCount = 1;                                            // kMsaaSamples, or 1 if the GPU can't
	Microsoft::WRL::ComPtr<ID3D11Texture2D>        m_back_buffer;
	Microsoft::WRL::ComPtr<ID3D11Texture2D>        m_msaa_color;
	Microsoft::WRL::ComPtr<ID3D11BlendState>       m_blendState;
};