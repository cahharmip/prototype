#include "PostProcess.h"
#include "../Library/imgui/imgui.h"
#include <cmath>

namespace
{
	bool Compile(const wchar_t* path, const char* target, ID3DBlob** out)
	{
		Microsoft::WRL::ComPtr<ID3DBlob> err;
		HRESULT hr = D3DCompileFromFile(path, nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE, "main", target, 0, 0, out, &err);
		if (FAILED(hr))
		{
			if (err) OutputDebugStringA((const char*)err->GetBufferPointer());
			MessageBox(nullptr, path, L"PostProcess: shader compile failed", MB_OK);
			return false;
		}
		return true;
	}
}

bool PostProcess::Init(ID3D11Device* device)
{
	Microsoft::WRL::ComPtr<ID3DBlob> vsBlob, psBlob;
	if (!Compile(L"Engine/Shader/FullscreenVS.hlsl", "vs_5_0", &vsBlob)) return false;
	if (!Compile(L"Engine/Shader/ToneMapPS.hlsl", "ps_5_0", &psBlob)) return false;
	device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_vs);
	device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_ps);

	CD3D11_BUFFER_DESC cbDesc(sizeof(Constants), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_DYNAMIC, D3D11_CPU_ACCESS_WRITE);
	if (FAILED(device->CreateBuffer(&cbDesc, nullptr, &m_cb))) return false;
	m_ready = true;
	return true;
}

void PostProcess::Apply(ID3D11DeviceContext* context, ID3D11ShaderResourceView* hdr)
{
	if (!m_ready) return;

	D3D11_MAPPED_SUBRESOURCE mapped;
	if (SUCCEEDED(context->Map(m_cb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
	{
		Constants* c = (Constants*)mapped.pData;
		c->exposure = std::exp2(m_exposureEV);
		c->op = (int)m_operator;
		context->Unmap(m_cb.Get(), 0);
	}

	// one triangle that covers the screen, made in the vertex shader from SV_VertexID: no vertex buffer
	context->IASetInputLayout(nullptr);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	context->VSSetShader(m_vs.Get(), nullptr, 0);
	context->PSSetShader(m_ps.Get(), nullptr, 0);
	context->PSSetConstantBuffers(0, 1, m_cb.GetAddressOf());
	context->PSSetShaderResources(0, 1, &hdr);
	context->OMSetBlendState(nullptr, nullptr, 0xffffffff); // overwrite, no blending
	context->OMSetDepthStencilState(nullptr, 0);
	context->RSSetState(nullptr);
	context->Draw(3, 0);

	// unbind: next frame resolves into this texture again, and a texture can't be bound as input and output
	ID3D11ShaderResourceView* none = nullptr;
	context->PSSetShaderResources(0, 1, &none);
}

void PostProcess::DrawTuningUI()
{
	ImGui::SliderFloat("Exposure (EV)", &m_exposureEV, -4.0f, 4.0f, "%.2f");
	int op = (int)m_operator;
	ImGui::Combo("Tone map", &op, "Clamp (no tone map)\0ACES (Hill fit)\0Khronos PBR Neutral\0");
	m_operator = (Operator)op;
	ImGui::TextDisabled("Clamp = what 8-bit did before: bright values clip to flat white");
}
