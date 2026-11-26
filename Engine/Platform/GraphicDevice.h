#pragma once
#include "../pch.h"

class GraphicDevice 
{
public:
	bool CreateDevice(HWND hWnd);
	ID3D11Device* GetDevice() const  { return m_device.Get(); }
	ID3D11DeviceContext* GetContext() const { return m_context.Get(); }
	void BeginFrame();
	// R01: MSAA resolve of the HDR scene + tone map onto the back buffer. Call after the scene, before ImGui.
	void ResolveAndToneMap();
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
	// R01 HDR: the scene target is 16-bit float per channel, so light can go above 1.0 (a sunlit floor, a spark)
	// instead of clipping. It is resolved into m_hdr_resolved, which the tone map reads.
	static constexpr DXGI_FORMAT kSceneFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;
	Microsoft::WRL::ComPtr<ID3D11Texture2D>          m_hdr_resolved;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_hdr_srv;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_depth_srv;  // R08: the scene depth, read by the post passes
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView>   m_back_rtv;     // the back buffer: tone map + ImGui draw here
	Microsoft::WRL::ComPtr<ID3D11BlendState>       m_blendState;
};