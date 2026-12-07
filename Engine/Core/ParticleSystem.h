#pragma once
#include "../pch.h"
#include <vector>
#include <random>
#include <string>
#include "Texture.h"

struct SparkBurst
{
	DirectX::XMFLOAT3 position{};
	DirectX::XMFLOAT3 direction{ 0, 1, 0 };
	int count = 10;
	float spread = 0.4f;
	float speedMin = 2.0f, speedMax = 7.0f;
	float lifeMin = 0.25f, lifeMax = 0.5f;
	float length = 4.0f;
	float width = 0.03f;
	DirectX::XMFLOAT4 color{ 1.0f, 0.85f, 0.4f, 1.0f };
	float drag = -1.0f;
	float gravityScale = 1.0f;
};

struct LifeCurve
{
	int count = 1;
	float t[4] = { 0.0f, 1.0f, 1.0f, 1.0f };
	float v[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	float Eval(float life) const;
};
struct ColorCurve
{
	int count = 1;
	float t[4] = { 0.0f, 1.0f, 1.0f, 1.0f };
	DirectX::XMFLOAT4 v[4] = { { 1, 1, 1, 1 }, { 1, 1, 1, 1 }, { 1, 1, 1, 1 }, { 1, 1, 1, 1 } };
	DirectX::XMFLOAT4 Eval(float life) const;
};

struct SheetRegion
{
	float u0 = 0, v0 = 0, du = 1, dv = 1;
	int cols = 1, frames = 1;
	bool loop = false;
};

struct ParticleLook
{
	enum class Quad { Billboard, Velocity, Axis, Plane };
	enum class Clock { World, Real };
	int sheet = -1;
	Quad quad = Quad::Billboard;
	Clock clock = Clock::World;
	float additive = 1.0f;
	float emissive = 1.0f;
	float softDistance = 0.0f;
	float nearFade = 0.5f;
	float aspect = 1.0f;
	float velocityStretch = 0.0f;
	float pivot = 0.0f;
	float cameraOffset = 0.0f;
	float fps = 0.0f;
	bool frameBlend = true;
	bool randomStartFrame = false;
	bool keepColor = true;
	LifeCurve size;
	LifeCurve alpha;
	ColorCurve color;
};

struct ParticleSpawn
{
	int look = 0;
	DirectX::XMFLOAT3 position{}, velocity{};
	DirectX::XMFLOAT3 axis{ 0, 1, 0 };
	float size = 0.5f;
	float life = 0.5f;
	float rotation = 0.0f, spin = 0.0f;
	float gravityScale = 0.0f, drag = 0.0f;
	DirectX::XMFLOAT4 tint{ 1, 1, 1, 1 };
	float startFrame = 0.0f;
};

struct ParticleDepthInputs
{
	ID3D11DepthStencilView* readOnlyDepth = nullptr;
	ID3D11ShaderResourceView* depth = nullptr;
	float nearZ = 0.1f, farZ = 1000.0f;
};

class ParticleSystem
{
public:
	bool Init(ID3D11Device* device, const wchar_t* shaderDir);
	bool LoadAtlas(ID3D11Device* device, const std::string& pngPath);
	void Emit(const SparkBurst& burst, std::mt19937* rng = nullptr);
	void EmitRing(const SparkBurst& burst, float alongAxis = 0.0f);
	void Spawn(const ParticleSpawn& spawn);
	void Update(float gameDeltaTime, float realDeltaTime);
	void Draw(ID3D11DeviceContext* context, const DirectX::XMFLOAT3& cameraPos, const ParticleDepthInputs& depth = {});
	void Clear() { m_particles.clear(); }

	int AddLook(const ParticleLook& look) { m_looks.push_back(look); return (int)m_looks.size() - 1; }
	void ResetLooks();
	int AddSheet(const SheetRegion& sheet) { m_sheets.push_back(sheet); return (int)m_sheets.size() - 1; }
	void ResetSheets() { m_sheets.clear(); }
	size_t LiveCount() const { return m_particles.size(); }
	int Evicted() const { return m_evicted; }
	int Refused() const { return m_refused; }

	float gravity = -9.8f;
	float drag = 3.0f;
	float emissive = 6.0f;

	static constexpr int kMaxParticles = 2048;
	static constexpr int kDefaultBigBudget = 128;
	static constexpr float kDefaultBigSize = 0.5f;
	int bigBudget = kDefaultBigBudget;
	float bigSize = kDefaultBigSize;

private:
	struct Particle
	{
		DirectX::XMFLOAT3 position;
		DirectX::XMFLOAT3 velocity;
		float life, maxLife;
		float length, width;
		DirectX::XMFLOAT4 color;
		float drag;
		float gravityScale;
		int look = 0;
		DirectX::XMFLOAT3 axis{ 0, 1, 0 };
		float size = 0.0f, rotation = 0.0f, spin = 0.0f, startFrame = 0.0f;
		uint32_t serial = 0;
	};
	struct Vertex
	{
		DirectX::XMFLOAT3 position;
		DirectX::XMFLOAT2 uvA;
		DirectX::XMFLOAT2 uvB;
		DirectX::XMFLOAT4 color;
		DirectX::XMFLOAT4 params;
	};
	struct ParticleConstants
	{
		float nearZ, farZ, softOn, pad;
	};
	static constexpr float kMinCameraGap = 0.3f;
	bool Push(Particle p);
	void EnforceBigBudget();
	float CurrentSize(const Particle& p) const;
	void BuildQuad(const Particle& p, DirectX::FXMVECTOR cam);

	std::vector<Particle> m_particles;
	std::vector<Vertex> m_vertices;
	std::vector<uint32_t> m_order;
	std::vector<float> m_sortKey;
	std::vector<uint32_t> m_big;
	std::vector<ParticleLook> m_looks;
	std::vector<SheetRegion> m_sheets;
	std::mt19937 m_rng{ 1234 };
	uint32_t m_serial = 0;
	int m_evicted = 0, m_refused = 0;

	Microsoft::WRL::ComPtr<ID3D11VertexShader> m_VS;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> m_PS, m_PSms;
	Microsoft::WRL::ComPtr<ID3D11InputLayout> m_layout;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_vertexBuffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_constants;
	Microsoft::WRL::ComPtr<ID3D11BlendState> m_premultipliedBlend;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthReadOnly;
	Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_noCull;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> m_atlasSampler;
	Texture m_atlasTexture;
	bool m_hasAtlas = false;
};
