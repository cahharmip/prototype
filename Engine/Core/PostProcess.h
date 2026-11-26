#pragma once
#include "../pch.h"

// Last steps of the frame, on the resolved HDR scene (+ the scene's depth), onto the 8-bit back buffer:
//   R08 half-res prep: colour + linear depth at half size (the input of the next two)
//   R08 depth of field (被写界深度): far background out of focus, the fighters sharp. Gather blur with a golden-
//       angle disc, each sample weighted by ITS OWN blur size, so a sharp fighter never smears onto the background
//       (scatter-as-gather, Jimenez "Next Generation Post Processing in Call of Duty: Advanced Warfare" 2014)
//   R08 light shafts (ゴッドレイ): bright far haze / sky smeared toward the sun on screen (Mitchell, "Volumetric
//       Light Scattering as a Post-Process", GPU Gems 3, 2007)
//   R03 bloom: the scene blurred wide through a mip chain (13-tap down, tent up: Jimenez 2014)
//   exposure (EV) -> R04 grade -> tone map -> sRGB encode -> R08 film grain; R08 lens colour fringing on the input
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

	bool Init(ID3D11Device* device, UINT width, UINT height, UINT depthSamples);
	// hdr = the resolved scene, depth = the scene's depth buffer (multisampled when MSAA is on);
	// draws into backBuffer and leaves it bound (no depth)
	void Apply(ID3D11DeviceContext* context, ID3D11ShaderResourceView* hdr, ID3D11ShaderResourceView* depth,
		ID3D11RenderTargetView* backBuffer);
	// R08: the scene tells the post passes where the camera, the sun and the subject are, every frame. A frame
	// without it (the title) gets no depth of field and no shafts.
	void SetFrameCamera(DirectX::FXMMATRIX viewProjCpu, DirectX::XMFLOAT3 camPos, DirectX::XMFLOAT3 lightDir,
		float nearZ, float farZ, DirectX::XMFLOAT3 focusPoint);
	void DrawTuningUI();
	void DrawRenderDebugUI(); // view modes + GPU pass timings

	// TUNE: exposure + tone map. R08: every default below = the gladiator-dusk look (the director's reference)
	float m_exposureEV = -0.2f;               // +1 EV = twice as bright, before the tone map
	Operator m_operator = Operator::AcesHill;

	// TUNE: R03 bloom
	bool m_bloomOn = true;
	float m_bloomIntensity = 0.12f;          // how much of the blurred bright part is added back onto the scene
	float m_bloomRadius = 1.0f;              // tent size in texels of each mip on the way up
	float m_bloomThreshold = 0.8f;           // soft knee start in scene light (0 = everything blooms a little)

	// TUNE: R04 grade (in linear light, after exposure, before the tone map)
	bool m_gradeOn = true;
	float m_temperature = 0.12f;             // + warm (sun), - cool
	float m_contrast = 1.35f;                // around middle grey (0.18), in log space
	float m_saturation = 0.95f;
	DirectX::XMFLOAT3 m_shadowTint{ 0.85f, 0.97f, 1.12f };    // split toning: darks a little cool...
	DirectX::XMFLOAT3 m_highlightTint{ 1.10f, 0.97f, 0.82f };  // ...lights a little warm (teal/orange, film look)
	float m_vignette = 0.45f;                // corner darkening, like a real lens: pulls the eye to the centre

	// TUNE: R08 depth of field (far only: the fighters and the near ground stay sharp)
	bool m_dofOn = true;
	float m_focusRange = 6.0f;               // metres past the subject that stay sharp
	float m_farBlurDistance = 40.0f;         // metres over which the blur grows to full
	float m_maxBlurPx = 7.0f;                // full blur radius, in half-res pixels

	// TUNE: R08 light shafts
	bool m_shaftsOn = true;
	float m_shaftIntensity = 0.8f;
	float m_shaftDecay = 0.965f;             // per step toward the sun: lower = shorter rays
	float m_shaftDensity = 0.85f;            // how far toward the sun the rays reach (share of the distance)
	float m_shaftThreshold = 0.3f;           // only light brighter than this (scene light) casts rays
	float m_shaftSourceDepth = 60.0f;        // metres: only far things (haze, sky, the far stands) cast rays
	DirectX::XMFLOAT3 m_shaftColor{ 1.0f, 0.78f, 0.5f };

	// TUNE: R08 lens and film
	float m_grain = 0.035f;                  // film grain strength (in the final 8-bit image)
	float m_chroma = 0.35f;                  // colour fringing at the screen edges (percent of the screen)

	// Render debug: what the final pass shows instead of the finished image
	enum class View : int { Final = 0, NoPost, BloomOnly, ExposureFalseColor, Luminance, FocusBlur, ShaftsOnly };
	View m_view = View::Final;

private:
	PostProcess() = default;
	struct Target
	{
		Microsoft::WRL::ComPtr<ID3D11Texture2D> tex;
		Microsoft::WRL::ComPtr<ID3D11RenderTargetView> rtv;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
		UINT w = 0, h = 0;
		bool Create(ID3D11Device* device, DXGI_FORMAT format, UINT width, UINT height);
	};
	// one pass: up to 4 inputs at t0..t3 (+ the depth at t4, bound for the whole post), one output
	void Fullscreen(ID3D11DeviceContext* context, ID3D11PixelShader* ps, ID3D11RenderTargetView* dst, UINT w, UINT h,
		float srcTexelX, float srcTexelY, int firstPass, std::initializer_list<ID3D11ShaderResourceView*> inputs);
	void WriteConstants(ID3D11DeviceContext* context, float srcTexelX, float srcTexelY, int firstPass);

	struct alignas(16) Constants // must match PostCommon.hlsli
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
		float sunUv[2];
		float sunVisible, shaftIntensity, shaftDecay, shaftDensity;
		float shaftThreshold, shaftSourceDepth, focusDistance, focusRange;
		float shaftColor[4];
		float farBlurDistance, maxBlurPx, nearZ, farZ;
		float grain, chroma, time;
		int dofOn;
		float halfTexel[2];
		float pad[2];
	};

	static constexpr int kBloomLevels = 6;   // half res down to 1/64: the widest glow is about a tenth of the screen
	Target m_levels[kBloomLevels];
	Target m_half, m_dof, m_shafts;          // R08
	UINT m_width = 0, m_height = 0;

	// R08 per-frame camera (SetFrameCamera)
	bool m_haveCamera = false;
	float m_sunUv[2] = {};
	float m_sunVisible = 0.0f;
	float m_focusDistance = 1e6f;
	float m_nearZ = 0.1f, m_farZ = 10000.0f;
	float m_time = 0.0f;
	ID3D11ShaderResourceView* m_depth = nullptr; // this frame's depth (bound at t4 for every pass)

	Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vs;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> m_ps, m_downPs, m_upPs, m_prepPs, m_dofPs, m_shaftsPs;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_cb;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> m_linearClamp;
	Microsoft::WRL::ComPtr<ID3D11BlendState> m_additive;
	bool m_ready = false;
};
