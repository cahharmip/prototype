#pragma once
#include <DirectXMath.h>

class ActorStats;
class EffectSet;
class EventBoard;

// What the resolvers and the Director may ask of a body that can be hit (D-02). The legacy Enemy implements it
// today; S2b's actor body implements the same thing, so neither resolver knows which kind of fighter it talks to.
//   Status resolver: Stats() (it is the only writer), Effects() (damage modifiers), Events() (its verdicts)
//   Director:        StateName() / ActorId() (the cue table's victim columns), the tell actions below (it tells, the
//                    receiver decides how)
class IHitReceiver
{
public:
	virtual ~IHitReceiver() = default;
	virtual ActorStats* Stats() = 0;
	virtual const EffectSet* Effects() const { return nullptr; }
	virtual EventBoard* Events() = 0;
	virtual const char* StateName() const = 0;
	// the actor file id behind this body ("player"); "" = not an actor (the legacy enemy): the cue table's victimActor
	virtual const char* ActorId() const { return ""; }
	virtual DirectX::XMFLOAT3 BodyCenter() const = 0; // the chest, world (the knee pressure lands here)
	// tell action: the counter's held frame ends (the knockback starts), what it does next is its own business
	virtual void ReleaseCounterHold() {}
	// tell actions: someone's Fury starts on it / is over (how it stands still is its own business)
	virtual void HoldForFury() {}
	virtual void ReleaseFuryHold() {}
	// phases after the one it is in (a boss): its HP reaching 0 with some left is a phase line, not its death
	virtual int PhasesLeft() const { return 0; }
};
