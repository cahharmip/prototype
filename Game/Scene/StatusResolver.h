#pragma once
#include "../../Engine/Component/HitData.h"
#include "../Actor/Runtime/ActorStats.h"
#include "../Actor/Runtime/Signal.h"
#include <memory>
#include <string>
#include <vector>

class ActorRuntime;
class EventBus;

struct DamageEvent
{
	GameObject* attacker = nullptr;
	GameObject* victim = nullptr;
	HitType type = HitType::None;
	float damage = 0.0f;
	float hpBefore = 0.0f;
	float hpAfter = 0.0f;
	bool died = false;
	bool phaseEnded = false;
	bool staggerBroke = false;
	bool flinched = false;
};

class StatusResolver
{
public:
	bool Load(const std::string& path);
	bool IsLoaded() const { return m_loaded; }
	void SetEventBus(EventBus* bus) { m_eventBus = bus; }
	bool CheckActors(const std::vector<std::unique_ptr<ActorRuntime>>& actors);
	std::vector<DamageEvent> Resolve(const std::vector<HitResult>& hits);
	void DecayMeters(const std::vector<std::unique_ptr<ActorRuntime>>& actors);
	void RefillHp(GameObject* body) const;
	const std::string& RageStat() const { return m_rage.stat; }
	const std::string& ModeEffectTag() const { return m_rage.modeEffectTag; }

	std::vector<std::string> DamageSignalIds() const;

	static constexpr const char* kDamaged = "Damaged";
	static constexpr const char* kDied = "Died";
	static constexpr const char* kStaggerBroke = "StaggerBroke";
	static constexpr const char* kFlinched = "Flinched";
	static constexpr const char* kCountered = "Countered";
	static constexpr const char* kCounterLanded = "CounterLanded";
	static constexpr const char* kPerfectDodged = "PerfectDodged";
	static constexpr const char* kAbsorbed = "Absorbed";
	static constexpr const char* kHitLanded = "HitLanded";

private:
	struct AttackRow { std::string tag; float damage = 1.0f; float stagger = 1.0f; bool breaksStagger = false; };
	struct HitTypeRow { float damageScale = 1.0f; bool addsStagger = false; };
	const AttackRow* FindAttack(const std::string& tag) const;
	void Post(GameObject* who, const char* signalId, const SignalPayload& payload) const;
	void Write(GameObject* body, ActorStats& attributes, int slot, float value, const StatWriteKey& key) const;

	struct RageRow
	{
		std::string stat = "rage";
		float onLanding[5] = {};
		float onTaken[5] = {};
		float onParry = 0.0f;
		std::string modeEffectTag;
		bool modeBreaksStagger = false;
	};
	bool InMode(GameObject* body) const;
	void GainRage(GameObject* body, float amount, const StatWriteKey& key) const;
	void LogDamage(const DamageEvent& damage) const;

	bool m_loaded = false;
	EventBus* m_eventBus = nullptr;
	RageRow m_rage;
	std::vector<GameObject*> m_draining;
	std::string m_hp = "hp", m_stagger = "stagger", m_staggerMax = "staggerMax";
	std::string m_damageDealt = "damageDealt", m_damageTaken = "damageTaken";
	std::vector<AttackRow> m_attacks;
	HitTypeRow m_hitTypes[5];
	std::vector<SignalDecl> m_damageSignals;
};
