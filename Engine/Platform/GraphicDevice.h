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
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_render_target;
	Microsoft::WRL::ComPtr<ID3D11BlendState>       m_blendState;
};