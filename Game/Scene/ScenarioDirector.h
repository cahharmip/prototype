#pragma once
#include "../../Engine/Component/HitData.h"
#include "../Actor/Runtime/Signal.h"
#include "HitVfxTuning.h"
#include "HitSparks.h"
#include "ScreenFx.h"
#include "SlowWindow.h"
#include "StatusResolver.h"
#include <string>
#include <utility>
#include <vector>

class BodyAura;
class CutscenePlayer;
class MainCamera;
class ParticleSystem;
class VfxLibrary;

class ScenarioDirector
{
public:
	bool Load(const std::string& path);
	bool Save(const std::string& path) const;
	void SetCamera(MainCamera* camera) { m_camera = camera; }
	void SetParticles(ParticleSystem* particles) { m_sparks.SetParticles(particles); }
	void SetVfx(VfxLibrary* vfx, const HitVfxTuning* tuning) { m_vfx = vfx; m_tune = tuning; }
	void SetScreenFx(ScreenFx* screen) { m_screen = screen; }
	void SetAura(BodyAura* aura) { m_aura = aura; }
	void SetCutscenes(CutscenePlayer* cutscenes) { m_cutscenes = cutscenes; }
	void SetEventNames(std::vector<std::pair<std::string, std::string>> names) { m_signalNames = std::move(names); }
	void SetRefusedSources(std::vector<std::string> sources) { m_refusedSources = std::move(sources); }

	SignalBoard& GetInbox() { return m_inbox; }
	void Resolve(const std::vector<HitResult>& hits, const std::vector<DamageEvent>& damageEvents);
	void Update(float realDeltaTime);
	void Reset();
	void DrawTuningUI();
	std::vector<std::string> GetMissingScreenProfiles() const;

private:
	struct DirectorAction
	{
		std::string name;
		std::vector<std::pair<std::string, float>> numbers;
		std::vector<std::pair<std::string, std::string>> texts;
		float Num(const char* key) const;
		const std::string& Text(const char* key) const;
	};
	struct Cue
	{
		std::string id, name;
		HitType hitType = HitType::None;
		std::string attackTag;
		std::string victimState;
		std::string victimActor;
		std::vector<std::string> victimEffects;
		std::string damage;
		std::string signal;
		std::string signalName;
		bool hasValue = false;
		float value = 0.0f;
		std::vector<DirectorAction> actions;
		bool also = false;
	};
	struct Context
	{
		GameObject* attacker = nullptr;
		GameObject* victim = nullptr;
		const Signal* signal = nullptr;
		int hitStopFrames = 0;
		DirectX::XMFLOAT3 hitDirection{};
		bool hasSlowWindow = false;
		SlowWindow slowWindow;
	};

	bool Matches(const Cue& cue, const HitResult& hit, const DamageEvent* damage) const;
	void PlayHitCues(const std::vector<HitResult>& hits, const std::vector<DamageEvent>& damageEvents);
	void PlaySignalCues();
	void UpdateCounter(float realDeltaTime);
	void UpdateDodge(float realDeltaTime);
	void UpdateWorldSlow();
	void Play(const Cue& cue, Context& ctx);
	void PlayAction(const DirectorAction& action, Context& ctx);
	DirectX::XMFLOAT3 ContactPoint(GameObject* attacker, GameObject* victim) const;
	bool HasWeightEffect(const std::string& effect) const;
	DirectX::XMFLOAT3 SplashDirection(DirectX::XMFLOAT3 flat, const GameObject* attacker, float swingDegrees, float liftDegrees) const;
	DirectX::XMFLOAT3 TowardScreenPlane(DirectX::XMFLOAT3 dir, float amount) const;
	static constexpr float kSplashSwingMaxDeg = 80.0f;
	static constexpr float kSplashLiftMaxDeg = 80.0f;
	static constexpr float kScreenPlaneMinSq = 0.01f;

	void RequestTimeScale(float scale, const std::vector<const void*>& offCurve = {});
	void RequestHitStop(GameObject* who, int frames);

	void StartCounter(Context& ctx, const DirectorAction& action);
	void StartPerfectDodge(Context& ctx);
	float ScaleFor(const SlowWindow& window, float t) const;

	struct Slow { float scale = 1.0f; float seconds = 0.0f; float releaseSeconds = 0.0f; };
	struct Contact { float along = 0.0f; float height = 0.0f; };
	struct CounterRun
	{
		bool active = false;
		float time = 0.0f;
		float impactSeconds = 0.0f;
		GameObject* attacker = nullptr;
		GameObject* victim = nullptr;
		DirectX::XMFLOAT3 knockbackDir{};
		float knockbackDistance = 0.0f;
		float knockbackSeconds = 0.0f;
		bool knockbackTold = false;
		SlowWindow window;
	};
	struct DodgeRun { bool active = false; float time = 0.0f; SlowWindow window; };
	struct WorldSlow { bool active = false; float scale = 1.0f; const void* keep = nullptr; };

	bool m_loaded = false;
	std::vector<Cue> m_cues;
	Slow m_slow;
	Contact m_contact;
	CounterRun m_counter;
	DodgeRun m_dodge;
	WorldSlow m_worldSlow;
	SignalBoard m_inbox;
	MainCamera* m_camera = nullptr;
	HitSparks m_sparks;
	VfxLibrary* m_vfx = nullptr;
	const HitVfxTuning* m_tune = nullptr;
	ScreenFx* m_screen = nullptr;
	BodyAura* m_aura = nullptr;
	CutscenePlayer* m_cutscenes = nullptr;
	std::vector<std::pair<std::string, std::string>> m_signalNames;
	std::vector<std::string> m_refusedSources;
	std::string m_path;
	std::string m_fileStatus;
};
