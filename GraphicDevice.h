#pragma once
#include <d3dcommon.h>
#include <d3d11.h>
#include <wrl/client.h>

class GraphicDevice 
{
public:
	void CreateDevice();
private:
	Microsoft::WRL::ComPtr<ID3D11Device>        m_device;
	Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_context;
	D3D_FEATURE_LEVEL m_featureLevel;
};