#pragma once
#include <d3dcommon.h>
#include <d3d11.h>
#include <dxgi1_3.h>
#include <wrl/client.h>

class GraphicDevice 
{
public:
	void CreateDevice(HWND hWnd);
private:
	Microsoft::WRL::ComPtr<ID3D11Device>        m_device;
	Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_context;
	Microsoft::WRL::ComPtr<IDXGISwapChain> m_swap_chain;
	D3D_FEATURE_LEVEL m_featureLevel;
};