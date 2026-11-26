#pragma once
#include "../pch.h"
#include <vector>
#include <random>

// One burst of sparks (the counter-hit flash, a normal hit).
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

// Small CPU particle system for hit sparks. Same pattern as HitboxDebugRenderer:
// the CPU builds camera-facing streak quads every frame into one dynamic vertex buffer, one draw call.
// Additive blending (sparks add light), depth test on but no depth write (sparks hide behind bodies, not each other).
class ParticleSystem
{
public:
	bool Init(ID3D11Device* device, const wchar_t* shaderDir);
	void Emit(const SparkBurst& burst);
	// A ring: `count` streaks spread evenly round the circle across `burst.direction` (its axis), flying outward,
	// plus `alongAxis` x speed along the axis (a ring that is also blown forward). A pressure / shock ring.
	void EmitRing(const SparkBurst& burst, float alongAxis = 0.0f);
	void Update(float gameDeltaTime); // GAME time: in slow motion the sparks slow down too
	void Draw(ID3D11DeviceContext* context, const DirectX::XMFLOAT3& cameraPos);
	void Clear() { m_particles.clear(); }

	float gravity = -9.8f; // TUNE
	float drag = 3.0f;     // TUNE: how fast sparks lose speed (1/s)
	static inline float emissive = 6.0f; // TUNE R03: sparks are light, brighter than any lit surface (HDR), so they bloom

private:
	struct Particle
	{
		DirectX::XMFLOAT3 position;
		DirectX::XMFLOAT3 velocity;
		float life, maxLife;
		float length, width;
		DirectX::XMFLOAT4 color;
		float drag;          // < 0 = the system's
		float gravityScale;
	};
	struct Vertex
	{
		DirectX::XMFLOAT3 position;
		DirectX::XMFLOAT2 uv; // x: across the streak (0..1), y: tail (0) to head (1)
		DirectX::XMFLOAT4 color;
	};

	static constexpr int kMaxParticles = 512;

	std::vector<Particle> m_particles;
	std::vector<Vertex> m_vertices;
	std::mt19937 m_rng{ 1234 };

	Microsoft::WRL::ComPtr<ID3D11VertexShader> m_VS;
	Microsoft::WRL::ComPtr<ID3D11PixelShader> m_PS;
	Microsoft::WRL::ComPtr<ID3D11InputLayout> m_layout;
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_vertexBuffer;
	Microsoft::WRL::ComPtr<ID3D11BlendState> m_additiveBlend;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthReadOnly;
	Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_noCull;
};
