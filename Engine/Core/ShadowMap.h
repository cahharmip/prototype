#pragma once
#include "../pch.h"

struct ShadowSettings
{
	bool enabled = true;
	float halfSize = 9.0f;
	float depthRange = 80.0f;
	float strength = 0.85f;
	float normalOffset = 1.5f;
	float depthBias = 0.0008f;
	int pcfRadius = 2;
	void DrawTuningUI(unsigned mapSize);
	void Validate();
};

class ShadowMap
{
public:
	bool Init(ID3D11Device* device, UINT size = 2048);

	void Setup(DirectX::XMFLOAT3 focus, DirectX::XMFLOAT3 lightDir, const ShadowSettings& settings);
	void Begin(ID3D11DeviceContext* context);
	void End(ID3D11DeviceContext* context);
	void Bind(ID3D11DeviceContext* context, const ShadowSettings& settings);
	void BindNone(ID3D11DeviceContext* context);

	DirectX::XMMATRIX GetShaderView() const;
	DirectX::XMMATRIX GetShaderProjection() const;
	ID3D11ShaderResourceView* GetSrv() const { return m_srv.Get(); }
	UINT GetSize() const { return m_size; }

private:
	void Upload(ID3D11DeviceContext* context, const ShadowSettings& settings, bool on);
	struct alignas(16) Constants
	{
		DirectX::XMFLOAT4X4 lightViewProj;
		float texel;
		float strength;
		float normalOffsetWorld;
		float depthBias;
		int pcfRadius;
		float pad[3];
	};
	static_assert(sizeof(Constants) == 96);

	UINT m_size = 2048;
	float m_halfSize = 9.0f;
	DirectX::XMFLOAT4X4 m_view{}, m_proj{};
	Microsoft::WRL::ComPtr<ID3D11Texture2D> m_tex;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_dsv;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> m_cmpSampler;
	Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_rs;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_cb;

	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_savedRtv;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_savedDsv;
	D3D11_VIEWPORT m_savedViewport{};
};
