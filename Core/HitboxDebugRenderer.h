#pragma once
#include "../../pch.h"
#include <vector>

class HitboxDebugRenderer
{
public:
	bool Init(ID3D11Device* device, const wchar_t* shaderDir);
	void DrawSphere(DirectX::XMFLOAT3 center, float radius, DirectX::XMFLOAT4 color = { 0,1,0,1 });
	void DrawCapsule(DirectX::XMFLOAT3 pointA, DirectX::XMFLOAT3 pointB, float radius, DirectX::XMFLOAT4 color = { 0,1,0,1 });
	void Flush(ID3D11DeviceContext* context);
	void AddLine(DirectX::XMFLOAT3 a, DirectX::XMFLOAT3 b, DirectX::XMFLOAT4 col);
private:
	static const UINT MAX_VERTICES = 8192;
	
	struct LineVertex
	{
		DirectX::XMFLOAT3 pos;
		DirectX::XMFLOAT4 color;
	};

	void AddCircle(DirectX::XMFLOAT3 center, DirectX::XMFLOAT3 axisX, DirectX::XMFLOAT3 axisY, float radius, DirectX::XMFLOAT4 col, int segments = 32);

	std::vector<LineVertex> m_lines;
	Microsoft::WRL::ComPtr<ID3D11Buffer>   m_vertices_buffer;
	Microsoft::WRL::ComPtr<ID3D11VertexShader>  m_VS;
	Microsoft::WRL::ComPtr<ID3D11PixelShader>   m_PS;
	Microsoft::WRL::ComPtr<ID3D11InputLayout>   m_layout;
	Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_wire_rasterizer_state;
};