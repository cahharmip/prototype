#pragma once
#include "../pch.h"
#include <vector>
#include <random>
#include <string>
#include "Texture.h"

// One burst of sparks (the counter-hit flash, a normal hit). The original streak particle: still works exactly as
// before (built-in particle type 0), the textured effects (VfxLibrary) sit beside it.
struct SparkBurst
{
	DirectX::XMFLOAT3 position{};               // where the hit happened
	DirectX::XMFLOAT3 direction{ 0, 1, 0 };     // main direction the sparks fly (attacker -> victim, tilted up)
	int count = 10;
	float spread = 0.4f;                        // 0 = a thin jet along direction, 1+ = almost every direction
	float speedMin = 2.0f, speedMax = 7.0f;    // world units per second
	float lifeMin = 0.25f, lifeMax = 0.5f;      // seconds of GAME time
	float length = 4.0f;                       // streak length at full speed
	float width = 0.03f;
	DirectX::XMFLOAT4 color{ 1.0f, 0.85f, 0.4f, 1.0f }; // TUNE: yellow-white (swap for the purple theme later)
	float drag = -1.0f;                         // 1/s; < 0 = the system's drag
	float gravityScale = 1.0f;                  // 0 = air (wind), 1 = falls like a spark
};

// VFX: a value over a particle's life (0..1), up to 4 keys, linear between them (Niagara / Unity "over life" curves)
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

// A flipbook (パラパラ / sub-UV) region of the atlas: cols x rows cells, `frames` used
struct SheetRegion
{
	float u0 = 0, v0 = 0, du = 1, dv = 1; // the first cell's corner and ONE cell's size, in UV
	int cols = 1, frames = 1;
	bool loop = false;
};

// How a particle LOOKS (Niagara "renderer" + "over life" modules): what the emitters of an effect point at.
struct ParticleLook
{
	enum class Quad { Billboard, Velocity, Axis, Plane }; // camera-facing / stretched along its velocity /
	                                                       // long side locked to an axis (wind, fire) / flat (rings, ground dust)
	enum class Clock { World, Real };                      // world: slows with the slow-mo; real: snaps even at 0.1x (flashes)
	int sheet = -1;              // atlas region index; -1 = the procedural streak (no texture)
	Quad quad = Quad::Billboard;
	Clock clock = Clock::World;
	float additive = 1.0f;       // 1 = adds light (fire, flash), 0 = covers what's behind (dust, smoke): ONE blend state
	float emissive = 1.0f;       // HDR brightness (x the colour); > 1 blooms
	float softDistance = 0.0f;   // m: fades where it meets the scene (soft particles); 0 = off
	float nearFade = 0.5f;       // m: fades out this close to the camera (no full-screen smoke wall)
	float aspect = 1.0f;         // length / width (Axis quads, Velocity textured)
	// s: a Velocity quad also grows this much of its own speed longer, backwards from its head (motion stretch):
	// long while it flies fast, short as drag slows it. 0 = the fixed aspect only
	float velocityStretch = 0.0f;
	// -1..1: which point along an Axis / Velocity quad's long side sits on the particle (-1 = its back end, 0 = the
	// middle). A plume whose root is drawn at its back end keeps that root on the particle however its size grows
	float pivot = 0.0f;
	// m: drawn this much nearer the camera, on the same screen spot at the same screen size (Niagara's "camera
	// offset"): a hit effect whose spot is behind a body (the attacker's back, seen over the shoulder) still shows.
	// It only moves the depth it is tested at. 0 = drawn where it is
	float cameraOffset = 0.0f;
	float fps = 0.0f;            // flipbook frames per second; 0 = the whole sheet over the particle's life
	bool frameBlend = true;      // cross-fade between flipbook frames (no stutter at 0.1x)
	bool randomStartFrame = false;
	bool keepColor = true;       // ignore the slow-mo desaturation (a payoff stays in colour on the grey world)
	LifeCurve size;              // x the start size
	LifeCurve alpha;
	ColorCurve color;            // colours are picked like sRGB swatches (linearised on the CPU)
};

// One particle to spawn (VfxLibrary fills these from an effect's emitters)
struct ParticleSpawn
{
	int look = 0;
	DirectX::XMFLOAT3 position{}, velocity{};
	DirectX::XMFLOAT3 axis{ 0, 1, 0 }; // Axis: its long side; Plane: its normal
	float size = 0.5f;                 // m (the quad's full width)
	float life = 0.5f;                 // s on its clock
	float rotation = 0.0f, spin = 0.0f; // degrees, degrees / s (Billboard, Plane)
	float gravityScale = 0.0f, drag = 0.0f;
	DirectX::XMFLOAT4 tint{ 1, 1, 1, 1 };
	float startFrame = 0.0f;           // 0..1: where in the sheet a randomFrame look starts (x its frame count)
};

// What the particles read from the scene this frame (handed in at Draw, never kept: a resize re-creates them)
struct ParticleDepthInputs
{
	ID3D11DepthStencilView* readOnlyDepth = nullptr; // the scene depth, bound read-only so the shader may sample it
	ID3D11ShaderResourceView* depth = nullptr;       // the same depth as a texture (MSAA or not, detected)
	float nearZ = 0.1f, farZ = 1000.0f;
};

// CPU particle system: spark streaks + textured flipbook particles, ONE dynamic vertex buffer, ONE draw call.
// Premultiplied alpha (乗算済みアルファ): blend ONE / INV_SRC_ALPHA, the shader writes alpha x (1 - additive), so
// light-adding fire and covering dust share one blend state and one back-to-front sort.
class ParticleSystem
{
public:
	bool Init(ID3D11Device* device, const wchar_t* shaderDir);
	bool LoadAtlas(ID3D11Device* device, const std::string& pngPath); // the textured particles' sheets (linear data)
	void Emit(const SparkBurst& burst, std::mt19937* rng = nullptr); // rng: a caller's own stream (embers), else the system's
	// A ring: `count` streaks spread evenly round the circle across `burst.direction` (its axis), flying outward,
	// plus `alongAxis` x speed along the axis (a ring that is also blown forward). A pressure / shock ring.
	void EmitRing(const SparkBurst& burst, float alongAxis = 0.0f);
	void Spawn(const ParticleSpawn& spawn);
	void Update(float gameDeltaTime, float realDeltaTime); // each particle on its look's clock
	void Draw(ID3D11DeviceContext* context, const DirectX::XMFLOAT3& cameraPos, const ParticleDepthInputs& depth = {});
	void Clear() { m_particles.clear(); }

	// looks: 0 is the built-in streak; the VFX library registers the rest (cleared + re-registered on hot reload)
	int AddLook(const ParticleLook& look) { m_looks.push_back(look); return (int)m_looks.size() - 1; }
	void ResetLooks();     // back to only the streak; live particles of other looks are removed with them
	int AddSheet(const SheetRegion& sheet) { m_sheets.push_back(sheet); return (int)m_sheets.size() - 1; }
	void ResetSheets() { m_sheets.clear(); }
	size_t LiveCount() const { return m_particles.size(); }
	int Evicted() const { return m_evicted; } // big quads removed early by the budget (fill rate)
	int Refused() const { return m_refused; } // spawns refused: the buffer was full

	float gravity = -9.8f; // TUNE
	float drag = 3.0f;     // TUNE: how fast sparks lose speed (1/s)
	float emissive = 6.0f; // TUNE R03: sparks are light, brighter than any lit surface (HDR), so they bloom

	static constexpr int kMaxParticles = 2048;   // VFX: was 512 (embers held ~90 of them; a finisher was cut). The vertex buffer's size
	// big quads cost fill rate (overdraw on the MSAA HDR target), not CPU: once per frame the OLDEST big ones past the
	// budget go (the newest hit reads). Data: Game/Assets/Vfx/vfx_settings.json
	static constexpr int kDefaultBigBudget = 128;
	static constexpr float kDefaultBigSize = 0.5f;
	int bigBudget = kDefaultBigBudget;
	float bigSize = kDefaultBigSize;  // m: a quad at least this wide NOW (size over life included) counts as big

private:
	struct Particle
	{
		DirectX::XMFLOAT3 position;
		DirectX::XMFLOAT3 velocity;
		float life, maxLife;     // life counts down
		float length, width;     // streak (look 0)
		DirectX::XMFLOAT4 color; // streak colour / textured tint
		float drag;              // < 0 = the system's
		float gravityScale;
		int look = 0;
		DirectX::XMFLOAT3 axis{ 0, 1, 0 };
		float size = 0.0f, rotation = 0.0f, spin = 0.0f, startFrame = 0.0f;
		uint32_t serial = 0;     // spawn order: a stable sort key (no flicker between equals) and "oldest" for eviction
	};
	struct Vertex
	{
		DirectX::XMFLOAT3 position;
		DirectX::XMFLOAT2 uvA;    // streak: (across, along); textured: this flipbook frame
		DirectX::XMFLOAT2 uvB;    // textured: the next frame
		DirectX::XMFLOAT4 color;  // linear HDR colour, alpha
		DirectX::XMFLOAT4 params; // x frame blend, y additive, z 1 / soft distance (0 off), w kind (0 streak / 1 textured, +2 keep colour)
	};
	struct ParticleConstants
	{
		float nearZ, farZ, softOn, pad;
	};
	static constexpr float kMinCameraGap = 0.3f; // m: a camera-offset quad stops this far from the eye (past the near plane)
	bool Push(Particle p);   // false when the buffer is full
	void EnforceBigBudget(); // once per frame (Update), not per spawn: a storm of hits stays O(n)
	float CurrentSize(const Particle& p) const;
	void BuildQuad(const Particle& p, DirectX::FXMVECTOR cam);

	std::vector<Particle> m_particles;
	std::vector<Vertex> m_vertices;
	std::vector<uint32_t> m_order;
	std::vector<float> m_sortKey;   // reused every frame (no allocation per draw)
	std::vector<uint32_t> m_big;
	std::vector<ParticleLook> m_looks;
	std::vector<SheetRegion> m_sheets;
	std::mt19937 m_rng{ 1234 };
	uint32_t m_serial = 0;
	int m_evicted = 0, m_refused = 0;

	Microsoft::WRL::ComPtr<ID3D11VertexShader> m_VS;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> m_PS, m_PSms; // the scene depth is MSAA or not: one pixel shader for each
	Microsoft::WRL::ComPtr<ID3D11InputLayout> m_layout;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_vertexBuffer;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_constants;
	Microsoft::WRL::ComPtr<ID3D11BlendState> m_premultipliedBlend;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthReadOnly;
	Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_noCull;
	Microsoft::WRL::ComPtr<ID3D11SamplerState> m_atlasSampler; // clamp, trilinear, mips 0..3 only (no bleed between cells)
	Texture m_atlasTexture; // the flipbook sheets (Tools/gen_vfx_atlas.py)
	bool m_hasAtlas = false;
};
