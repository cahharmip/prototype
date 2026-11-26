#pragma once
#include "../pch.h"

// The D3D11 device, the swap chain and the frame's render targets. R09: the platform layer only owns the GPU
// targets (scene colour + depth, the resolved HDR copy, the back buffer); what is DRAWN into them, including
// the post-process, belongs to the Renderer (Engine/Core). Main.cpp wires the two together.
class GraphicDevice
{
public:
	bool CreateDevice(HWND hWnd);
	// R09: the window changed size: every size-dependent target follows. Resized = the renderer and the scenes
	// must follow; Unchanged = minimised / same size; Failed = said in a message box, the device kept a usable size.
	enum class ResizeResult { Unchanged, Resized, Failed };
	ResizeResult Resize(UINT width, UINT height);
	ID3D11Device* GetDevice() const  { return m_device.Get(); }
	ID3D11DeviceContext* GetContext() const { return m_context.Get(); }
	UINT GetWidth() const { return m_width; }
	UINT GetHeight() const { return m_height; }
	UINT GetSampleCount() const { return m_sampleCount; }
	void BeginFrame();
	// R01: MSAA resolve of the HDR scene into the single-sample copy the post-process reads
	void ResolveScene();
	ID3D11ShaderResourceView* GetSceneHdr() const { return m_hdr_srv.Get(); }
	ID3D11ShaderResourceView* GetSceneDepth() const { return m_depth_srv.Get(); }
	// VFX: the same depth, bound for the depth TEST but read-only, so a shader can sample it at the same time (soft particles)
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
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_render_target;   // the MSAA colour target everything draws into
	// MSAA: the flip-model swap chain can't be multisampled, so the frame is drawn into a multisampled texture and
	// resolved (each pixel's samples averaged) before the post-process.
	static constexpr UINT kMsaaSamples = 4;
	UINT m_sampleCount = 1;                                            // kMsaaSamples, or 1 if the GPU can't
	UINT m_width = 0, m_height = 0;
	Microsoft::WRL::ComPtr<ID3D11Texture2D>        m_back_buffer;
	Microsoft::WRL::ComPtr<ID3D11Texture2D>        m_msaa_color;
	// R01 HDR: the scene target is 16-bit float per channel, so light can go above 1.0 (a sunlit floor, a spark)
	// instead of clipping. It is resolved into m_hdr_resolved, which the post-process reads.
	static constexpr DXGI_FORMAT kSceneFormat = DXGI_FORMAT_R16G16B16A16_FLOAT;
	Microsoft::WRL::ComPtr<ID3D11Texture2D>          m_hdr_resolved;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_hdr_srv;
	Microsoft::WRL::ComPtr<ID3D11Texture2D>          m_depth_stencil;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_depth_readonly_view; // VFX: READ_ONLY_DEPTH | READ_ONLY_STENCIL
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_depth_srv;  // R08: the scene depth, read by the post passes
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView>   m_back_rtv;   // the back buffer: post + ImGui draw here
	Microsoft::WRL::ComPtr<ID3D11BlendState>       m_blendState;
};
