#pragma once
#include <d3dcommon.h>
#include <d3d11.h>
#include <dxgi1_3.h>
#include <wrl/client.h>

class GraphicDevice 
{
public:
	void CreateDevice(HWND hWnd);
	Microsoft::WRL::ComPtr<ID3D11Device> GetDevice() const  { return m_device; }
	Microsoft::WRL::ComPtr<ID3D11DeviceContext> GetContext() const { return m_context; }
	void BeginFrame();
	void EndFrame();
private:
	Microsoft::WRL::ComPtr<ID3D11Device>        m_device;
	Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_context;
	Microsoft::WRL::ComPtr<IDXGISwapChain> m_swap_chain;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_depth_stencil_view;
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_render_target;
	D3D_FEATURE_LEVEL m_featureLevel;
};