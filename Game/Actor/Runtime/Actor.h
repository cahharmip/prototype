#pragma once
#include "Attributes.h"
#include "Behavior.h"
#include "Effects.h"
#include "Event.h"
#include "InputActions.h"
#include <memory>
#include <string>
#include <vector>

class GameObject;
class InputManager;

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
	AttributeSet attributes;
	EffectSet effects;
	EventBoard events;
	InputActionSet input;
	BehaviorDef behaviorDef;
	Behavior behavior;

	GameObject* body = nullptr;          // S2b: the GameObject that carries the model, colliders, timelines
	EventBoard* directorInbox = nullptr; // Post(event, to: director) goes here

	// after the loader filled the parts: point them at each other
	void Wire()
	{
		effects.SetDefs(&effectDefs);
		attributes.SetEffects(&effects);
		behavior.Bind(this, &behaviorDef);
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
		if (behaviorDef.isReadInput && inputSource != nullptr) input.Read(*inputSource);
		else input.ClearThisTick();
		input.TickBuffer(ownerFrozen);
		events.BeginTick();
		behavior.Tick(deltaTime);
		events.EndTick(steps);
		effects.Tick(steps);
	}
};
