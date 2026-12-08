#pragma once
#include <DirectXMath.h>

class ActorStats;
class EffectSet;
struct Signal;

class IHitReceiver
{
public:
	virtual ~IHitReceiver() = default;
	virtual ActorStats* Stats() = 0;
	virtual const EffectSet* Effects() const { return nullptr; }
	virtual void PostSignal(const Signal& signal) = 0;
	virtual const char* StateName() const = 0;
	virtual const char* ActorId() const { return ""; }
	virtual DirectX::XMFLOAT3 BodyCenter() const = 0;
	virtual void EndCounterFreeze() {}
	virtual void FreezeForFury() {}
	virtual void EndFuryFreeze() {}
	virtual int PhasesLeft() const { return 0; }
};
