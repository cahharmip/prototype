#pragma once
#include "../pch.h"

// R02 directional shadow map (シャドウマップ): the scene's depth seen from the sun goes into a texture; a lit
// pixel is in shadow when something sat closer to the sun at its spot. One map (no cascades): the fight happens
// in a small area, so the map follows the fighters (a box of halfSize metres around them) for sharp shadows.
// Owned and driven by the Renderer (R09): Setup -> Begin -> draw casters -> End -> Bind (or BindNone).

// TUNE: part of the look profile (LookProfile.h, saved in the look JSON)
struct ShadowSettings
{
	bool enabled = true;
	float halfSize = 9.0f;        // metres from the focus to the map's edge (smaller = sharper, less covered)
	float depthRange = 80.0f;     // metres the sun "camera" sees along the light
	float strength = 0.85f;       // 1 = the sun is fully blocked in shadow; < 1 lets a little through
	float normalOffset = 1.5f;    // in shadow-map texels: push the lookup off the surface (stops acne)
	float depthBias = 0.0008f;    // constant depth bias in the 0..1 depth of the map
	int pcfRadius = 2;            // 2 = 5x5 filtered taps: soft edge about 5 texels wide
	void DrawTuningUI(unsigned mapSize);
	void Validate(); // clamp to the slider ranges (a 0 m box would make the sun's matrix NaN)
};

class ShadowMap
{
public:
	bool Init(ID3D11Device* device, UINT size = 2048);

	// focus = the world point the map is centred on (between the fighters); lightDir = the way the light travels
	void Setup(DirectX::XMFLOAT3 focus, DirectX::XMFLOAT3 lightDir, const ShadowSettings& settings);
	void Begin(ID3D11DeviceContext* context);
	void End(ID3D11DeviceContext* context);
	// the lit shaders' shadow inputs for this view: the map + its settings...
	void Bind(ID3D11DeviceContext* context, const ShadowSettings& settings);
	// ...or explicitly NO shadows (strength 0: the shader skips the lookup). Every view calls one of the two, so
	// nothing from an earlier scene's view can leak in (R09 fix: the title's fighter read the fight's settings).
	void BindNone(ID3D11DeviceContext* context);

	// for the depth pass's view constants (already transposed for the shader, like the camera's)
	DirectX::XMMATRIX GetShaderView() const;
	DirectX::XMMATRIX GetShaderProjection() const;
	ID3D11ShaderResourceView* GetSrv() const { return m_srv.Get(); } // render debug: preview the map
	UINT GetSize() const { return m_size; }

private:
	void Upload(ID3D11DeviceContext* context, const ShadowSettings& settings, bool on);
	struct alignas(16) Constants // must match ShadowBuffer in Lighting.hlsli
	{
		DirectX::XMFLOAT4X4 lightViewProj; // world -> shadow-map clip space (transposed)
		float texel;        // 1 / size
		float strength;
		float normalOffsetWorld;
		float depthBias;
		int pcfRadius;
		float pad[3];
	};
	static_assert(sizeof(Constants) == 96);

	UINT m_size = 2048;
	float m_halfSize = 9.0f; // the box Setup built (Upload converts the normal offset with it)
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
