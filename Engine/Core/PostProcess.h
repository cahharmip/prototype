#pragma once
#include "../pch.h"
#include "../Shader/ShaderSlots.hlsli"
#include <initializer_list>

struct PostSettings
{
	enum class Operator : int { Clamp = 0, AcesHill = 1, KhronosNeutral = 2 };
	float exposureEV = -0.2f;
	Operator op = Operator::AcesHill;
	bool bloomOn = true;
	float bloomIntensity = 0.12f;
	float bloomRadius = 1.0f;
	float bloomThreshold = 0.8f;
	bool gradeOn = true;
	float temperature = 0.12f;
	float contrast = 1.35f;
	float saturation = 0.95f;
	DirectX::XMFLOAT3 shadowTint{ 0.85f, 0.97f, 1.12f };
	DirectX::XMFLOAT3 highlightTint{ 1.10f, 0.97f, 0.82f };
	float vignette = 0.45f;
	bool dofOn = true;
	float focusRange = 6.0f;
	float farBlurDistance = 40.0f;
	float maxBlurPx = 7.0f;
	bool shaftsOn = true;
	float shaftIntensity = 0.8f;
	float shaftDecay = 0.965f;
	float shaftDensity = 0.85f;
	float shaftThreshold = 0.3f;
	float shaftSourceDepth = 60.0f;
	DirectX::XMFLOAT3 shaftColor{ 1.0f, 0.78f, 0.5f };
	float grain = 0.035f;
	float chroma = 0.35f;
	void DrawTuningUI();
	void Validate();
};

struct EdgeEcho
{
	float strength = 0.0f;
	float persistence = 0.92f;
	float push = 0.04f;
	float wobble = 0.008f;
	float inner = 0.38f;
	float outer = 1.05f;
	float mix = 0.95f;
	float streaks = 0.7f;
	DirectX::XMFLOAT3 tint{ 1.0f, 0.92f, 1.15f };
	float rayCount = 48.0f;
	float rayDrift = 1.5f;
	float rayContrast = 1.8f;
	float rayCut = 0.25f;
	float rayDetail = 0.4f;
	float rayDetailScale = 3.0f;
	float rayDetailSpeed = 1.3f;
	float gustWaves = 7.0f;
	float gustSpeed = 2.3f;
	float gustDetail = 0.4f;
	float gustDetailWaves = 13.0f;
	float gustDetailSpeed = 3.7f;
	float maxCatchUpSteps = 4.0f;
	void DrawTuningUI();
	void Validate();
};

struct PostView
{
	DirectX::XMFLOAT4X4 viewProjCpu{};
	DirectX::XMFLOAT3 cameraPos{};
	DirectX::XMFLOAT3 lightDir{ 0.0f, -1.0f, 0.0f };
	DirectX::XMFLOAT3 focusPoint{};
	float nearZ = 0.1f, farZ = 10000.0f;
	bool hasFocus = false;
	EdgeEcho echo;
};

class PostProcess
{
public:
	bool Init(ID3D11Device* device, UINT width, UINT height, UINT depthSamples);
	bool Resize(ID3D11Device* device, UINT width, UINT height);
	void Apply(ID3D11DeviceContext* context, ID3D11ShaderResourceView* hdr, ID3D11ShaderResourceView* depth,
		ID3D11RenderTargetView* backBuffer, const PostSettings& settings, const PostView* view, float frameSeconds);
	void DrawRenderDebugUI();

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
	void Fullscreen(ID3D11DeviceContext* context, ID3D11PixelShader* ps, ID3D11RenderTargetView* dst, UINT w, UINT h,
		float srcTexelX, float srcTexelY, int firstPass, std::initializer_list<ID3D11ShaderResourceView*> inputs);
	void WriteConstants(ID3D11DeviceContext* context, float srcTexelX, float srcTexelY, int firstPass);
	void ComputeView(const PostView& view);
	ID3D11ShaderResourceView* ApplyEdgeEcho(ID3D11DeviceContext* context, ID3D11ShaderResourceView* hdr, const EdgeEcho& echo, float frameSeconds);

	struct alignas(16) Constants
	{
		float exposure;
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
		float echoStrength, echoPersistence, echoPush, echoWobble;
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

	static constexpr int kBloomLevels = 6;
	Target m_levels[kBloomLevels];
	Target m_half, m_dof, m_shafts;
	Target m_echoHistory[2], m_echoScene;
	int m_echoRead = 0;
	bool m_echoValid = false;
	EdgeEcho m_echo;
	int m_echoFirst = 0;
	UINT m_width = 0, m_height = 0;

	const PostSettings* m_settings = nullptr;
	bool m_haveView = false;
	float m_sunUv[2] = {};
	float m_sunVisible = 0.0f;
	float m_focusDistance = 0.0f;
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
