#pragma once
#include "../pch.h"

// R02 directional shadow map (シャドウマップ): the scene's depth seen from the sun goes into a texture; a lit
// pixel is in shadow when something sat closer to the sun at its spot. One map (no cascades): the fight happens
// in a small area, so the map follows the fighters (a box of m_halfSize metres around them) for sharp shadows.
//   Begin(): bind the depth target, upload the sun's view/projection as the frame's b0 -> draw casters -> End()
//   Bind(): t1 + s1 + b4 for the lit pixel shaders of the main pass
class ShadowMap
{
public:
	bool Init(ID3D11Device* device, UINT size = 2048);

	// focus = the world point the map is centred on (between the fighters); lightDir = the way the light travels
	void Setup(DirectX::XMFLOAT3 focus, DirectX::XMFLOAT3 lightDir);
	void Begin(ID3D11DeviceContext* context);
	void End(ID3D11DeviceContext* context);
	void Bind(ID3D11DeviceContext* context);
	void Unbind(ID3D11DeviceContext* context); // a scene without shadows (title): b4 strength 0

	// for Renderer::UpdateFrame during the depth pass (already transposed for the shader, like the camera's)
	DirectX::XMMATRIX GetShaderView() const;
	DirectX::XMMATRIX GetShaderProjection() const;

	void DrawTuningUI();
	ID3D11ShaderResourceView* GetSrv() const { return m_srv.Get(); } // render debug: preview the map

	// TUNE
	bool m_enabled = true;
	float m_halfSize = 9.0f;        // metres from the focus to the map's edge (smaller = sharper, less covered)
	float m_depthRange = 80.0f;     // metres the sun "camera" sees along the light
	float m_strength = 0.85f;       // 1 = the sun is fully blocked in shadow; < 1 lets a little through
	float m_normalOffset = 1.5f;    // in shadow-map texels: push the lookup off the surface (stops acne)
	float m_depthBias = 0.0008f;    // constant depth bias in the 0..1 depth of the map
	int m_pcfRadius = 2;            // 2 = 5x5 filtered taps: soft edge about 5 texels wide

private:
	struct alignas(16) Constants
	{
		DirectX::XMFLOAT4X4 lightViewProj; // world -> shadow-map clip space (transposed)
		float texel;        // 1 / size
		float strength;
		float normalOffsetWorld;
		float depthBias;
		int pcfRadius;
		float pad[3];
	};

	UINT m_size = 2048;
	DirectX::XMFLOAT4X4 m_view{}, m_proj{};
	Microsoft::WRL::ComPtr<ID3D11Texture2D> m_tex;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_dsv;
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> m_cmpSampler;
	Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_rs;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_cb;

	// what Begin() replaced, put back by End()
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_savedRtv;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_savedDsv;
	D3D11_VIEWPORT m_savedViewport{};
};
