#pragma once
#include "../pch.h"
#include "../Shader/ShaderSlots.hlsli"
#include <initializer_list>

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
// R09: owned by the Renderer (no singleton); the settings are a plain struct inside the look profile (JSON).

// TUNE: every default = the gladiator-dusk look (the director's reference). Saved in the look JSON.
struct PostSettings
{
	enum class Operator : int { Clamp = 0, AcesHill = 1, KhronosNeutral = 2 };
	float exposureEV = -0.2f;             // +1 EV = twice as bright, before the tone map
	Operator op = Operator::AcesHill;
	// R03 bloom
	bool bloomOn = true;
	float bloomIntensity = 0.12f;         // how much of the blurred bright part is added back onto the scene
	float bloomRadius = 1.0f;             // tent size in texels of each mip on the way up
	float bloomThreshold = 0.8f;          // soft knee start in scene light (0 = everything blooms a little)
	// R04 grade (in linear light, after exposure, before the tone map)
	bool gradeOn = true;
	float temperature = 0.12f;            // + warm (sun), - cool
	float contrast = 1.35f;               // around middle grey (0.18), in log space
	float saturation = 0.95f;
	DirectX::XMFLOAT3 shadowTint{ 0.85f, 0.97f, 1.12f };    // split toning: darks a little cool...
	DirectX::XMFLOAT3 highlightTint{ 1.10f, 0.97f, 0.82f }; // ...lights warm (teal/orange, film look)
	float vignette = 0.45f;               // corner darkening, like a real lens: pulls the eye to the centre
	// R08 depth of field (far only: the fighters and the near ground stay sharp)
	bool dofOn = true;
	float focusRange = 6.0f;              // metres past the subject that stay sharp
	float farBlurDistance = 40.0f;        // metres over which the blur grows to full
	float maxBlurPx = 7.0f;               // full blur radius, in half-res pixels
	// R08 light shafts
	bool shaftsOn = true;
	float shaftIntensity = 0.8f;
	float shaftDecay = 0.965f;            // per step toward the sun: lower = shorter rays
	float shaftDensity = 0.85f;           // how far toward the sun the rays reach (share of the distance)
	float shaftThreshold = 0.3f;          // only light brighter than this (scene light) casts rays
	float shaftSourceDepth = 60.0f;       // metres: only far things (haze, sky, the far stands) cast rays
	DirectX::XMFLOAT3 shaftColor{ 1.0f, 0.78f, 0.5f };
	// R08 lens and film
	float grain = 0.035f;                 // film grain strength (in the final 8-bit image)
	float chroma = 0.35f;                 // colour fringing at the screen edges (percent of the screen)
	void DrawTuningUI();
	void Validate(); // clamp to the slider ranges (a bad file can't break the image)
};

// D-45 screen-edge echo (afterimage): the world at the screen edges leaves an echo of the last frames that drifts
// outward like wind; the centre stays clear. A history of past frames (half res) is kept while it is on: each frame
// keeps `persistence` of the old echo, read a little further in (`push`), so it flows out. It knows nothing about
// WHY it plays: the game hands in a profile's settings and how strong it is right now (0 = off: no pass runs and
// the history is dropped, so the next start shows no stale frames). Per-1/60 s numbers on the real clock: the
// post converts them to this frame's step, so a trail is as long at any frame rate.
struct EdgeEcho
{
	float strength = 0.0f;                // 0..1 now (the caller's ease); the profile's full strength is 1
	float persistence = 0.92f;            // share of the echo kept per 1/60 s: higher = longer trails
	float push = 0.04f;                   // outward drift per 1/60 s, share of the distance from the centre
	float wobble = 0.008f;                // gusts: sideways waver of the flow (share of the screen)
	float inner = 0.38f;                  // clear centre: no echo inside this (0 centre, 1 = middle of an edge)
	float outer = 1.05f;                  // full echo from here out (corners are ~1.4)
	float mix = 0.95f;                    // share of the scene the echo replaces at full strength
	float streaks = 0.7f;                 // 0 = an even ring of echo, 1 = broken into drifting rays (wind lines)
	DirectX::XMFLOAT3 tint{ 1.0f, 0.92f, 1.15f }; // the echo's colour (1 = as the world); a little of the HUD purple
	// wind rays: value noise around the screen, a coarse octave + a finer one turning the other way (so the ring as a
	// whole never visibly rotates). Counts are whole numbers: the ring must close with no seam at the left edge.
	float rayCount = 48.0f;               // rays around the screen (whole)
	float rayDrift = 1.5f;                // rays per second the coarse octave drifts round
	float rayContrast = 1.8f;             // how hard the rays cut: echo = saturate(noise * contrast - cut)
	float rayCut = 0.25f;
	float rayDetail = 0.4f;               // weight of the finer octave (the coarse one gets the rest)
	float rayDetailScale = 3.0f;          // the finer octave has this many times the rays (whole)
	float rayDetailSpeed = 1.3f;          // ... and drifts this many times faster, the other way
	// gusts: two sine waves around the screen bend the outward flow sideways (counts whole, for the same seam)
	float gustWaves = 7.0f;
	float gustSpeed = 2.3f;               // radians per second
	float gustDetail = 0.4f;              // weight of the second wave
	float gustDetailWaves = 13.0f;
	float gustDetailSpeed = 3.7f;         // radians per second, the other way
	float maxCatchUpSteps = 4.0f;         // a long frame (a hitch) counts as at most this many 1/60 s steps: no trail jump
	void DrawTuningUI();
	void Validate(); // clamp to the slider ranges, counts to whole numbers
};

// R08/R09: what the post passes need from the scene's view, handed in with the call (not set beforehand)
struct PostView
{
	DirectX::XMFLOAT4X4 viewProjCpu{};     // row-vector convention (NOT the shader-transposed matrices)
	DirectX::XMFLOAT3 cameraPos{};
	DirectX::XMFLOAT3 lightDir{ 0.0f, -1.0f, 0.0f }; // the way the sun's light travels
	DirectX::XMFLOAT3 focusPoint{};
	float nearZ = 0.1f, farZ = 10000.0f;
	bool hasFocus = false;                 // no subject (the title): no depth of field
	EdgeEcho echo;                         // D-45: strength 0 = off
};

class PostProcess
{
public:
	bool Init(ID3D11Device* device, UINT width, UINT height, UINT depthSamples);
	bool Resize(ID3D11Device* device, UINT width, UINT height); // the window changed size: the targets follow
	// hdr = the resolved scene, depth = the scene's depth buffer (multisampled when MSAA is on); view = nullptr
	// when no scene view was drawn this frame (no depth of field, no shafts). Draws into backBuffer.
	void Apply(ID3D11DeviceContext* context, ID3D11ShaderResourceView* hdr, ID3D11ShaderResourceView* depth,
		ID3D11RenderTargetView* backBuffer, const PostSettings& settings, const PostView* view, float frameSeconds);
	void DrawRenderDebugUI(); // view modes + GPU pass timings

	// Render debug: what the final pass shows instead of the finished image (a debug toggle: not saved)
	enum class View : int { Final = 0, NoPost, BloomOnly, ExposureFalseColor, Luminance, FocusBlur, ShaftsOnly };
	View m_view = View::Final;

private:
	struct Target
	{
		Microsoft::WRL::ComPtr<ID3D11Texture2D> tex;
		Microsoft::WRL::ComPtr<ID3D11RenderTargetView> rtv;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
		UINT w = 0, h = 0;
		bool Create(ID3D11Device* device, DXGI_FORMAT format, UINT width, UINT height);
	};
	bool CreateTargets(ID3D11Device* device, UINT width, UINT height);
	// one pass: up to 4 inputs at SLOT_TEX_POST_IN0..3 (+ the depth, bound for the whole post), one output
	void Fullscreen(ID3D11DeviceContext* context, ID3D11PixelShader* ps, ID3D11RenderTargetView* dst, UINT w, UINT h,
		float srcTexelX, float srcTexelY, int firstPass, std::initializer_list<ID3D11ShaderResourceView*> inputs);
	void WriteConstants(ID3D11DeviceContext* context, float srcTexelX, float srcTexelY, int firstPass);
	void ComputeView(const PostView& view);
	// D-45: history pass + edge mix; returns the scene the rest of the post reads
	ID3D11ShaderResourceView* ApplyEdgeEcho(ID3D11DeviceContext* context, ID3D11ShaderResourceView* hdr, const EdgeEcho& echo, float frameSeconds);

	struct alignas(16) Constants // must match PostCommon.hlsli (asserts below)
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
		float echoStrength, echoPersistence, echoPush, echoWobble; // D-45, already this frame's step
		float echoInner, echoOuter, echoMix;
		int echoFirst;
		float echoTint[3];
		float echoStreaks;
		float rayCount, rayDrift, rayContrast, rayCut;
		float rayDetail, rayDetailScale, rayDetailSpeed, gustWaves;
		float gustSpeed, gustDetail, gustDetailWaves, gustDetailSpeed;
	};
	static_assert(sizeof(Constants) == 288);
	static_assert(offsetof(Constants, gradeOn) == 80 && offsetof(Constants, sunUv) == 88);
	static_assert(offsetof(Constants, shaftColor) == 128 && offsetof(Constants, halfTexel) == 176);
	static_assert(offsetof(Constants, echoStrength) == 192 && offsetof(Constants, echoTint) == 224);
	static_assert(offsetof(Constants, rayCount) == 240 && offsetof(Constants, gustSpeed) == 272);

	static constexpr int kBloomLevels = 6;   // half res down to 1/64: the widest glow is about a tenth of the screen
	Target m_levels[kBloomLevels];
	Target m_half, m_dof, m_shafts;          // R08
	Target m_echoHistory[2], m_echoScene;    // D-45: ping-pong history (half res), the mixed scene (full res)
	int m_echoRead = 0;                      // which history holds last frame's echo
	bool m_echoValid = false;                // false: the next echo frame starts from the current image
	EdgeEcho m_echo;                         // this frame's, per-frame step (WriteConstants)
	int m_echoFirst = 0;
	UINT m_width = 0, m_height = 0;

	// this frame (set by Apply)
	const PostSettings* m_settings = nullptr;
	bool m_haveView = false;
	float m_sunUv[2] = {};
	float m_sunVisible = 0.0f;
	float m_focusDistance = 0.0f;        // set every frame (kNoFocus without a subject)
	float m_nearZ = 0.1f, m_farZ = 10000.0f;
	float m_time = 0.0f;
	ID3D11ShaderResourceView* m_depth = nullptr;

	Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vs;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> m_ps, m_downPs, m_upPs, m_prepPs, m_dofPs, m_shaftsPs, m_echoPs, m_echoMixPs;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_cb;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> m_linearClamp;
	Microsoft::WRL::ComPtr<ID3D11BlendState> m_additive;
	bool m_ready = false;
};
