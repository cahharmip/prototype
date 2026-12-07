#pragma once
#include "../pch.h"
#include "ParticleSystem.h"
#include <filesystem>
#include <functional>
#include <map>
#include <random>
#include <string>
#include <vector>

class GameObject;

struct VfxContext
{
	DirectX::XMFLOAT3 position{};
	DirectX::XMFLOAT3 direction{ 0, 0, 1 };
	DirectX::XMFLOAT3 up{ 0, 1, 0 };
	float scale = 1.0f;
	DirectX::XMFLOAT4 tint{ 1, 1, 1, 1 };
	float rateScale = 1.0f;
	float lifeScale = 1.0f;
};

class VfxLibrary
{
public:
	bool Init(ID3D11Device* device, ParticleSystem* particles, const std::string& folder);
	void Update(float gameDeltaTime);
	void Play(const std::string& name, const VfxContext& ctx);
	static VfxContext AtFeet(const GameObject& body, float offsetY, float scale);
	int PlayLooped(const std::string& name, const VfxContext& ctx);
	void Stop(int handle);
	void SetLoopContext(int handle, const VfxContext& ctx);
	void StopAll();
	bool Has(const std::string& name) const { return m_effects.count(name) != 0; }
	void Reseed(uint32_t seed) { m_rng.seed(seed); }
	void DrawDebugUI(const std::function<VfxContext()>& where);
	bool Reload();

private:
	struct Range { float min = 0.0f, max = 0.0f; };
	struct Emitter
	{
		int look = 0;
		int count = 1;
		float rate = 0.0f;
		int delayFrames = 0;
		Range life{ 0.5f, 0.5f }, size{ 0.5f, 0.5f }, speed{ 0, 0 }, rotation{ 0, 0 }, spin{ 0, 0 };
		enum class Shape { Point, Sphere, Disc, Ring } shape = Shape::Point;
		float radius = 0.0f;
		enum class Velocity { Cone, Radial, None } velocity = Velocity::Cone;
		enum class Basis { Dir, Up } velocityBasis = Basis::Dir, axis = Basis::Dir;
		bool axisAlongVelocity = false;
		float spreadDeg = 0.0f;
		float gravity = 0.0f, drag = 0.0f;
		float offsetAlong = 0.0f, offsetUp = 0.0f;
	};
	struct Effect { std::vector<Emitter> emitters; };
	struct Pending { std::string effect; size_t emitter; VfxContext ctx; uint64_t dueTick; };
	struct Loop { std::string effect; VfxContext ctx; std::vector<float> carry; };

	bool LoadAtlas(const std::string& jsonPath);
	bool LoadEffect(const std::filesystem::path& file);
	void SpawnEmitter(const Emitter& e, const VfxContext& ctx, int count);
	bool FilesChanged();

	ID3D11Device* m_device = nullptr;
	ParticleSystem* m_particles = nullptr;
	std::string m_folder;
	std::map<std::string, int> m_sheetIndex;
	std::map<std::string, Effect> m_effects;
	std::vector<Pending> m_pending;
	std::map<int, Loop> m_loops;
	int m_nextHandle = 1;
	std::mt19937 m_rng{ 4321 };
	std::map<std::string, std::filesystem::file_time_type> m_stamps;
	int m_watchTick = 0;
	uint64_t m_tick = 0;
	bool LoadSettings(const std::string& path);
	static constexpr int kWatchTicks = 30;
	std::string m_status;
};
