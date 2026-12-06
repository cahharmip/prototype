#pragma once
#include "ActorStats.h"
#include "Behavior.h"
#include "Effects.h"
#include "Event.h"
#include "InputActions.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class GameObject;
class InputManager;

// A tester mode (D-43 resolved: "a mode that can switch so I can let other people test"): one switch of the actor
// file, e.g. Rush gain = Auto-gain | Store button. Rows read it ({ "mode": "rushGain", "is": "store" }), so both
// variants are rows of ONE live behavior. It is not gameplay state: nothing in play writes it. Only the F1 panel
// (mid-fight) and the headless flag (at start) choose an option.
struct ModeOption
{
	std::string id;   // stable id the rows name ("store")
	std::string name; // what the panel and the on-screen label show ("Store button")
};

struct ModeDecl
{
	std::string id;
	std::string name;
	std::vector<ModeOption> options;
	int defaultOption = 0;
	std::string headlessFlag; // e.g. "--rush-mode": a headless run picks the option by id; "" = no flag
	int FindOption(const std::string& optionId) const
	{
		for (size_t i = 0; i < options.size(); ++i) if (options[i].id == optionId) return (int)i;
		return -1;
	}
};

class ModeSet
{
public:
	bool Declare(const ModeDecl& decl) // false = the id is already declared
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
	// a switch mid-fight changes only what the rows read from the next behavior tick on: effects already gained
	// (Rush stacks) and events already posted stay as they are
	void Choose(int mode, int option)
	{
		if (mode >= 0 && mode < (int)m_decls.size() && option >= 0 && option < (int)m_decls[mode].options.size()) m_choice[mode] = option;
	}

private:
	std::vector<ModeDecl> m_decls;
	std::vector<int> m_choice; // per mode: the chosen option's index
};

// One "hitRules" row of the actor file: when its rows hold, a hit that reaches the body is this type instead of
// Normal (a dodge window -> PerfectDodge, armor -> Absorbed). The body asks; the rows read the current state.
struct HitRule
{
	std::vector<RequireTag> when;
	std::string hitType;
};

// One "verdictReactions" entry of the actor file: what the body does when this verdict event (the Status resolver's, on
// last tick's hits) is on its board and the rows hold. Every entry that holds runs, in file order.
struct VerdictReaction
{
	std::string event;                 // the verdict event (Countered, StaggerBroke, Flinched ...)
	std::vector<RequireTag> when;      // the actor's state rows (none = always)
	std::string reaction;              // the body reaction it starts (flinch, hurt, countered); "" = none
	bool counterHold = false;          // "hold": "counter" = the body's counter hold (HitHolds)
	int post = -1;                     // an event of its own it posts for its behavior's rows (index into eventDecls)
	std::string replay;                // a timeline it plays again from the start, when replayWhen holds; "" = none
	std::vector<RequireTag> replayWhen;
};

// One actor (アクター): everything its file declares, in the three homes Q-01 allows
//   attributes (hp ...)   + the effects on them
//   behavior state data   (instance params, inside Behavior)
//   Task tuning           (inside each state's Task)
// plus its event board and input actions. Loaded by ActorFile; S2b gives it a body (model, colliders).
// Not copyable or movable: its parts point at each other (effects -> defs, behavior -> actor), so it lives in a
// unique_ptr from the moment the loader makes it.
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
	std::vector<EventDecl> eventDecls;
	ActorStats stats;
	EffectSet effects;
	EventBoard events;
	InputActionSet input;
	BehaviorDef behaviorDef;
	Behavior behavior;
	std::vector<HitRule> hitRules;
	std::vector<RequireTag> staggerWhen; // a hit adds stagger only while every row holds (empty = always)
	std::vector<VerdictReaction> verdictReactions;
	std::vector<RequireTag> counterBoxWhen; // its "counter" boxes are on while every row holds (none = never on)
	// tester switches (see ModeDecl); rows read them, play never writes them. Per actor because the actor's own file
	// declares the switch next to the rows that read it (where a mode lives is an open Director question, S3)
	ModeSet modes;

	GameObject* body = nullptr;          // S2b: the GameObject that carries the model, colliders, timelines
	EventBoard* directorInbox = nullptr; // Post(event, to: director) goes here
	// the body's own step each tick, after the input is read and before the buffer and the behavior run: what the
	// body does whatever the state (the lock-on toggle, a script overriding the brain). Null = none.
	std::function<void(ActorRuntime&)> beforeBehavior;
	// what decides what it presses each tick (the Pawn / Controller split): set = it presses its input actions (the
	// enemy's AI); null = the pad (the InputManager) when its behavior reads input
	std::function<void(ActorRuntime&)> controller;

	// after the loader filled the parts: point them at each other
	void Wire()
	{
		effects.SetDefs(&effectDefs);
		stats.SetEffects(&effects);
		behavior.Bind(this, &behaviorDef);
	}
	// how this actor's body classifies a hit that reaches it, the same for every actor: the first "hitRules"
	// entry whose rows hold names its type ("" = none: Normal), and the "staggerWhen" rows say whether it adds stagger.
	// The "hit" rows see `hit` during this call only.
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
		result.staggerable = behavior.AllTrue(staggerWhen);
		behavior.SetIncomingHit(nullptr);
		return result;
	}

	int FindEventDecl(const std::string& eventId) const
	{
		for (size_t i = 0; i < eventDecls.size(); ++i) if (eventDecls[i].id == eventId) return (int)i;
		return -1;
	}

	// D-02's first two steps for this actor: input -> behavior. `input` null = no brain this tick (a script, a
	// cut-scene); ownerFrozen = its timeline is in hit stop (the buffer waits); deltaTime in seconds on its clock.
	void Tick(const InputManager* inputSource, bool ownerFrozen, const ClockSteps& steps, float deltaTime)
	{
		if (controller) controller(*this);
		else if (behaviorDef.isReadInput && inputSource != nullptr) input.Read(*inputSource);
		else input.ClearThisTick();
		if (beforeBehavior) beforeBehavior(*this);
		input.TickBuffer(ownerFrozen);
		m_stacksBefore.resize(effectDefs.size()); // kept between ticks: no allocation per tick
		for (size_t i = 0; i < effectDefs.size(); ++i) m_stacksBefore[i] = effects.Stacks((int)i);
		events.BeginTick();
		behavior.Tick(deltaTime);
		events.EndTick(steps);
		effects.Tick(steps);
		AnnounceEffectChanges(m_stacksBefore);
	}

private:
	// every effect with "announce" whose stacks changed this tick (a row added / removed it, or it ran out)
	void AnnounceEffectChanges(const std::vector<int>& stacksBefore)
	{
		if (directorInbox == nullptr) return;
		for (size_t i = 0; i < effectDefs.size(); ++i)
		{
			const int now = effects.Stacks((int)i);
			if (effectDefs[i].announce.empty() || now == stacksBefore[i]) continue;
			const int decl = FindEventDecl(effectDefs[i].announce);
			if (decl >= 0) directorInbox->Post(eventDecls[decl].Make({ body, nullptr, {}, (float)now }));
		}
	}
	std::vector<int> m_stacksBefore; // each effect's stacks at the start of this tick (AnnounceEffectChanges)
};
