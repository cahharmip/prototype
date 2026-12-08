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
	const std::vector<ModeDecl>& Decls() const { return m_decls; }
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

class ActorRuntime
{
public:
	ActorRuntime() = default;
	ActorRuntime(const ActorRuntime&) = delete;
	ActorRuntime& operator=(const ActorRuntime&) = delete;

	std::string id;
	std::string name;
	std::string file;

	std::vector<EffectDef> effectDefs;
	std::vector<SignalDecl> signalDecls;
	ActorStats stats;
	EffectSet effects;
	SignalBoard signals;
	InputActionSet input;
	BehaviorDef behaviorDef;
	Behavior behavior;
	std::vector<HitRule> hitRules;
	std::vector<RequireTag> staggerConditions;
	std::vector<DamageReaction> damageReactions;
	std::vector<RequireTag> counterBoxConditions;
	ModeSet modes;

	GameObject* body = nullptr;
	SignalBoard* directorInbox = nullptr;
	std::function<void(ActorRuntime&)> beforeBehavior;
	std::function<void(ActorRuntime&)> controller;
	std::function<float(float)> bodyTime;

	void Wire()
	{
		effects.SetDefs(&effectDefs);
		stats.SetEffects(&effects);
		behavior.Bind(this, &behaviorDef);
	}
	struct HitClass
	{
		std::string hitType;
		bool staggerable = true;
	};
	HitClass ClassifyHit(const IncomingHit& hit)
	{
		behavior.SetIncomingHit(&hit);
		HitClass result;
		for (const HitRule& rule : hitRules)
		{
			if (!behavior.AllTrue(rule.when)) continue;
			result.hitType = rule.hitType;
			break;
		}
		result.staggerable = behavior.AllTrue(staggerConditions);
		behavior.SetIncomingHit(nullptr);
		return result;
	}

	int FindSignalDecl(const std::string& signalId) const
	{
		for (size_t i = 0; i < signalDecls.size(); ++i) if (signalDecls[i].id == signalId) return (int)i;
		return -1;
	}

	void Tick(const InputManager* inputSource, bool ownerFrozen, const ClockSteps& steps, float deltaTime)
	{
		if (bodyTime) deltaTime = bodyTime(deltaTime);
		if (controller) controller(*this);
		else if (behaviorDef.isReadInput && inputSource != nullptr) input.Read(*inputSource);
		else input.ClearThisTick();
		if (beforeBehavior) beforeBehavior(*this);
		input.TickBuffer(ownerFrozen);
		m_stacksBefore.resize(effectDefs.size());
		for (size_t i = 0; i < effectDefs.size(); ++i) m_stacksBefore[i] = effects.Stacks((int)i);
		signals.BeginTick();
		behavior.Tick(deltaTime);
		signals.EndTick(steps);
		effects.Tick(steps);
		AnnounceEffectChanges(m_stacksBefore);
	}

private:
	void AnnounceEffectChanges(const std::vector<int>& stacksBefore)
	{
		if (directorInbox == nullptr) return;
		for (size_t i = 0; i < effectDefs.size(); ++i)
		{
			const int now = effects.Stacks((int)i);
			if (effectDefs[i].announce.empty() || now == stacksBefore[i]) continue;
			const int decl = FindSignalDecl(effectDefs[i].announce);
			if (decl >= 0) directorInbox->Post(signalDecls[decl].Make({ body, nullptr, {}, (float)now }));
		}
	}
	std::vector<int> m_stacksBefore;
};
