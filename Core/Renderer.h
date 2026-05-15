#pragma once
#include <wrl/client.h>
#include <d3d11.h>
#include <d3dcompiler.h>

struct VERTEX
{
	FLOAT x, y, z; //position
	float color[4] = { 0.0f, 0.0f, 0.0f, 1.0f }; //color
};

class Renderer 
{
public:
	void CreatePipeline(Microsoft::WRL::ComPtr<ID3D11Device> device, Microsoft::WRL::ComPtr<ID3D11DeviceContext> context);
	void CreateVerticeAndDraw(Microsoft::WRL::ComPtr<ID3D11Device> device, Microsoft::WRL::ComPtr<ID3D11DeviceContext> context);
	void Draw();
private:
	ID3D10Blob* VS;
	Microsoft::WRL::ComPtr<ID3D11VertexShader> pVS; //vertex shader 
	Microsoft::WRL::ComPtr<ID3D11PixelShader> pPS; // pixel shader
	Microsoft::WRL::ComPtr<ID3D11InputLayout> pLayout;
};
