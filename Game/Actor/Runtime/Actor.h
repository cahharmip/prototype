#pragma once
#include "ActorStats.h"
#include "Behavior.h"
#include "Effects.h"
#include "Signal.h"
#include "InputActions.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class EnemyAIController;
class GameObject;
class InputManager;

struct ModeOption
{
	std::string id;
	std::string name;
};

struct ModeDecl
{
	std::string id;
	std::string name;
	std::vector<ModeOption> options;
	int defaultOption = 0;
	std::string headlessFlag;
	int FindOption(const std::string& optionId) const
	{
		for (size_t i = 0; i < options.size(); ++i) if (options[i].id == optionId) return (int)i;
		return -1;
	}
};

class ModeSet
{
public:
	bool Declare(const ModeDecl& decl)
	{
		if (Find(decl.id) >= 0) return false;
		m_decls.push_back(decl);
		m_choice.push_back(decl.defaultOption);
		return true;
	}
	int Find(const std::string& id) const
	{
		for (size_t i = 0; i < m_decls.size(); ++i) if (m_decls[i].id == id) return (int)i;
		return -1;
	}
	const std::vector<ModeDecl>& GetDecls() const { return m_decls; }
	int Choice(int mode) const { return m_choice[mode]; }
	const ModeOption& Chosen(int mode) const { return m_decls[mode].options[m_choice[mode]]; }
	void Choose(int mode, int option)
	{
		if (mode >= 0 && mode < (int)m_decls.size() && option >= 0 && option < (int)m_decls[mode].options.size()) m_choice[mode] = option;
	}

private:
	std::vector<ModeDecl> m_decls;
	std::vector<int> m_choice;
};

struct HitRule
{
	std::vector<RequireTag> when;
	std::string hitType;
};

struct DamageReaction
{
	std::string signal;
	std::vector<RequireTag> when;
	std::string reaction;
	bool counterFreeze = false;
	int post = -1;
	std::string replay;
	std::vector<RequireTag> replayConditions;
};

class Actor
{
public:
	Actor();
	~Actor();
	Actor(const Actor&) = delete;
	Actor& operator=(const Actor&) = delete;

	struct HitClass
	{
		std::string hitType;
		bool staggerable = true;
	};
	struct FileLoader;

	struct BodyHooks
	{
		std::function<void(Actor&)> beforeBehavior;
		std::function<float(float)> bodyTime;
	};

	const std::string& GetId() const { return m_id; }
	const std::string& GetName() const { return m_name; }
	const std::string& GetFile() const { return m_file; }

	ActorStats& GetStats() { return m_stats; }
	const ActorStats& GetStats() const { return m_stats; }
	static constexpr const char* kHpStat = "hp";
	bool IsDead() const { return m_stats.ValueOr(kHpStat, 1.0f) <= 0.0f; }

	int GetPhasesLeft() const { return m_phaseCount > m_phase ? m_phaseCount - m_phase : 0; }
	bool AtPhaseLine() const { return IsDead() && GetPhasesLeft() > 0; }
	void StartNextPhase();
	const EffectSet& GetEffects() const { return m_effects; }
	InputActionSet& GetInput() { return m_input; }
	const InputActionSet& GetInput() const { return m_input; }
	const ModeSet& GetModes() const { return m_modes; }
	void ChooseMode(int mode, int option) { m_modes.Choose(mode, option); }

	const SignalBoard& GetSignals() const { return m_signals; }
	const SignalBoard& OpenSignals()
	{
		m_signals.BeginTick();
		return m_signals;
	}
	int FindSignalDecl(const std::string& signalId) const
	{
		for (size_t i = 0; i < m_signalDecls.size(); ++i) if (m_signalDecls[i].id == signalId) return (int)i;
		return -1;
	}
	Signal MakeSignal(int decl, const SignalPayload& payload = {}) const { return m_signalDecls[decl].Make(payload); }
	void Post(const Signal& signal) { m_signals.Post(signal); }
	void PostToDirector(const Signal& signal) { if (m_directorInbox != nullptr) m_directorInbox->Post(signal); }

	const StateDef* GetCurrentState() const { return m_behavior.GetCurrent(); }
	const StateDef* GetPreviousState() const { return m_behavior.GetPrevious(); }
	bool CurrentParamOn(const std::string& paramId) const { return m_behavior.CurrentParamOn(paramId); }
	bool RowsHold(const std::vector<RequireTag>& rows) const { return m_behavior.AllTrue(rows); }
	void StartBehavior() { m_behavior.Start(); }
	void BindTasks(std::vector<std::string>& problems) { m_behavior.BindTasks(problems); }
	void TraceBehavior(std::string* sink)
	{
		m_behavior.SetTrace(true);
		m_behavior.SetTraceSink(sink);
	}

	HitClass ClassifyHit(const IncomingHit& hit)
	{
		m_behavior.SetIncomingHit(&hit);
		HitClass result;
		for (const HitRule& rule : m_hitRules)
		{
			if (!m_behavior.AllTrue(rule.when)) continue;
			result.hitType = rule.hitType;
			break;
		}
		result.staggerable = m_behavior.AllTrue(m_staggerConditions);
		m_behavior.SetIncomingHit(nullptr);
		return result;
	}
	bool HasCounterBoxRule() const { return !m_counterBoxConditions.empty(); }
	bool CounterBoxOn() const { return m_behavior.AllTrue(m_counterBoxConditions); }
	const std::vector<DamageReaction>& GetDamageReactionRules() const { return m_damageReactions; }

	GameObject* GetBody() const { return m_body; }
	void AttachBody(GameObject* body, BodyHooks hooks)
	{
		m_body = body;
		m_hooks = std::move(hooks);
	}
	void DetachBody()
	{
		m_hooks = {};
		m_controller = nullptr;
	}
	void SetController(std::function<void(Actor&)> controller) { m_controller = std::move(controller); }
	void SetAi(std::unique_ptr<EnemyAIController> ai);
	bool HasAi() const { return m_ai != nullptr; }
	EnemyAIController& GetAi() { return *m_ai; }

	GameObject* GetTarget() const { return m_target; }
	void SetTarget(GameObject* target) { m_target = target; }
	const std::string& GetPendingAttack() const { return m_pendingAttack; }
	void SetPendingAttack(const std::string& name) { m_pendingAttack = name; }
	float GetStrafeSide() const { return m_strafeSide; }
	void SetStrafeSide(float side) { m_strafeSide = side; }
	void SetDirectorInbox(SignalBoard* inbox) { m_directorInbox = inbox; }

	void Tick(const InputManager* inputSource, bool ownerFrozen, const ClockSteps& steps, float deltaTime)
	{
		if (m_hooks.bodyTime) deltaTime = m_hooks.bodyTime(deltaTime);
		if (m_controller) m_controller(*this);
		else if (m_behaviorDef.isReadInput && inputSource != nullptr) m_input.Read(*inputSource);
		else m_input.ClearThisTick();
		if (m_hooks.beforeBehavior) m_hooks.beforeBehavior(*this);
		m_input.TickBuffer(ownerFrozen);
		m_stacksBefore.resize(m_effectDefs.size());
		for (size_t i = 0; i < m_effectDefs.size(); ++i) m_stacksBefore[i] = m_effects.Stacks((int)i);
		m_signals.BeginTick();
		m_behavior.Tick(deltaTime);
		m_signals.EndTick(steps);
		m_effects.Tick(steps);
		AnnounceEffectChanges(m_stacksBefore);
	}

private:
	void Wire()
	{
		m_effects.SetDefs(&m_effectDefs);
		m_stats.SetEffects(&m_effects);
		m_behavior.Bind(this, &m_behaviorDef, &m_signals, &m_effects);
	}
	void AnnounceEffectChanges(const std::vector<int>& stacksBefore)
	{
		if (m_directorInbox == nullptr) return;
		for (size_t i = 0; i < m_effectDefs.size(); ++i)
		{
			const int now = m_effects.Stacks((int)i);
			if (m_effectDefs[i].announce.empty() || now == stacksBefore[i]) continue;
			const int decl = FindSignalDecl(m_effectDefs[i].announce);
			if (decl >= 0) m_directorInbox->Post(m_signalDecls[decl].Make({ m_body, nullptr, {}, (float)now }));
		}
	}

	std::string m_id;
	std::string m_name;
	std::string m_file;

	std::vector<EffectDef> m_effectDefs;
	std::vector<SignalDecl> m_signalDecls;
	ActorStats m_stats;
	EffectSet m_effects;
	SignalBoard m_signals;
	InputActionSet m_input;
	BehaviorDef m_behaviorDef;
	Behavior m_behavior;
	std::vector<HitRule> m_hitRules;
	std::vector<RequireTag> m_staggerConditions;
	std::vector<DamageReaction> m_damageReactions;
	std::vector<RequireTag> m_counterBoxConditions;
	ModeSet m_modes;

	GameObject* m_body = nullptr;
	SignalBoard* m_directorInbox = nullptr;
	BodyHooks m_hooks;
	std::function<void(Actor&)> m_controller;
	std::unique_ptr<EnemyAIController> m_ai;
	GameObject* m_target = nullptr;
	std::string m_pendingAttack = "attack";
	float m_strafeSide = 1.0f;
	int m_phase = 1;
	int m_phaseCount = 1;
	std::vector<int> m_stacksBefore;
};
