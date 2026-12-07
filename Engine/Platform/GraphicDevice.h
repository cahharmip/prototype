#pragma once
#include "../pch.h"

class GraphicDevice
{
public:
	bool CreateDevice(HWND hWnd);
	enum class ResizeResult { Unchanged, Resized, Failed };
	ResizeResult Resize(UINT width, UINT height);
	ID3D11Device* GetDevice() const  { return m_device.Get(); }
	ID3D11DeviceContext* GetContext() const { return m_context.Get(); }
	UINT GetWidth() const { return m_width; }
	UINT GetHeight() const { return m_height; }
	UINT GetSampleCount() const { return m_sampleCount; }
	void BeginFrame();
	void ResolveScene();
	ID3D11ShaderResourceView* GetSceneHdr() const { return m_hdr_srv.Get(); }
	ID3D11ShaderResourceView* GetSceneDepth() const { return m_depth_srv.Get(); }
	ID3D11DepthStencilView* GetSceneDepthReadOnly() const { return m_depth_readonly_view.Get(); }
	ID3D11RenderTargetView* GetBackBuffer() const { return m_back_rtv.Get(); }
	void EndFrame();
private:
	bool CreateTargets(UINT width, UINT height);
	void ReleaseTargets();

	Microsoft::WRL::ComPtr<ID3D11Device>           m_device;
	Microsoft::WRL::ComPtr<ID3D11DeviceContext>    m_context;
	Microsoft::WRL::ComPtr<IDXGISwapChain>         m_swap_chain;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_depth_stencil_view;
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_render_target;
	static constexpr UINT kMsaaSamples = 4;
	UINT m_sampleCount = 1;
	UINT m_width = 0, m_height = 0;
	Microsoft::WRL::ComPtr<ID3D11Texture2D>        m_back_buffer;
	Microsoft::WRL::ComPtr<ID3D11Texture2D>        m_msaa_color;
	static constexpr DXGI_FORMAT kSceneFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;
	Microsoft::WRL::ComPtr<ID3D11Texture2D>          m_hdr_resolved;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_hdr_srv;
	Microsoft::WRL::ComPtr<ID3D11Texture2D>          m_depth_stencil;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_depth_readonly_view;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_depth_srv;
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView>   m_back_rtv;
	Microsoft::WRL::ComPtr<ID3D11BlendState>       m_blendState;
};
