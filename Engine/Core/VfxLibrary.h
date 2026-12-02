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

// Where and how an effect plays (filled by the gameplay code at the moment it fires)
struct VfxContext
{
	DirectX::XMFLOAT3 position{};
	DirectX::XMFLOAT3 direction{ 0, 0, 1 }; // the hit / strike direction (attacker -> victim), "dir" in the files
	DirectX::XMFLOAT3 up{ 0, 1, 0 };
	float scale = 1.0f;                     // sizes, offsets and speeds x this (a heavier hit, a smaller landing)
	DirectX::XMFLOAT4 tint{ 1, 1, 1, 1 };   // x every emitter's colour (a blue parry flash from the white one)
	float rateScale = 1.0f;                 // x a looped emitter's rate (a body aura that thickens per level)
	float lifeScale = 1.0f;                 // x every particle's life (a longer trail behind a moving source)
};

// VFX effect assets (エフェクトアセット, like Unreal Niagara systems / Unity VFX graphs, data only): one file per effect,
// Game/Assets/Vfx/<name>.vfx.json = a list of emitters, each = what its particles look like (ParticleLook) + how
// many spawn, where, how fast, when. Gameplay plays an effect by NAME (Play("hit_heavy", ctx)), so a planner can
// change or add effects without code. Hot reload: the files (and the atlas description) are watched; on a change
// everything is re-read and the live textured particles are cleared (they pointed at the old looks).
class VfxLibrary
{
public:
	bool Init(ID3D11Device* device, ParticleSystem* particles, const std::string& folder); // atlas + every *.vfx.json
	void Update(float gameDeltaTime);                   // once per sim tick: delayed emitters, looped ones (world time), the file watch
	void Play(const std::string& name, const VfxContext& ctx);
	// at a body's feet + offsetY, facing its way, at `scale` (a timeline's vfx bar, the Director's vfx.PlayAtSource)
	static VfxContext AtFeet(const GameObject& body, float offsetY, float scale);
	int PlayLooped(const std::string& name, const VfxContext& ctx); // a handle; runs until Stop (fire, a torch)
	void Stop(int handle);
	// a looped effect's context from now on (its source moved: an aura on a body); live particles stay where they are
	void SetLoopContext(int handle, const VfxContext& ctx);
	void StopAll();                                     // scene reset: no delayed / looped spawns survive it
	bool Has(const std::string& name) const { return m_effects.count(name) != 0; }
	void Reseed(uint32_t seed) { m_rng.seed(seed); }    // per run, like the sparks: the same seed looks the same
	void DrawDebugUI(const std::function<VfxContext()>& where); // F1: list, play any effect, reload, live count
	bool Reload();

private:
	struct Range { float min = 0.0f, max = 0.0f; };
	struct Emitter
	{
		int look = 0;               // index in the ParticleSystem
		int count = 1;              // per Play
		float rate = 0.0f;          // per second while looped (0 = only the burst)
		int delayFrames = 0;
		Range life{ 0.5f, 0.5f }, size{ 0.5f, 0.5f }, speed{ 0, 0 }, rotation{ 0, 0 }, spin{ 0, 0 };
		enum class Shape { Point, Sphere, Disc, Ring } shape = Shape::Point;
		float radius = 0.0f;
		enum class Velocity { Cone, Radial, None } velocity = Velocity::Cone;
		enum class Basis { Dir, Up } velocityBasis = Basis::Dir, axis = Basis::Dir;
		bool axisAlongVelocity = false;
		float spreadDeg = 0.0f;
		float gravity = 0.0f, drag = 0.0f;
		float offsetAlong = 0.0f, offsetUp = 0.0f; // m from the context position (along dir, along up)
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
	uint64_t m_tick = 0;   // sim ticks: a delay of N frames spawns exactly N ticks after the Play
	bool LoadSettings(const std::string& path);
	static constexpr int kWatchTicks = 30; // ~0.5 s, like the tuning files (F00)
	std::string m_status;
};
