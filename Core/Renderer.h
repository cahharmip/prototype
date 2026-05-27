#pragma once
#include "../../Types.h"

class Transform;

class Renderer 
{
public:
	void SetupRenderPipeline(ID3D11Device* device, ID3D11DeviceContext* context);
	void Update(ID3D11DeviceContext* context, DirectX::XMMATRIX world, DirectX::XMMATRIX view, DirectX::XMMATRIX projection, DirectX::XMFLOAT3 lightDirection, DirectX::XMFLOAT4 lightColor, DirectX::XMFLOAT4 ambientColor);
private:
	Microsoft::WRL::ComPtr<ID3D11VertexShader> pVS = nullptr; //vertex shader
	Microsoft::WRL::ComPtr<ID3D11PixelShader> pPS = nullptr; // pixel shader
	Microsoft::WRL::ComPtr<ID3D11InputLayout> pLayout = nullptr; // input layout
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pCBuffer; // constant buffer
};
