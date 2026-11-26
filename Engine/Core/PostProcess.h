#pragma once
#include "../pch.h"

// Last steps of the frame, on the resolved HDR scene, onto the 8-bit back buffer:
//   R03 bloom: the scene blurred wide through a mip chain (13-tap down, tent up: Jimenez, CoD: Advanced Warfare,
//       SIGGRAPH 2014) and blended in a little, so very bright things (sparks, sun on metal) bleed light
//   exposure (EV) -> R04 grade (white balance, contrast, saturation, split toning, vignette)
//   -> tone map (rolls bright values off instead of clipping) -> sRGB encode
// ImGui (HUD + F1) draws after this, straight onto the back buffer, so the UI colours are untouched.
class PostProcess
{
public:
	static PostProcess& Get()
	{
		static PostProcess instance;
		return instance;
	}

	enum class Operator : int { Clamp = 0, AcesHill = 1, KhronosNeutral = 2 };

	bool Init(ID3D11Device* device, UINT width, UINT height);
	// hdr = the resolved (single-sample) scene; draws into backBuffer and leaves it bound (no depth)
	void Apply(ID3D11DeviceContext* context, ID3D11ShaderResourceView* hdr, ID3D11RenderTargetView* backBuffer);
	void DrawTuningUI();
	void DrawRenderDebugUI(); // view modes + GPU pass timings

	// TUNE: exposure + tone map
	float m_exposureEV = 0.6f;               // +1 EV = twice as bright, before the tone map
	Operator m_operator = Operator::AcesHill;

	// TUNE: R03 bloom
	bool m_bloomOn = true;
	float m_bloomIntensity = 0.08f;          // how much of the blurred bright part is added back onto the scene
	float m_bloomRadius = 1.0f;              // tent size in texels of each mip on the way up
	float m_bloomThreshold = 1.0f;           // soft knee start in scene light (0 = everything blooms a little)

	// TUNE: R04 grade (in linear light, after exposure, before the tone map)
	bool m_gradeOn = true;
	float m_temperature = 0.08f;             // + warm (sun), - cool
	float m_contrast = 1.12f;                // around middle grey (0.18), in log space
	float m_saturation = 0.92f;
	DirectX::XMFLOAT3 m_shadowTint{ 0.92f, 0.97f, 1.06f };    // split toning: darks a little cool...
	DirectX::XMFLOAT3 m_highlightTint{ 1.05f, 1.0f, 0.93f };  // ...lights a little warm (teal/orange, film look)
	float m_vignette = 0.28f;                // corner darkening, like a real lens: pulls the eye to the centre

	// Render debug: what the final pass shows instead of the finished image
	enum class View : int { Final = 0, NoPost, BloomOnly, ExposureFalseColor, Luminance };
	View m_view = View::Final;

private:
	PostProcess() = default;
	void Fullscreen(ID3D11DeviceContext* context, ID3D11PixelShader* ps, ID3D11ShaderResourceView* src,
		ID3D11RenderTargetView* dst, UINT w, UINT h, float srcTexelX, float srcTexelY, int firstPass,
		ID3D11ShaderResourceView* src2 = nullptr);

	struct alignas(16) Constants
	{
		float exposure;  // 2^EV, applied in the shader
		int op;
		float bloomIntensity;
		float bloomThreshold;
		float srcTexel[2];
		float bloomRadius;
		int firstPass;
		float temperature, contrast, saturation, vignette;
		float shadowTint[4];
		float highlightTint[4];
		int gradeOn;
		int debugView;
		float pad[2];
	};

	static constexpr int kBloomLevels = 6;   // half res down to 1/64: the widest glow is about a tenth of the screen
	struct Level
	{
		Microsoft::WRL::ComPtr<ID3D11Texture2D> tex;
		Microsoft::WRL::ComPtr<ID3D11RenderTargetView> rtv;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
		UINT w = 0, h = 0;
	};
	Level m_levels[kBloomLevels];
	UINT m_width = 0, m_height = 0;

	Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vs;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> m_ps, m_downPs, m_upPs;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_cb;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> m_linearClamp;
	Microsoft::WRL::ComPtr<ID3D11BlendState> m_additive;
	bool m_ready = false;
};
