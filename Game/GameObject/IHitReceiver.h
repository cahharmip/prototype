#pragma once
#include <DirectXMath.h>

class ActorStats;
class EffectSet;
struct Signal;

class IHitReceiver
{
public:
	virtual ~IHitReceiver() = default;
	virtual ActorStats* GetStats() = 0;
	virtual const EffectSet* GetEffects() const { return nullptr; }
	virtual void PostSignal(const Signal& signal) = 0;
	virtual const char* GetStateName() const = 0;
	virtual const char* GetActorId() const { return ""; }
	virtual DirectX::XMFLOAT3 GetBodyCenter() const = 0;
	virtual void EndCounterFreeze() {}
	virtual void FreezeForFury() {}
	virtual void EndFuryFreeze() {}
	virtual int GetPhasesLeft() const { return 0; }
};
