#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

class GameObject;

struct MotionNumbers
{
	float reach = 0.0f;
	float warpGain = 0.0f;
	float maxStep = 0.0f;
};
enum class MotionNumber { Reach, WarpGain, MaxStep };

struct MotionState
{
	virtual ~MotionState() = default;
};

class MotionMemory
{
public:
	MotionState* Find(const std::string& key);
	MotionState* Add(const std::string& key, std::unique_ptr<MotionState> state);
private:
	std::map<std::string, std::unique_ptr<MotionState>> m_states;
};

class MotionTurner
{
public:
	virtual ~MotionTurner() = default;
	virtual void AimAtTarget(float yawOffsetDegrees) = 0;
	virtual float WindUpYawOffset() const = 0;
	virtual void KeepHeadTwist() = 0;
	virtual void TwistHead(float degrees) = 0;
};

class MotionOwner
{
public:
	virtual ~MotionOwner() = default;
	virtual GameObject& MovedBody() = 0;
	virtual const GameObject* MotionTarget() const = 0;
	virtual MotionMemory& Memory() = 0;
	virtual MotionTurner* Turner() { return nullptr; }
};

struct MotionDef
{
	std::string id;
	std::string description;
	std::vector<MotionNumber> reads;
	std::string memory;
	std::unique_ptr<MotionState> (*newState)() = nullptr;
	void (*apply)(MotionOwner& owner, MotionState& state, float t, const MotionNumbers& numbers) = nullptr;
	void (*reset)(MotionOwner& owner, MotionState& state) = nullptr;
	bool turns = false;
	bool held = false;
	bool Reads(MotionNumber n) const;
	const std::string& MemoryKey() const { return memory.empty() ? id : memory; }
	MotionState& StateOn(MotionOwner& owner) const;
};

class MotionRegistry
{
public:
	static bool Register(MotionDef def);
	static const MotionDef* Find(const std::string& id);
	static std::vector<std::string> Ids();
	static std::vector<std::string> IdsFor(bool bodyTurns);
	static void RegisterGameMotions();
};
