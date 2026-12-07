#pragma once
#include <DirectXMath.h>

class ActorStats;
class EffectSet;
class SignalBoard;

class IHitReceiver
{
public:
	virtual ~IHitReceiver() = default;
	virtual ActorStats* Stats() = 0;
	virtual const EffectSet* Effects() const { return nullptr; }
	virtual SignalBoard* Signals() = 0;
	virtual const char* StateName() const = 0;
	virtual const char* ActorId() const { return ""; }
	virtual DirectX::XMFLOAT3 BodyCenter() const = 0;
	virtual void ReleaseCounterHold() {}
	virtual void HoldForFury() {}
	virtual void ReleaseFuryHold() {}
	virtual int PhasesLeft() const { return 0; }
};
